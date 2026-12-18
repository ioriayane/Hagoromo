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
const qint64 DocumentStreamSource::CLOCK_MARGIN_US = 5LL * 60 * 1000 * 1000;

DocumentStreamSource::DocumentStreamSource(QObject *parent)
    : QObject { parent },
      m_client(new ComAtprotoSyncSubscribeReposEx(this)),
      m_running(false),
      m_connected(false),
      m_cursorUs(0),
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
            &DocumentStreamSource::onPong);
    connect(m_client, &ComAtprotoSyncSubscribeReposEx::connectedToService, this,
            &DocumentStreamSource::onConnected);
    connect(m_client, &ComAtprotoSyncSubscribeReposEx::socketStateChanged, this,
            &DocumentStreamSource::onSocketStateChanged);
    connect(m_client, &ComAtprotoSyncSubscribeReposEx::errorOccurred, this,
            &DocumentStreamSource::onClientError);
    connect(m_client, &ComAtprotoSyncSubscribeReposEx::received, this,
            [=](const QString &type, const QJsonObject &json, const qsizetype size,
                const QByteArray &message) {
                Q_UNUSED(size)
                Q_UNUSED(message)
                onReceived(type, json);
            });
}

void DocumentStreamSource::start(const QHash<QString, Target> &targets, qint64 since_us)
{
    m_targets = targets;
    m_cursorUs = since_us;
    if (!m_running) {
        m_running = true;
        m_reconnectInterval = RECONNECT_INTERVAL;
    }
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
    setConnected(false);
    if (m_client->state() != QAbstractSocket::UnconnectedState) {
        m_client->close();
    }
}

bool DocumentStreamSource::running() const
{
    return m_running;
}

bool DocumentStreamSource::connected() const
{
    return m_connected;
}

QHash<QString, DocumentStreamSource::Target> DocumentStreamSource::targets() const
{
    return m_targets;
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
        // 受信位置は時刻なので接続先が変わってもそのまま使える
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
    return m_cursorUs;
}

void DocumentStreamSource::testConnected()
{
    onConnected();
}

void DocumentStreamSource::testDisconnected()
{
    onSocketStateChanged(QAbstractSocket::UnconnectedState);
}

void DocumentStreamSource::testError(const QString &code, const QString &message)
{
    onClientError(code, message);
}

void DocumentStreamSource::testPong()
{
    onPong();
}

int DocumentStreamSource::testReconnectInterval() const
{
    return m_reconnectInterval;
}
#endif

void DocumentStreamSource::connectToService()
{
    m_reconnectTimer.stop();
    if (!m_running || m_serviceEndpoint.isEmpty() || m_targets.isEmpty())
        return;

    const QUrl url = makeUrl(m_serviceEndpoint, m_targets.keys(), m_cursorUs);
    m_waitingPong = false;
#ifdef QT_DEBUG // HAGOROMO_UNIT_TEST
    if (forUnittest) {
        m_testConnectCount++;
        m_testLastUrl = url;
        return;
    }
#endif
    qDebug().noquote() << "DocumentStreamSource: connect" << m_targets.count() << "owners"
                       << "cursor" << m_cursorUs;
    m_client->open(url, ComAtprotoSyncSubscribeReposEx::SubScribeMode::JetStream);
}

void DocumentStreamSource::reconnect()
{
#ifdef QT_DEBUG // HAGOROMO_UNIT_TEST
    if (forUnittest) {
        // 接続中は実際の接続と同じく切断し終える(testDisconnected())まで待つ
        if (m_connected) {
            m_reconnectRequested = true;
        } else {
            connectToService();
        }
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
    setConnected(true);
    // 接続できてもすぐに切断される場合があるので、再接続の間隔はここでは戻さない
    // (接続が生きていることを確認できたときに戻す。markAlive())
    m_waitingPong = false;
    if (m_cursorUs == 0) {
        // 受信位置を指定せずに接続したときは接続した時刻を受信位置にする
        // (受信がないまま切れても、再接続でその間の変更を受信できるようにする)
        m_cursorUs = QDateTime::currentMSecsSinceEpoch() * 1000 - CLOCK_MARGIN_US;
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
    setConnected(false);
    m_pingTimer.stop();
    if (!m_running)
        return;
    if (m_reconnectRequested) {
        m_reconnectRequested = false;
        connectToService();
        return;
    }
    // 受信位置は残したまま、続きから受信する
    scheduleReconnect();
}

void DocumentStreamSource::onClientError(const QString &code, const QString &message)
{
    // 受信できなくてもカラムの再読み込みで補えるので、カラムのエラーとしては通知しない
    qDebug().noquote() << "DocumentStreamSource:" << code << message;
    if (code == QStringLiteral("ConsumerTooSlow")) {
        // 受信が遅れていることが原因で切断されたので、同じ受信位置では繰り返すだけになる
        m_cursorUs = 0;
    }
}

void DocumentStreamSource::onReceived(const QString &type, const QJsonObject &json)
{
    // 停止したあとに届いたものは使わない
    // 接続し直すために切断している途中で前の接続から届いたものも使わない
    // (受信位置を巻き戻して接続し直すときに、受信位置が先へ進んで取りこぼさないようにする)
    if (!m_running || m_reconnectRequested || type != "#commit")
        return;
    markAlive();
    // Jetstreamが受け取った時刻(時刻の受信位置と同じ基準)で受信位置を進める
    // 再接続ではこのイベントから受信し直す(同じuriは置き換えるので重複しても問題ない)
    const QDateTime time = QDateTime::fromString(json.value("time").toString(), Qt::ISODateWithMs);
    if (time.isValid()) {
        const qint64 time_us = time.toMSecsSinceEpoch() * 1000;
        if (time_us > m_cursorUs) {
            m_cursorUs = time_us;
        }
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

void DocumentStreamSource::onPong()
{
    m_waitingPong = false;
    markAlive();
}

void DocumentStreamSource::markAlive()
{
    // 接続してから応答や受信があったので、接続が保たれているとみなして再接続の間隔を戻す
    // (接続できてもすぐに切断される状況で、短い間隔のまま接続し直し続けないようにする)
    m_reconnectInterval = RECONNECT_INTERVAL;
}

void DocumentStreamSource::setConnected(bool connected)
{
    if (m_connected == connected)
        return;
    m_connected = connected;
    emit connectedChanged(m_connected);
}
