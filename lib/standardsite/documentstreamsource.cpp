#include "documentstreamsource.h"
#include "atprotocol/lexicons_func.h"
#include "extension/com/atproto/sync/comatprotosyncsubscribereposex.h"
#include "standardsite/abstractdocumentsource.h"

#include <QDateTime>
#include <QDebug>
#include <QJsonArray>
#include <QUrlQuery>

using AtProtocolInterface::ComAtprotoSyncSubscribeReposEx;
using namespace AtProtocolType;

#define DOCUMENT_COLLECTION QStringLiteral("site.standard.document")

const int DocumentStreamSource::MAX_URL_DIDS = 200;
const int DocumentStreamSource::RECONNECT_INTERVAL = 5000;
const int DocumentStreamSource::MAX_RECONNECT_INTERVAL = 300000;
const int DocumentStreamSource::PING_INTERVAL = 60000;

DocumentStreamSource::DocumentStreamSource(QObject *parent)
    : QObject { parent },
      m_client(new ComAtprotoSyncSubscribeReposEx(this)),
      m_running(false),
      m_sinceUs(0),
      m_lastSeq(0),
      m_connected(false),
      m_usedSeqCursor(false),
      m_replayMarked(false),
      m_replaySeq(0),
      m_replaySinceUs(0),
      m_reconnectRequested(false),
      m_reconnectInterval(RECONNECT_INTERVAL),
      m_waitingPong(false)
#ifdef QT_DEBUG // HAGOROMO_UNIT_TEST
      ,
      m_testConnectCount(0)
#endif
{
#ifdef QT_DEBUG // HAGOROMO_UNIT_TEST
    forUnittest = false;
#endif
    m_reconnectTimer.setSingleShot(true);
    connect(&m_reconnectTimer, &QTimer::timeout, this, &DocumentStreamSource::connectToService);

    m_pingTimer.setInterval(PING_INTERVAL);
    connect(&m_pingTimer, &QTimer::timeout, this, [=]() {
        if (m_waitingPong) {
            // 前回の確認に応答がないので切れているとみなして接続し直す
            qDebug().noquote() << "DocumentStreamSource: no pong, reconnect";
            reconnect();
            return;
        }
        m_waitingPong = true;
        m_client->ping();
    });

    connect(m_client, &ComAtprotoSyncSubscribeReposEx::pongReceived, this,
            [=]() { m_waitingPong = false; });
    connect(m_client, &ComAtprotoSyncSubscribeReposEx::connectedToService, this,
            &DocumentStreamSource::onConnected);
    connect(m_client, &ComAtprotoSyncSubscribeReposEx::socketStateChanged, this,
            &DocumentStreamSource::onSocketStateChanged);
    connect(m_client, &ComAtprotoSyncSubscribeReposEx::errorOccurred, this,
            [=](const QString &code, const QString &message) {
                onClientError(code, message, m_client->errorString());
            });
    connect(m_client, &ComAtprotoSyncSubscribeReposEx::received, this,
            [=](const QString &type, const QJsonObject &json, const qsizetype size,
                const QByteArray &message) {
                Q_UNUSED(size)
                Q_UNUSED(message)
                onReceived(type, json);
            });
}

void DocumentStreamSource::setTargets(const QHash<QString, Target> &targets, qint64 replay_since_us)
{
    bool added = false;
    bool removed = false;
    QHash<QString, Target> new_targets = targets;
    for (auto it = new_targets.begin(); it != new_targets.end(); ++it) {
        if (!m_targets.contains(it.key())) {
            added = true;
            continue;
        }
        const Target &current = m_targets[it.key()];
        if (!current.publications.contains(it.value().publications)) {
            added = true;
        }
        if (it.value().serviceEndpoint.isEmpty()) {
            // 一時的に取得できなかったときは解決済みのPDSを使い続ける
            // (空のままだと画像を取得できない)
            it.value().serviceEndpoint = current.serviceEndpoint;
        }
    }
    for (auto it = m_targets.cbegin(); it != m_targets.cend(); ++it) {
        if (!new_targets.contains(it.key())) {
            removed = true;
            break;
        }
    }
    m_targets = new_targets;
    if (!m_running)
        return;
    if (added) {
        // 以前の受信対象に絞った受信位置では、追加した対象の変更を飛ばしている可能性がある
        // 取得を始めた時点の受信位置まで戻す(まだ受信していない既存の対象の変更も飛ばさない)
        if (m_replayMarked && m_replaySeq > 0 && m_lastSeq >= m_replaySeq) {
            m_lastSeq = m_replaySeq;
        } else {
            // seqで戻せないときは時刻で戻す(候補のうち最も古い時刻にする)
            qint64 since = replay_since_us;
            const auto older = [&since](qint64 value) {
                if (value > 0 && (since <= 0 || value < since)) {
                    since = value;
                }
            };
            if (m_replayMarked) {
                older(m_replaySinceUs);
            }
            if (m_lastSeq == 0) {
                older(m_sinceUs);
            }
            if (since > 0) {
                m_lastSeq = 0;
                m_sinceUs = since;
            }
        }
        reconnect();
    } else if (removed) {
        reconnect();
    }
}

