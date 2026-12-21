#include "firehoseworker.h"

#include <QDateTime>
#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>

#define USE_JETSTREAM

// 受信データの時刻と現在時刻の差がこれ以下になったら追いついたとみなす(ms)
#define CATCHING_UP_LAG_MSECS (5 * 1000)
// 時計のずれなどで追いついたと判定できないときに打ち切る時間(ms)
#define CATCHING_UP_TIMEOUT_MSECS (3 * 60 * 1000)
// 後から開始するセレクター用に保持する受信データの上限(ポストとリポストで約10分)
#define RETAINED_EVENTS_MAX 60000
// 保持している受信データを1回に処理する件数
// (まとめて処理すると、ほかのカラムの判定や受信を待たせるので分割する)
#define REPLAY_EVENTS_PER_STEP 500

using AtProtocolInterface::ComAtprotoSyncSubscribeReposEx;

namespace RealtimeFeed {

FirehoseWorker::FirehoseWorker(const QString &service_endpoint, int initial_lookback_minutes)
    : QObject(nullptr),
      m_client(nullptr),
      m_wdgTimer(this),
      m_wdgCounter(0),
      m_serviceEndpoint(service_endpoint),
      m_connectedEndpoint(service_endpoint),
      m_status(FirehoseReceiver::FirehoseReceiverStatus::Disconnected),
      m_receiving(false),
      m_previousAnalysisTime(0),
      m_receivedDataSize(0),
      m_timeOfReceivedData(0),
      m_lastSeq(0),
      m_lastEventTime(0),
      m_initialLookbackMinutes(initial_lookback_minutes),
      m_initialCursorRequested(false),
      m_catchingUp(false),
      m_closeRequested(false),
      m_restartAfterDisconnect(false)
{
    m_wdgTimer.setInterval(10 * 1000);
    m_analysisTimer.start();
}

FirehoseWorker::~FirehoseWorker()
{
    qDebug() << this << "~FirehoseWorker()";
    if (m_client != nullptr) {
        disconnect(m_client, nullptr, this, nullptr);
        delete m_client;
    }
    qDeleteAll(m_selectors.keys());
}

void FirehoseWorker::initialize()
{
    // WebSocketは所属スレッドで作成しないと、受信がメインスレッドで動いてしまう
    m_client = new ComAtprotoSyncSubscribeReposEx(this);

    // 切断の通知の中で再接続すると処理が入れ子になるので、キューを経由して受け取る
    connect(
            m_client, &ComAtprotoSyncSubscribeReposEx::errorOccurred, this,
            [this](const QString &error, const QString &message) {
                qDebug().noquote() << "Error:" << error << message;
                setStatus(FirehoseReceiver::FirehoseReceiverStatus::Error);
                emit errorOccurred(error, message);
                setReceiving(false);
            },
            Qt::QueuedConnection);
    connect(
            m_client, &ComAtprotoSyncSubscribeReposEx::received, this,
            [=](const QString &type, const QJsonObject &json, const qsizetype size,
                const QByteArray &message) {
                m_wdgCounter = 0;
                updateReceivedCursorState(json);
                updateCatchingUpState(json);
                setReceiving(true);

                if (type != "#commit")
                    return;
                // 判定より前に保持して、後から開始するセレクターとの漏れと重複を防ぐ
                retainReceivedData(json, message);
                // qDebug().noquote() << "commitDataReceived:" << type << !json.isEmpty();
                analizeReceivingData(json, size);
                judgeReceivedData(json);
            },
            Qt::QueuedConnection);
    connect(
            m_client, &ComAtprotoSyncSubscribeReposEx::connectedToService, this,
            [this]() {
                setStatus(FirehoseReceiver::FirehoseReceiverStatus::Connected);
                emit connectedToService();
            },
            Qt::QueuedConnection);
    connect(
            m_client, &ComAtprotoSyncSubscribeReposEx::disconnectFromService, this,
            [this]() {
                m_closeRequested = false;
                setStatus(FirehoseReceiver::FirehoseReceiverStatus::Disconnected);
                setReceiving(false);
                emit disconnectFromService();
                if (m_restartAfterDisconnect) {
                    m_restartAfterDisconnect = false;
                    start();
                }
            },
            Qt::QueuedConnection);
    connect(
            m_client, &ComAtprotoSyncSubscribeReposEx::socketStateChanged, this,
            [this](QAbstractSocket::SocketState state) {
                switch (state) {
                case QAbstractSocket::SocketState::ConnectedState:
                    setStatus(FirehoseReceiver::FirehoseReceiverStatus::Connected);
                    break;
                case QAbstractSocket::SocketState::UnconnectedState:
                    m_closeRequested = false;
                    setStatus(FirehoseReceiver::FirehoseReceiverStatus::Disconnected);
                    break;
                case QAbstractSocket::SocketState::ConnectingState:
                    setStatus(FirehoseReceiver::FirehoseReceiverStatus::Connecting);
                    break;
                case QAbstractSocket::SocketState::HostLookupState:
                    setStatus(FirehoseReceiver::FirehoseReceiverStatus::HostLookup);
                    break;
                case QAbstractSocket::SocketState::BoundState:
                    setStatus(FirehoseReceiver::FirehoseReceiverStatus::Bound);
                    break;
                case QAbstractSocket::SocketState::ClosingState:
                    setStatus(FirehoseReceiver::FirehoseReceiverStatus::Closing);
                    break;
                default:
                    break;
                }
            },
            Qt::QueuedConnection);

    connect(&m_wdgTimer, &QTimer::timeout, this, [this]() {
        if (m_wdgCounter < 3) {
            m_wdgCounter++;
        } else {
            qDebug().noquote() << "FirehoseTimeout : Nothing was received via Websocket within the "
                                  "specified time."
                               << m_wdgCounter;
            if (m_status == FirehoseReceiver::FirehoseReceiverStatus::Connected
                || m_status == FirehoseReceiver::FirehoseReceiverStatus::Connecting) {
                qDebug().noquote() << "Timeout, stop and start : " << m_status;
                stop();
            } else {
                qDebug().noquote() << "Timeout, start : " << m_status;
            }
            start();
        }
    });
}

void FirehoseWorker::start()
{
    if (m_selectors.isEmpty())
        return;

    if (isDisconnecting()) {
        // 切断が完了するまでは接続できないので、完了の通知を受けてから接続する
        qDebug().noquote() << "Start after disconnect";
        m_restartAfterDisconnect = true;
        // 切断が通知されなかったときは監視タイマーで再接続する
        m_wdgCounter = 0;
        m_wdgTimer.start();
        return;
    }
    m_restartAfterDisconnect = false;

    if (m_client->state() == QAbstractSocket::SocketState::UnconnectedState) {
        m_connectedEndpoint = m_serviceEndpoint;
    }
    QString path = m_serviceEndpoint;
    if (path.endsWith("/")) {
        path.resize(path.length() - 1);
    }
#ifdef USE_JETSTREAM
    QString cursor = takeCursor();
    if (!cursor.isEmpty()) {
        cursor = "&cursor=" + cursor;
    }
    ComAtprotoSyncSubscribeReposEx::SubScribeMode mode =
            ComAtprotoSyncSubscribeReposEx::SubScribeMode::JetStream;
    QUrl url(path + "/xrpc/network.bsky.jetstream.subscribeEvents?collections="
             + subscribeCollections().join("&collections=") + "&kinds=commit" + cursor);
#else
    ComAtprotoSyncSubscribeReposEx::SubScribeMode mode =
            ComAtprotoSyncSubscribeReposEx::SubScribeMode::Firehose;
    QUrl url(path + "/xrpc/com.atproto.sync.subscribeRepos");
#endif
    qDebug().noquote() << "Connect to" << url.toString();
    m_client->open(url, mode);
    m_wdgCounter = 0;
    m_wdgTimer.start();
}

void FirehoseWorker::stop()
{
    m_wdgTimer.stop();
    if (m_client->state() == QAbstractSocket::SocketState::UnconnectedState
        || m_client->state() == QAbstractSocket::SocketState::ClosingState)
        return;
    m_closeRequested = true;
    m_client->close();
}

void FirehoseWorker::appendSelector(AbstractPostSelector *selector)
{
    m_selectors.insert(selector, SelectorState());
}

void FirehoseWorker::removeSelector(AbstractPostSelector *selector)
{
    if (m_selectors.remove(selector) > 0) {
        delete selector;
    }
}

void FirehoseWorker::activateSelector(AbstractPostSelector *selector, int max_backfill)
{
    if (!m_selectors.contains(selector))
        return;
    SelectorState &state = m_selectors[selector];
    if (state.phase != SelectorPhase::Waiting)
        return;
    qDebug().noquote() << "activateSelector" << selector->type() << "retained"
                       << m_retainedEvents.count();
    // ここまでに受信したデータは保持しているデータに含まれる(開始前なので無視している)
    // 以降に受信したデータはpendingに溜めて、保持しているデータの後に処理する
    state.phase = SelectorPhase::Replaying;
    state.max_backfill = max_backfill;
    state.events = m_retainedEvents;
    selector->setReady(true);
    replayRetainedEvents(selector);
}

void FirehoseWorker::replayRetainedEvents(AbstractPostSelector *selector)
{
    // 分割して処理している間にカラムが閉じられていることがある
    if (!m_selectors.contains(selector))
        return;
    SelectorState &state = m_selectors[selector];
    if (state.phase != SelectorPhase::Replaying)
        return;

    const int end =
            qMin(state.next_event + REPLAY_EVENTS_PER_STEP, static_cast<int>(state.events.count()));
    for (; state.next_event < end; state.next_event++) {
        const QJsonObject json = ComAtprotoSyncSubscribeReposEx::convertJetStreamMessage(
                state.events.at(state.next_event).message);
        if (!json.isEmpty() && selector->judge(json)) {
            state.backfill.append(json);
            // 条件が広いと大半が選択されるので新しいものだけ残す
            if (state.backfill.count() > state.max_backfill) {
                state.backfill.removeFirst();
            }
        }
    }
    if (state.next_event < state.events.count()) {
        QMetaObject::invokeMethod(
                this, [this, selector]() { replayRetainedEvents(selector); }, Qt::QueuedConnection);
        return;
    }

    qDebug().noquote() << "backfilled" << selector->type() << state.backfill.count();
    QList<OperationInfo> infos;
    for (const auto &object : std::as_const(state.backfill)) {
        infos.append(selector->getOperationInfos(object));
    }
    if (!infos.isEmpty()) {
        emit selector->backfilled(infos);
    }
    const QList<QJsonObject> pending = state.pending;
    state = SelectorState();
    state.phase = SelectorPhase::Active;
    for (const auto &json : pending) {
        selector->judgeSelectionAndReaction(json);
    }
}

void FirehoseWorker::judgeReceivedData(const QJsonObject &json)
{
    for (auto it = m_selectors.begin(); it != m_selectors.end(); ++it) {
        if (it->phase == SelectorPhase::Active) {
            it.key()->judgeSelectionAndReaction(json);
        } else if (it->phase == SelectorPhase::Replaying) {
            it->pending.append(json);
        }
    }
}

void FirehoseWorker::setServiceEndpoint(const QString &newServiceEndpoint)
{
    m_serviceEndpoint = newServiceEndpoint;
}

void FirehoseWorker::changeServiceEndpoint(const QString &newServiceEndpoint)
{
    m_serviceEndpoint = newServiceEndpoint;

    if (m_wdgTimer.isActive()) {
        // 受信を開始している場合のみ停止→開始をする(エラーなどで再接続を待っている間も含む)
        // stop()で監視タイマーが止まるので先に確認する必要がある
        qDebug().noquote() << "Change firehose endpoint and restart:" << m_serviceEndpoint;
        stop();
        start();
    } else {
        qDebug().noquote() << "Change firehose endpoint:" << m_serviceEndpoint;
        stop();
    }
}

void FirehoseWorker::setStatus(FirehoseReceiver::FirehoseReceiverStatus newStatus)
{
    if (m_status == newStatus)
        return;
    m_status = newStatus;
    emit statusChanged(m_status);
}

void FirehoseWorker::setReceiving(bool newReceiving)
{
    // 受信するたびに通知するとメインスレッドの負荷になるので、変化したときだけ通知する
    if (m_receiving == newReceiving)
        return;
    m_receiving = newReceiving;
    emit receivingChanged(m_receiving);
}

void FirehoseWorker::analizeReceivingData(const QJsonObject &json, const qsizetype size)
{
    qint64 cur_time = m_analysisTimer.elapsed();

    const qint64 diff_time = (cur_time - m_previousAnalysisTime);
    const bool update = (diff_time > 1000);
    const QStringList nsids = AbstractPostSelector::getOperationNsid(json);
    for (const auto &nsid : nsids) {
        if (!m_nsidsCount.contains(nsid)) {
            m_nsidsCount[nsid] = 1;
        } else {
            m_nsidsCount[nsid]++;
        }
    }
    m_receivedDataSize += size;

    if (update) {
        int total = 0;
        int value = 0;
        QDateTime date = QDateTime::fromString(json.value("time").toString(), Qt::ISODateWithMs);
        for (const auto &nsid : m_nsidsCount.keys()) {
            value = 1000 * m_nsidsCount[nsid] / diff_time;
            total += value;
            m_nsidsReceivePerSecond[nsid] = QString::number(value);
            m_nsidsCount[nsid] = 0;
        }
        m_nsidsReceivePerSecond["__total"] = QString::number(total);
        m_nsidsReceivePerSecond["__date_time"] = date.toLocalTime().toString("MM/dd hh:mm:ss");
        m_nsidsReceivePerSecond["__difference"] =
                QString::number(date.msecsTo(QDateTime::currentDateTimeUtc()));
        m_nsidsReceivePerSecond["__bit_per_sec"] =
                QString::number(m_receivedDataSize * 8 / diff_time / 1000.0, 'f', 1);
        m_receivedDataSize = 0;
        emit analysisChanged(m_nsidsReceivePerSecond);
        m_previousAnalysisTime = cur_time;
    }
}

void FirehoseWorker::updateReceivedCursorState(const QJsonObject &json)
{
    // さかのぼり受信中はイベントの時刻が過去になるため、再開可否はローカルの受信時刻で判断する
    m_timeOfReceivedData = QDateTime::currentMSecsSinceEpoch();
    if (json.contains("seq")) {
        m_lastSeq = json.value("seq").toVariant().toLongLong();
        m_lastSeqEndpoint = m_connectedEndpoint;
        const QDateTime time =
                QDateTime::fromString(json.value("time").toString(), Qt::ISODateWithMs);
        m_lastEventTime = time.isValid() ? time.toMSecsSinceEpoch() : 0;
    }
}

bool FirehoseWorker::isDisconnecting() const
{
    // 切断を要求しても相手の応答があるまではConnectedStateのままなので、状態だけでは判断できない
    const QAbstractSocket::SocketState state = m_client->state();
    if (m_closeRequested || state == QAbstractSocket::SocketState::ClosingState)
        return true;
    // 切断済みでも通知を処理するまでは、切断前の受信データが残っていることがある
    return state == QAbstractSocket::SocketState::UnconnectedState
            && (m_status == FirehoseReceiver::FirehoseReceiverStatus::Connected
                || m_status == FirehoseReceiver::FirehoseReceiverStatus::Closing);
}

QString FirehoseWorker::getCursor() const
{
    if (m_timeOfReceivedData == 0 || m_lastSeq <= 0)
        return QString();
    qint64 now = QDateTime::currentMSecsSinceEpoch();
    qDebug().noquote() << "getCursor:"
                       << " now :" << now;
    qDebug().noquote() << "getCursor:"
                       << " time:" << m_timeOfReceivedData;
    qDebug().noquote() << "getCursor:"
                       << " diff:" << (now - m_timeOfReceivedData);
    if ((now < m_timeOfReceivedData) || ((now - m_timeOfReceivedData) > (5 * 60 * 1000)))
        return QString();
    if (m_lastSeqEndpoint != m_serviceEndpoint) {
        // seqは他のサーバーでは使えないので、受信データの時刻(unixマイクロ秒)から再開する
        if (m_lastEventTime <= 0)
            return QString();
        return QString::number(m_lastEventTime * static_cast<qint64>(1000));
    }
    return QString::number(m_lastSeq + 1);
}

QString FirehoseWorker::getInitialCursor() const
{
    // JetStreamのcursorはunixマイクロ秒のタイムスタンプも指定できる(値の大きさで判別される)
    const qint64 lookback = static_cast<qint64>(m_initialLookbackMinutes) * 60 * 1000;
    const qint64 time =
            (QDateTime::currentMSecsSinceEpoch() - lookback) * static_cast<qint64>(1000);
    qDebug().noquote() << "getInitialCursor:" << time;
    return QString::number(time);
}

QString FirehoseWorker::takeCursor()
{
    QString cursor = getCursor();
    if (cursor.isEmpty() && m_lastSeq <= 0 && !m_initialCursorRequested
        && m_initialLookbackMinutes > 0) {
        // 起動後最初の接続のみさかのぼって受信する
        // 失敗して再接続するときは通常の処理(リアルタイムから受信)に戻す
        m_initialCursorRequested = true;
        cursor = getInitialCursor();
        m_catchingUpTimer.start();
        setCatchingUp(true);
    } else if (cursor.isEmpty()) {
        // リアルタイムから受信するので追いつく必要がない
        setCatchingUp(false);
    }
    return cursor;
}

void FirehoseWorker::setCatchingUp(bool newCatchingUp)
{
    if (m_catchingUp == newCatchingUp)
        return;
    m_catchingUp = newCatchingUp;
    qDebug().noquote() << "catchingUp:" << m_catchingUp;
    emit catchingUpChanged(m_catchingUp);
}

void FirehoseWorker::updateCatchingUpState(const QJsonObject &json)
{
    if (!m_catchingUp)
        return;
    const QDateTime time = QDateTime::fromString(json.value("time").toString(), Qt::ISODateWithMs);
    if (!time.isValid())
        return;
    const qint64 lag = time.msecsTo(QDateTime::currentDateTimeUtc());
    if (lag > CATCHING_UP_LAG_MSECS && m_catchingUpTimer.elapsed() < CATCHING_UP_TIMEOUT_MSECS)
        return;

    qDebug().noquote() << "Caught up : lag" << lag << "ms, elapsed" << m_catchingUpTimer.elapsed()
                       << "ms";
    setCatchingUp(false);

    if (m_status == FirehoseReceiver::FirehoseReceiverStatus::Connected
        || m_status == FirehoseReceiver::FirehoseReceiverStatus::Connecting) {
        // いいねを含めた購読に切り替えるため、続きから再接続する
        m_restartAfterDisconnect = true;
        stop();
        // 切断が通知されなかったときは監視タイマーで再接続する
        m_wdgCounter = 0;
        m_wdgTimer.start();
    }
}

void FirehoseWorker::retainReceivedData(const QJsonObject &json, const QByteArray &message)
{
    if (m_initialLookbackMinutes <= 0 || message.isEmpty())
        return;
    const QJsonArray ops = json.value("ops").toArray();
    if (ops.isEmpty())
        return;
    const QJsonObject op = ops.first().toObject();
    if (op.value("action").toString() != "create")
        return;
    const QString path = op.value("path").toString();
    if (!path.startsWith("app.bsky.feed.post/") && !path.startsWith("app.bsky.feed.repost/"))
        return;
    const QDateTime time = QDateTime::fromString(json.value("time").toString(), Qt::ISODateWithMs);
    if (!time.isValid())
        return;

    RetainedEvent event;
    event.time = time.toMSecsSinceEpoch();
    // 受信時のバッファは実際のサイズより大きく確保されていることがあるのでコピーして詰める
    event.message = QByteArray(message.constData(), message.size());
    m_retainedEvents.append(event);

    const qint64 oldest = event.time - static_cast<qint64>(m_initialLookbackMinutes) * 60 * 1000;
    while (!m_retainedEvents.isEmpty()
           && (m_retainedEvents.count() > RETAINED_EVENTS_MAX
               || m_retainedEvents.first().time < oldest)) {
        m_retainedEvents.removeFirst();
    }
}

QStringList FirehoseWorker::subscribeCollections() const
{
    QStringList collections;
    collections << "app.bsky.feed.post"
                << "app.bsky.feed.repost";
    if (!m_catchingUp) {
        // 追いつくまでのいいねはポスト取得時のカウントに含まれるため使わない
        // (受信量の大半を占めるので除外して負荷を下げる)
        collections << "app.bsky.feed.like";
    }
    collections << "app.bsky.graph.follow"
                << "app.bsky.graph.listitem";
    return collections;
}

void FirehoseWorker::setInitialLookbackMinutes(int newInitialLookbackMinutes)
{
    // さかのぼり受信は起動後最初の接続にのみ反映される
    // 後から開始するセレクター用に保持する受信データの期間にも使う
    m_initialLookbackMinutes = newInitialLookbackMinutes < 0 ? 0 : newInitialLookbackMinutes;
    if (m_initialLookbackMinutes == 0) {
        m_retainedEvents.clear();
    }
}

#ifdef QT_DEBUG // HAGOROMO_UNIT_TEST
void FirehoseWorker::testReceived(const QJsonObject &json)
{
    for (auto it = m_selectors.cbegin(); it != m_selectors.cend(); ++it) {
        AbstractPostSelector *s = it.key();
        if (it->phase == SelectorPhase::Active && s->judge(json)) {
            qDebug().noquote().nospace() << QJsonDocument(json).toJson();
            emit s->selected(s->getOperationInfos(json));
        }
    }
}

void FirehoseWorker::testResetCursorState()
{
    m_timeOfReceivedData = 0;
    m_lastSeq = 0;
    m_lastSeqEndpoint.clear();
    m_lastEventTime = 0;
    m_initialCursorRequested = false;
    setCatchingUp(false);
}

int FirehoseWorker::testRetainedEventCount() const
{
    return m_retainedEvents.count();
}

void FirehoseWorker::testClearRetainedEvents()
{
    m_retainedEvents.clear();
}
#endif
}