QHash<QString, DocumentStreamSource::Target> DocumentStreamSource::targets() const
{
    return m_targets;
}

void DocumentStreamSource::markReplayPoint()
{
    m_replayMarked = true;
    m_replaySeq = m_lastSeq;
    m_replaySinceUs = m_sinceUs;
}

void DocumentStreamSource::start(qint64 since_us)
{
    if (m_running)
        return;
    m_running = true;
    m_sinceUs = since_us;
    m_lastSeq = 0;
    m_replayMarked = false;
    m_reconnectInterval = RECONNECT_INTERVAL;
    reconnect();
}

void DocumentStreamSource::stop()
{
    if (!m_running)
        return;
    m_running = false;
    m_reconnectRequested = false;
    m_reconnectTimer.stop();
    m_pingTimer.stop();
    if (m_client->state() != QAbstractSocket::UnconnectedState) {
        m_client->close();
    }
}

bool DocumentStreamSource::running() const
{
    return m_running;
}

QString DocumentStreamSource::serviceEndpoint() const
{
    return m_serviceEndpoint;
}

void DocumentStreamSource::setServiceEndpoint(const QString &newServiceEndpoint)
{
    if (m_serviceEndpoint == newServiceEndpoint)
        return;
    m_serviceEndpoint = newServiceEndpoint;
    if (m_running) {
        // 接続先が変わるとseqは引き継げないので接続した時点から受信する
        dropCursor();
        reconnect();
    }
}

QUrl DocumentStreamSource::makeUrl(const QString &service_endpoint, const QStringList &dids,
                                   qint64 cursor)
{
    QString path = service_endpoint;
    while (path.endsWith("/")) {
        path.chop(1);
    }
    QUrlQuery query;
    query.addQueryItem("collections", DOCUMENT_COLLECTION);
    query.addQueryItem("kinds", "commit");
    if (dids.length() <= MAX_URL_DIDS) {
        QStringList sorted = dids;
        sorted.sort();
        for (const auto &did : sorted) {
            query.addQueryItem("dids", did);
        }
    }
    if (cursor > 0) {
        query.addQueryItem("cursor", QString::number(cursor));
    }
    QUrl url(path + "/xrpc/network.bsky.jetstream.subscribeEvents");
    url.setQuery(query);
    return url;
}

#ifdef QT_DEBUG // HAGOROMO_UNIT_TEST
void DocumentStreamSource::testReceived(const QByteArray &message)
{
    m_client->testMessageReceivedFromJetStream(message);
}

int DocumentStreamSource::testConnectCount() const
{
    return m_testConnectCount;
}

QUrl DocumentStreamSource::testLastUrl() const
{
    return m_testLastUrl;
}

qint64 DocumentStreamSource::testCursor() const
{
    return cursor();
}

void DocumentStreamSource::testConnected()
{
    onConnected();
}

void DocumentStreamSource::testDisconnected()
{
    onSocketStateChanged(QAbstractSocket::UnconnectedState);
}

void DocumentStreamSource::testError(const QString &code, const QString &message,
                                     const QString &error_string)
{
    onClientError(code, message, error_string);
}
#endif

void DocumentStreamSource::connectToService()
{
    m_reconnectTimer.stop();
    if (!m_running || m_serviceEndpoint.isEmpty() || m_targets.isEmpty())
        return;

    const qint64 cursor_value = cursor();
    const QUrl url = makeUrl(m_serviceEndpoint, m_targets.keys(), cursor_value);
    m_connected = false;
    m_usedSeqCursor = (m_lastSeq > 0);
    m_waitingPong = false;
#ifdef QT_DEBUG // HAGOROMO_UNIT_TEST
    if (forUnittest) {
        m_testConnectCount++;
        m_testLastUrl = url;
        return;
    }
#endif
    qDebug().noquote() << "DocumentStreamSource: connect" << m_targets.count() << "owners"
                       << "cursor" << cursor_value;
    m_client->open(url, ComAtprotoSyncSubscribeReposEx::SubScribeMode::JetStream);
}

void DocumentStreamSource::reconnect()
{
#ifdef QT_DEBUG // HAGOROMO_UNIT_TEST
    if (forUnittest) {
        connectToService();
        return;
    }
#endif
    m_pingTimer.stop();
    if (m_client->state() == QAbstractSocket::UnconnectedState) {
        connectToService();
    } else {
        // 切断し終えてから接続し直す
        m_reconnectRequested = true;
        m_client->close();
    }
}

void DocumentStreamSource::scheduleReconnect()
{
    m_reconnectTimer.start(m_reconnectInterval);
    m_reconnectInterval = qMin(m_reconnectInterval * 2, MAX_RECONNECT_INTERVAL);
}

void DocumentStreamSource::onConnected()
{
    m_connected = true;
    m_reconnectInterval = RECONNECT_INTERVAL;
    m_waitingPong = false;
    if (m_lastSeq == 0 && m_sinceUs == 0) {
        // 受信位置を指定せずに接続したときは接続した時刻を受信位置にする
        // (受信がないまま切れても、再接続でその間の変更を受信できるようにする)
        m_sinceUs = QDateTime::currentMSecsSinceEpoch() * 1000;
    }
#ifdef QT_DEBUG // HAGOROMO_UNIT_TEST
    if (forUnittest)
        return;
#endif
    m_pingTimer.start();
}

void DocumentStreamSource::onSocketStateChanged(QAbstractSocket::SocketState state)
{
    if (state != QAbstractSocket::UnconnectedState)
        return;
    m_pingTimer.stop();
    if (!m_running)
        return;
    if (m_reconnectRequested) {
        m_reconnectRequested = false;
        connectToService();
        return;
    }
    scheduleReconnect();
}

void DocumentStreamSource::onReceived(const QString &type, const QJsonObject &json)
{
    // 停止したあとに届いたものは使わない
    if (!m_running || type != "#commit")
        return;
    const qint64 seq = json.value("seq").toVariant().toLongLong();
    if (seq > m_lastSeq) {
        m_lastSeq = seq;
    }

    const QString did = json.value("repo").toString();
    // didsを付けずに接続したときもあるので受信側でも絞り込む
    if (!m_targets.contains(did))
        return;
    const QJsonArray ops = json.value("ops").toArray();
    if (ops.isEmpty())
        return;
    const QJsonObject op = ops.first().toObject();
    const QString uri = QString("at://%1/%2").arg(did, op.value("path").toString());
    if (!AbstractDocumentSource::isDocumentUriOf(uri, did))
        return;

    const QString action = op.value("action").toString();
    if (action == "delete") {
        emit documentRemoved(uri);
        return;
    }
    if (action != "create" && action != "update")
        return;

    const QJsonArray blocks = json.value("blocks").toArray();
    if (blocks.isEmpty())
        return;
    const QJsonObject block = blocks.first().toObject();
    const QJsonObject value = block.value("value").toObject();
    if (value.value("$type").toString() != DOCUMENT_COLLECTION)
        return;

    StandardDocumentItem item;
    item.uri = uri;
    item.cid = block.value("cid").toString();
    item.did = did;
    item.serviceEndpoint = m_targets.value(did).serviceEndpoint;
    SiteStandardDocument::copyMain(value, item.record);
    if (m_targets.value(did).publications.contains(item.record.site)) {
        emit documentReceived(item);
    } else {
        // 購読していないpublicationへ変更されたものは一覧から除く
        emit documentRemoved(uri);
    }
}

void DocumentStreamSource::onClientError(const QString &code, const QString &message,
                                         const QString &error_string)
{
    // 受信できなくても定期の更新で補えるので、カラムのエラーとしては通知しない
    qDebug().noquote() << "DocumentStreamSource:" << code << message;
    if (code == QStringLiteral("ConsumerTooSlow") || code == QStringLiteral("CursorTooOld")) {
        // 受信位置が原因で切断されたので、同じ受信位置で接続し直しても繰り返すだけになる
        dropCursor();
    } else if (code == QStringLiteral("SocketError")
               && message == QStringLiteral("ConnectionRefusedError") && !m_connected
               && m_usedSeqCursor && error_string.contains(QStringLiteral("processHandshake"))) {
        // seqが古すぎるとHTTPの段階(CursorTooOld)で拒否される
        // DNSやTCP、TLSの失敗では受信位置を残し、再接続したときに続きから受信する
        dropCursor();
    }
}

void DocumentStreamSource::dropCursor()
{
    // 取りこぼしは定期の更新で補う
    m_lastSeq = 0;
    m_sinceUs = 0;
    m_replayMarked = false;
}

qint64 DocumentStreamSource::cursor() const
{
    if (m_lastSeq > 0)
        return m_lastSeq;
    return m_sinceUs;
}
