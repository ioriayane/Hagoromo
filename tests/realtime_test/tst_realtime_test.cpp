#include <QtTest>
#include <QCoreApplication>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>
#include <QJsonDocument>
#include <QTcpServer>
#include <QUrlQuery>
#include <QWebSocket>
#include <QWebSocketServer>

#include "webserver.h"
#include "extension/com/atproto/sync/comatprotosyncsubscribereposex.h"
#include "realtime/abstractpostselector.h"
#include "realtime/firehosereceiver.h"
#include "realtime/realtimefeedlistmodel.h"
#include "realtime/editselectorlistmodel.h"
#include "account/accountmanager.h"
#include "column/columnlistmodel.h"
#include "column/feedtypelistmodel.h"
#include "common.h"

using namespace RealtimeFeed;
using AtProtocolInterface::ComAtprotoSyncSubscribeReposEx;

class realtime_test : public QObject
{
    Q_OBJECT

public:
    realtime_test();
    ~realtime_test();

private slots:
    void initTestCase();
    void cleanupTestCase();
    void test_PostSelector();
    void test_FirehoseReceiver();
    void test_FirehoseReceiver_destroySelector();
    void test_FirehoseReceiver_activateSelector();
    void test_FirehoseReceiver_initialCursor();
    void test_FirehoseReceiver_changeServiceEndpoint();
    void test_FirehoseReceiver_catchingUp();
    void test_FirehoseReceiver_retainReceivedData();
    void test_JetStreamV2MessageParsing();
    void test_JetStreamV2ErrorFrameCloseOnWorkerThread();
    void test_Websock();
    void test_RealtimeFeedListModel();
    void test_RealtimeFeedListModel_recoverAfterError();
    void test_RealtimeFeedListModel_backfill();
    void test_RealtimeFeedListModel_retainedData();
    void test_RealtimeFeedListModel_repostSamePost();
    void test_RealtimeFeedListModel_editedPost();
    void test_RealtimeFeedListModel_receiveEditedPost();
    void test_EditSelectorListModel();
    void test_EditSelectorListModel_append();
    void test_EditSelectorListModel_save();
    void test_RealtimeFeedRule_id();
    void test_RealtimeFeedRule_presetName();
    void test_RealtimeFeedRule_loadWithoutId();
    void test_ColumnListModel_realtimeFeedRule();
    void test_RealtimeFeedListModel_changeSelector();

private:
    QByteArray makeJetStreamMessage(const QString &did, const QString &collection,
                                    const QString &rkey, const QString &cid,
                                    const QJsonObject &record, const QDateTime &time) const;
    QJsonObject makeLikeData(const QString &subject_uri, const QString &subject_cid,
                             const QDateTime &time) const;
    QJsonObject makeBackfillPostData(const QJsonObject &base, int index) const;
    QJsonObject makeRepostData(const QString &repo, const QString &rkey, const QString &cid,
                               const QString &subject_uri, const QString &subject_cid,
                               const QDateTime &time) const;
    QList<UserInfo> extractFromArray(const QJsonArray &array) const;
    QJsonDocument loadJson(const QString &path);

    // QWebSocketServer m_server;
    // QList<QWebSocket *> m_clients;

    WebServer m_mockServer;
    quint16 m_listenPort;
    QString m_service;
};

realtime_test::realtime_test()
// : m_server(QStringLiteral("name"), QWebSocketServer::SecureMode, this)
{
    QCoreApplication::setOrganizationName(QStringLiteral("relog"));
    QCoreApplication::setApplicationName(QStringLiteral("Hagoromo_unittest"));

    m_listenPort = m_mockServer.listen(QHostAddress::LocalHost, 0);
    m_service = QString("http://127.0.0.1:%1/response").arg(m_listenPort);

    FirehoseReceiver::getInstance()->forUnittest = true;
}

realtime_test::~realtime_test() { }

void realtime_test::initTestCase()
{

    // if (m_server.listen(QHostAddress::LocalHost, 0)) {
    //     qDebug().noquote() << "Start WebSocket Server";
    //     connect(&m_server, &QWebSocketServer::newConnection, this, [=]() {
    //         QWebSocket *pSocket = m_server.nextPendingConnection();

    //         qDebug() << "QWebSocketServer::newConnection";
    //         qDebug() << "Client connected:" << pSocket->peerName() << pSocket->origin();

    //         connect(pSocket, &QWebSocket::binaryMessageReceived, this,
    //                 [=](const QByteArray &message) {
    //                     qDebug().noquote() << "QWebSocket::binaryMessageReceived";
    //                 });
    //         connect(pSocket, &QWebSocket::disconnected, this, [=]() {
    //             qDebug().noquote() << "QWebSocket::disconnected";
    //             QWebSocket *pClient = qobject_cast<QWebSocket *>(sender());
    //             qDebug() << "socketDisconnected:" << pClient;
    //             if (pClient) {
    //                 m_clients.removeAll(pClient);
    //                 pClient->deleteLater();
    //             }
    //         });
    //         m_clients << pSocket;
    //     });
    //     connect(&m_server, &QWebSocketServer::sslErrors, this,
    //             [=](const QList<QSslError> &errors) { qDebug().noquote() << errors; });
    // }
}

void realtime_test::cleanupTestCase()
{
    // m_server.close();
    // qDeleteAll(m_clients.begin(), m_clients.end());
    // m_clients.clear();

    FirehoseReceiver *recv = FirehoseReceiver::getInstance();
    {
        QSignalSpy spy(recv, SIGNAL(disconnectFromService()));
        recv->removeAllSelector();
        spy.wait();
        // QCOMPARE(spy.count(), 1);
    }
}

void realtime_test::test_PostSelector()
{
    QFile file(":/data/selector/selector.json");
    QVERIFY(file.open(QFile::ReadOnly));
    QJsonDocument json_doc = QJsonDocument::fromJson(file.readAll());
    QVERIFY(json_doc.isArray());
    for (const auto json_item : json_doc.array()) {
        QVERIFY(json_item.isObject());
        QString description = json_item.toObject().value("description").toString();
        qDebug().noquote() << description;
        QVERIFY(json_item.toObject().contains("following"));
        QVERIFY(json_item.toObject().contains("followers"));
        QVERIFY(json_item.toObject().contains("selector"));
        QVERIFY(json_item.toObject().contains("data"));
        QList<UserInfo> following =
                extractFromArray(json_item.toObject().value("following").toArray());
        QList<UserInfo> followers =
                extractFromArray(json_item.toObject().value("followers").toArray());
        QCOMPARE(following.isEmpty(), false);
        QCOMPARE(followers.isEmpty(), false);

        AbstractPostSelector *root = AbstractPostSelector::create(
                json_item.toObject().value("selector").toObject(), this);
        QCOMPARE_NE(root, nullptr);
        root->setFollowing(following);
        root->setFollowers(followers);
        root->setDid("did:plc:me");
        root->setHandle("handle.example.com");
        root->setDisplayName("my display name");
        root->setReady(true);

        QVERIFY(root->needFollowing()
                == json_item.toObject().value("except").toObject().value("needFollowing").toBool());
        QVERIFY(root->needFollowers()
                == json_item.toObject().value("except").toObject().value("needFollowers").toBool());

        bool equal = (QJsonDocument::fromJson(root->toString().toUtf8()).object()
                      == json_item.toObject().value("selector").toObject());
        if (!equal) {
            qDebug().noquote().nospace() << root->toString();
        }
        QVERIFY(equal);

        int i = 0;
        for (const auto data : json_item.toObject().value("data").toArray()) {
            QCOMPARE(root->judge(data.toObject().value("payload").toObject()),
                     data.toObject().value("except").toBool());

            qDebug().noquote() << AbstractPostSelector::getOperationUris(
                    data.toObject().value("payload").toObject());
        }

        delete root;
    }
}

void realtime_test::test_FirehoseReceiver()
{
    FirehoseReceiver *recv = FirehoseReceiver::getInstance();

    QObject parent1;
    QObject parent2;

    recv->appendSelector(AbstractPostSelector::create(
            QJsonDocument::fromJson("{\"me\":{}}").object(), &parent1));
    recv->appendSelector(AbstractPostSelector::create(
            QJsonDocument::fromJson("{\"followers\":{}}").object(), &parent2));

    QCOMPARE(recv->countSelector(), 2);

    const AbstractPostSelector *s1 = recv->getSelector(&parent1);
    const AbstractPostSelector *s2 = recv->getSelector(&parent2);

    QCOMPARE_NE(s1, nullptr);
    QCOMPARE_NE(s2, nullptr);

    QCOMPARE(s1->needFollowers(), false);
    QCOMPARE(s1->needFollowing(), false);
    QCOMPARE(s2->needFollowers(), true);
    QCOMPARE(s2->needFollowing(), false);

    recv->removeSelector(&parent1);
    QCOMPARE(recv->countSelector(), 1);

    QCOMPARE(recv->getSelector(&parent1), nullptr);
    QCOMPARE_NE(recv->getSelector(&parent2), nullptr);

    QCOMPARE(recv->containsSelector(&parent1), false);
    QCOMPARE(recv->containsSelector(&parent2), true);

    // recv->removeAllSelector();
}

void realtime_test::test_FirehoseReceiver_destroySelector()
{
    FirehoseReceiver *recv = FirehoseReceiver::getInstance();
    recv->removeAllSelector();
    recv->testResetCursorState();
    recv->testClearRetainedEvents();

    const QString did = "did:plc:mqxsuw5b5rhpwo4lw6iwlid5";
    QObject parent1;
    QObject parent2;
    const auto append = [&](QObject *parent) {
        AbstractPostSelector *s = AbstractPostSelector::create(
                QJsonDocument::fromJson("{\"or\":[{\"me\":{}},{\"following\":{}}]}").object(),
                parent);
        s->setDid(did);
        recv->appendSelector(s);
        return QPointer<AbstractPostSelector>(s);
    };

    // カラムを閉じるとセレクターが破棄される
    QPointer<AbstractPostSelector> s1 = append(&parent1);
    QPointer<AbstractPostSelector> s2 = append(&parent2);
    int child_index = 1;
    QPointer<AbstractPostSelector> child = s1->itemAt(child_index);
    QVERIFY(!child.isNull());
    QCOMPARE(recv->selectorIsReady(&parent1), false);
    recv->activateSelector(&parent1, 100);
    QCOMPARE(recv->selectorIsReady(&parent1), true);
    recv->removeSelector(&parent1);
    QCOMPARE(recv->getSelector(&parent1), nullptr);
    QTRY_VERIFY(s1.isNull());
    QVERIFY(child.isNull());
    QVERIFY(!s2.isNull());
    QCOMPARE(recv->selectorIsReady(&parent1), false);
    recv->removeAllSelector();
    QCOMPARE(recv->countSelector(), 0);
    QTRY_VERIFY(s2.isNull());

    // 同じキーのセレクターを追加すると、前のものは破棄される
    s1 = append(&parent1);
    s2 = append(&parent1);
    QTRY_VERIFY(s1.isNull());
    QVERIFY(!s2.isNull());
    QCOMPARE(recv->countSelector(), 1);
    recv->removeSelector(&parent1);
    QTRY_VERIFY(s2.isNull());

    // 同じキーで追加し直したときは開始前に戻る
    s1 = append(&parent1);
    QCOMPARE(recv->selectorIsReady(&parent1), false);

    // 保持データの処理中に閉じたときは、残りを処理せずに破棄される
    const QDateTime now = QDateTime::currentDateTimeUtc();
    for (int i = 0; i < 20000; i++) {
        recv->testRetainReceivedData(
                makeJetStreamMessage(did, "app.bsky.feed.post", QString("rkey%1").arg(i),
                                     QString("cid%1").arg(i), QJsonObject(), now.addSecs(-60)));
    }
    QCOMPARE(recv->testRetainedEventCount(), 20000);
    QAtomicInt backfilled_count;
    connect(
            s1.data(), &AbstractPostSelector::backfilled, s1.data(),
            [&](const QList<OperationInfo> &) { backfilled_count.ref(); }, Qt::DirectConnection);
    recv->activateSelector(&parent1, 100);
    recv->removeSelector(&parent1);
    QTRY_VERIFY(s1.isNull());
    QCOMPARE(backfilled_count.loadAcquire(), 0);

    recv->testClearRetainedEvents();
}

void realtime_test::test_FirehoseReceiver_activateSelector()
{
    // 開始の前後に受信したデータが、漏れも重複もなく順番どおりに処理される
    FirehoseReceiver *recv = FirehoseReceiver::getInstance();
    recv->removeAllSelector();
    recv->testResetCursorState();
    recv->testClearRetainedEvents();

    const QString did = "did:plc:mqxsuw5b5rhpwo4lw6iwlid5";
    const QDateTime now = QDateTime::currentDateTimeUtc();
    const auto append = [&](QObject *parent) {
        AbstractPostSelector *s = AbstractPostSelector::create(
                QJsonDocument::fromJson("{\"me\":{}}").object(), parent);
        s->setDid(did);
        recv->appendSelector(s);
        return s;
    };
    // 実際の受信と同じく、保持してからセレクターに通知する
    const auto receive = [&](int i) {
        const QByteArray message =
                makeJetStreamMessage(did, "app.bsky.feed.post", QString("rkey%1").arg(i),
                                     QString("cid%1").arg(i), QJsonObject(), now);
        recv->testRetainReceivedData(message);
        recv->testJudgeReceivedData(
                ComAtprotoSyncSubscribeReposEx::convertJetStreamMessage(message));
    };
    const auto cids = [](const QList<OperationInfo> &infos) {
        QStringList ret;
        for (const auto &info : infos) {
            ret.append(info.cid);
        }
        return ret;
    };

    // 先に開始しているカラム
    QObject other_parent;
    AbstractPostSelector *other = append(&other_parent);
    recv->activateSelector(&other_parent, 100);

    QObject parent;
    AbstractPostSelector *s = append(&parent);
    QStringList received; // 通知された順番(先に開始しているカラムは"other_"を付ける)
    QObject receiver;
    connect(s, &AbstractPostSelector::backfilled, &receiver,
            [&](const QList<OperationInfo> &infos) { received.append(cids(infos)); });
    connect(s, &AbstractPostSelector::selected, &receiver,
            [&](const QList<OperationInfo> &infos) { received.append(cids(infos)); });

    const int retained_count = 5000; // 1回では処理しきれない件数
    for (int i = 0; i < retained_count; i++) {
        receive(i);
    }
    QTest::qWait(100);
    QCOMPARE(received, QStringList()); // 開始するまでは通知されない
    connect(other, &AbstractPostSelector::selected, &receiver,
            [&](const QList<OperationInfo> &infos) {
                received.append("other_" + cids(infos).join(","));
            });

    recv->activateSelector(&parent, 100);
    QStringList expect;
    for (int i = retained_count - 100; i < retained_count; i++) {
        expect.append(QString("cid%1").arg(i));
    }
    for (int i = retained_count; i < retained_count + 100; i++) {
        receive(i);
        expect.append(QString("cid%1").arg(i));
    }
    QTRY_COMPARE(received.count(), expect.count() + 100);
    // 保持しているデータを処理している間も、ほかのカラムの判定は待たされない
    QCOMPARE(received.first(), QString("other_cid%1").arg(retained_count));
    QCOMPARE(received.filter(QRegularExpression("^cid")), expect);

    recv->removeAllSelector();
    recv->testClearRetainedEvents();
}

void realtime_test::test_FirehoseReceiver_initialCursor()
{
    FirehoseReceiver *recv = FirehoseReceiver::getInstance();
    recv->testResetCursorState();

    // 起動後最初の接続は10分前からのタイムスタンプ(マイクロ秒)
    {
        const qint64 expect = (QDateTime::currentMSecsSinceEpoch() - 10 * 60 * 1000) * 1000;
        const qint64 cursor = recv->testTakeCursor().toLongLong();
        QVERIFY2(qAbs(cursor - expect) < 5 * 1000 * 1000, QString::number(cursor).toLocal8Bit());
    }
    // 受信前に再接続した場合はリアルタイムから
    QCOMPARE(recv->testTakeCursor(), QString());

    // さかのぼる時間の設定
    recv->testResetCursorState();
    recv->setInitialLookbackMinutes(5);
    {
        const qint64 expect = (QDateTime::currentMSecsSinceEpoch() - 5 * 60 * 1000) * 1000;
        const qint64 cursor = recv->testTakeCursor().toLongLong();
        QVERIFY2(qAbs(cursor - expect) < 5 * 1000 * 1000, QString::number(cursor).toLocal8Bit());
    }
    // 0のときはさかのぼらない
    recv->testResetCursorState();
    recv->setInitialLookbackMinutes(0);
    QCOMPARE(recv->testTakeCursor(), QString());
    QCOMPARE(recv->catchingUp(), false);
    recv->setInitialLookbackMinutes(10);

    // 受信後はseqから再開(受信データの時刻が古くても受信した時刻で判断する)
    QJsonObject json;
    json.insert("seq", 24664288881LL);
    json.insert("time", "2026-08-13T06:47:43.959305Z");
    recv->testUpdateReceivedCursorState(json);
    QCOMPARE(recv->testTakeCursor(), QString("24664288882"));

    recv->testResetCursorState();
}

void realtime_test::test_FirehoseReceiver_changeServiceEndpoint()
{
    FirehoseReceiver *recv = FirehoseReceiver::getInstance();
    recv->removeAllSelector();
    recv->testResetCursorState();
    const QString original_endpoint = recv->serviceEndpoint();

    QWebSocketServer server1("server1", QWebSocketServer::NonSecureMode);
    QWebSocketServer server2("server2", QWebSocketServer::NonSecureMode);
    QVERIFY(server1.listen(QHostAddress::LocalHost, 0));
    QVERIFY(server2.listen(QHostAddress::LocalHost, 0));
    const QString endpoint1 = QString("ws://127.0.0.1:%1").arg(server1.serverPort());
    const QString endpoint2 = QString("ws://127.0.0.1:%1").arg(server2.serverPort());
    QString refused_endpoint; // 接続できないサーバー
    {
        QTcpServer closed;
        QVERIFY(closed.listen(QHostAddress::LocalHost, 0));
        refused_endpoint = QString("ws://127.0.0.1:%1").arg(closed.serverPort());
    }
    auto cursor_of = [](QWebSocket *socket) {
        return QUrlQuery(socket->requestUrl()).queryItemValue("cursor");
    };
    auto message_of = [this](const QDateTime &time, qint64 seq) {
        QJsonObject json =
                QJsonDocument::fromJson(makeJetStreamMessage("did:plc:test", "app.bsky.feed.post",
                                                             "rkey", "cid", QJsonObject(), time))
                        .object();
        QJsonObject payload = json.value("payload").toObject();
        payload.insert("seq", seq);
        json.insert("payload", payload);
        return QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact));
    };

    // 失敗して抜けるときも他のテストに影響しないように戻す
    struct Restore
    {
        FirehoseReceiver *recv;
        QString endpoint;
        ~Restore()
        {
            recv->removeAllSelector();
            QTest::qWait(500);
            recv->setServiceEndpoint(endpoint);
            recv->testResetCursorState();
            recv->testClearRetainedEvents();
            recv->forUnittest = true;
        }
    } restore { recv, original_endpoint };

    // 開始していないときは切り替えても接続しない
    recv->forUnittest = false;
    QObject parent;
    recv->appendSelector(AbstractPostSelector::create(
            QJsonDocument::fromJson("{\"not\":{\"me\":{}}}").object(), &parent));
    QCOMPARE(recv->countSelector(), 1);
    recv->changeServiceEndpoint(endpoint1);
    QTest::qWait(300);
    QVERIFY(!server1.hasPendingConnections());

    recv->start();
    QTRY_VERIFY(server1.hasPendingConnections());
    QScopedPointer<QWebSocket> client1(server1.nextPendingConnection());
    const QDateTime time = QDateTime::currentDateTimeUtc().addSecs(-60);
    {
        QSignalSpy spy(recv, SIGNAL(receivingChanged(bool)));
        client1->sendTextMessage(message_of(time, 29768009922LL));
        QTRY_VERIFY(spy.count() > 0);
    }

    // 監視タイマー(約40秒)を待たずに切り替わり、seqではなく時刻から再開する
    recv->changeServiceEndpoint(endpoint2);
    QTRY_VERIFY(server2.hasPendingConnections());
    QScopedPointer<QWebSocket> client2(server2.nextPendingConnection());
    QCOMPARE(cursor_of(client2.data()), QString::number(time.toMSecsSinceEpoch() * 1000));
    {
        QSignalSpy spy(recv, SIGNAL(receivingChanged(bool)));
        client2->sendTextMessage(message_of(time.addSecs(1), 28784486505LL));
        QTRY_VERIFY(spy.count() > 0);
    }
    // 同じサーバーへの再接続はseqから再開する
    QCOMPARE(recv->testTakeCursor(), QString("28784486506"));

    // 接続に失敗しているときに切り替えても接続する
    {
        QSignalSpy spy(recv, SIGNAL(errorOccurred(const QString &, const QString &)));
        recv->changeServiceEndpoint(refused_endpoint);
        QTRY_VERIFY(spy.count() > 0);
        QTRY_COMPARE(recv->status(), FirehoseReceiver::FirehoseReceiverStatus::Error);
    }
    recv->changeServiceEndpoint(endpoint1);
    QTRY_VERIFY(server1.hasPendingConnections());
    QScopedPointer<QWebSocket> client3(server1.nextPendingConnection());
    QCOMPARE(cursor_of(client3.data()),
             QString::number(time.addSecs(1).toMSecsSinceEpoch() * 1000));

    // 接続処理の途中(応答を返さないサーバー)で切り替えても接続する
    QTcpServer silent;
    QVERIFY(silent.listen(QHostAddress::LocalHost, 0));
    recv->changeServiceEndpoint(QString("ws://127.0.0.1:%1").arg(silent.serverPort()));
    QTRY_VERIFY(silent.hasPendingConnections());
    QTRY_COMPARE(recv->status(), FirehoseReceiver::FirehoseReceiverStatus::Connecting);
    recv->changeServiceEndpoint(endpoint2);
    QTRY_VERIFY(server2.hasPendingConnections());
    QScopedPointer<QWebSocket> client4(server2.nextPendingConnection());
    QTRY_COMPARE(recv->status(), FirehoseReceiver::FirehoseReceiverStatus::Connected);
}

void realtime_test::test_FirehoseReceiver_catchingUp()
{
    FirehoseReceiver *recv = FirehoseReceiver::getInstance();
    recv->testResetCursorState();
    QCOMPARE(recv->catchingUp(), false);
    QVERIFY(recv->testSubscribeCollections().contains("app.bsky.feed.like"));

    // 最初の接続はさかのぼり受信なので追いつくまでいいねを購読しない
    {
        QSignalSpy spy(recv, SIGNAL(catchingUpChanged(bool)));
        QVERIFY(!recv->testTakeCursor().isEmpty());
        QCOMPARE(spy.count(), 1);
        QCOMPARE(recv->catchingUp(), true);
    }
    QCOMPARE(recv->testSubscribeCollections(),
             QStringList() << "app.bsky.feed.post"
                           << "app.bsky.feed.repost"
                           << "app.bsky.graph.follow"
                           << "app.bsky.graph.listitem");

    QJsonObject json;
    // 現在時刻から離れている間は追いつき中のまま
    json.insert("time", QDateTime::currentDateTimeUtc().addSecs(-60).toString(Qt::ISODateWithMs));
    recv->testUpdateCatchingUpState(json);
    QCOMPARE(recv->catchingUp(), true);
    // 現在時刻に近づいたら追いついた
    {
        QSignalSpy spy(recv, SIGNAL(catchingUpChanged(bool)));
        json.insert("time",
                    QDateTime::currentDateTimeUtc().addSecs(-1).toString(Qt::ISODateWithMs));
        recv->testUpdateCatchingUpState(json);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(recv->catchingUp(), false);
    }
    QVERIFY(recv->testSubscribeCollections().contains("app.bsky.feed.like"));

    // 受信前の再接続でリアルタイムからの受信になった場合も追いつき中を解除する
    recv->testResetCursorState();
    recv->testTakeCursor();
    QCOMPARE(recv->catchingUp(), true);
    QCOMPARE(recv->testTakeCursor(), QString());
    QCOMPARE(recv->catchingUp(), false);

    recv->testResetCursorState();
}

void realtime_test::test_FirehoseReceiver_retainReceivedData()
{
    FirehoseReceiver *recv = FirehoseReceiver::getInstance();
    recv->setInitialLookbackMinutes(10);
    recv->testClearRetainedEvents();

    const QDateTime now = QDateTime::currentDateTimeUtc();
    QJsonObject post;
    post.insert("$type", "app.bsky.feed.post");
    post.insert("text", "post");
    QJsonObject repost;
    repost.insert("$type", "app.bsky.feed.repost");

    // いいねは保持しない
    QFile file(":/data/jetstream/commit_create.json");
    QVERIFY(file.open(QFile::ReadOnly));
    recv->testRetainReceivedData(file.readAll());
    QCOMPARE(recv->testRetainedEventCount(), 0);

    // ポストとリポストを保持して、新しいものから設定の時間より古いものは捨てる
    recv->testRetainReceivedData(makeJetStreamMessage("did:plc:a", "app.bsky.feed.post", "1",
                                                      "cid1", post, now.addSecs(-20 * 60)));
    QCOMPARE(recv->testRetainedEventCount(), 1);
    recv->testRetainReceivedData(makeJetStreamMessage("did:plc:a", "app.bsky.feed.post", "2",
                                                      "cid2", post, now.addSecs(-5 * 60)));
    QCOMPARE(recv->testRetainedEventCount(), 1);
    recv->testRetainReceivedData(
            makeJetStreamMessage("did:plc:a", "app.bsky.feed.repost", "3", "cid3", repost, now));
    QCOMPARE(recv->testRetainedEventCount(), 2);

    // さかのぼらない設定にしたら保持しない
    recv->setInitialLookbackMinutes(0);
    QCOMPARE(recv->testRetainedEventCount(), 0);
    recv->testRetainReceivedData(
            makeJetStreamMessage("did:plc:a", "app.bsky.feed.post", "4", "cid4", post, now));
    QCOMPARE(recv->testRetainedEventCount(), 0);

    recv->setInitialLookbackMinutes(10);
    recv->testClearRetainedEvents();
}

void realtime_test::test_JetStreamV2MessageParsing()
{
    ComAtprotoSyncSubscribeReposEx client;

    QSignalSpy receivedSpy(&client, &ComAtprotoSyncSubscribeReposEx::received);
    QSignalSpy errorSpy(&client, &ComAtprotoSyncSubscribeReposEx::errorOccurred);

    QFile fileCreate(":/data/jetstream/commit_create.json");
    QVERIFY(fileCreate.open(QFile::ReadOnly));
    client.testMessageReceivedFromJetStream(fileCreate.readAll());

    QCOMPARE(receivedSpy.count(), 1);
    QCOMPARE(errorSpy.count(), 0);
    {
        QList<QVariant> args = receivedSpy.takeFirst();
        QCOMPARE(args.at(0).toString(), "#commit");
        QJsonObject json = args.at(1).toJsonObject();
        QCOMPARE(json.value("repo").toString(), "did:plc:7e6kocyzb77xkncplrkoojej");
        QCOMPARE(json.value("rev").toString(), "3msx2efqjtc27");
        QCOMPARE(json.value("time").toString(), "2026-08-13T06:47:43.959305Z");
        QCOMPARE(json.value("seq").toVariant().toLongLong(), 24664288881LL);
        QCOMPARE(json.value("commit").toObject().value("$link").toString(),
                 "bafyreigwnxqttkhzha2ig4io6wwht3qiugtor4ruglceyfdbnyq53a55fe");

        QJsonArray ops = json.value("ops").toArray();
        QCOMPARE(ops.count(), 1);
        QCOMPARE(ops.at(0).toObject().value("action").toString(), "create");
        QCOMPARE(ops.at(0).toObject().value("path").toString(), "app.bsky.feed.like/3msx2efqdxs27");
        QCOMPARE(ops.at(0).toObject().value("cid").toObject().value("$link").toString(),
                 "bafyreigwnxqttkhzha2ig4io6wwht3qiugtor4ruglceyfdbnyq53a55fe");

        QJsonArray blocks = json.value("blocks").toArray();
        QCOMPARE(blocks.count(), 1);
        QCOMPARE(blocks.at(0).toObject().value("uri").toString(),
                 "at://did:plc:7e6kocyzb77xkncplrkoojej/app.bsky.feed.like/3msx2efqdxs27");
        QCOMPARE(blocks.at(0).toObject().value("value").toObject().value("$type").toString(),
                 "app.bsky.feed.like");
    }

    // delete: no record -> cid is null and blocks is empty
    QFile fileDelete(":/data/jetstream/commit_delete.json");
    QVERIFY(fileDelete.open(QFile::ReadOnly));
    client.testMessageReceivedFromJetStream(fileDelete.readAll());

    QCOMPARE(receivedSpy.count(), 1);
    QCOMPARE(errorSpy.count(), 0);
    {
        QList<QVariant> args = receivedSpy.takeFirst();
        QJsonObject json = args.at(1).toJsonObject();
        QJsonArray ops = json.value("ops").toArray();
        QCOMPARE(ops.count(), 1);
        QCOMPARE(ops.at(0).toObject().value("action").toString(), "delete");
        QVERIFY(ops.at(0).toObject().value("cid").isNull());
        QCOMPARE(json.value("blocks").toArray().count(), 0);
    }

    // #identity is not handled yet: silently ignored, no signal at all
    QFile fileIdentity(":/data/jetstream/identity.json");
    QVERIFY(fileIdentity.open(QFile::ReadOnly));
    client.testMessageReceivedFromJetStream(fileIdentity.readAll());
    QCOMPARE(receivedSpy.count(), 0);
    QCOMPARE(errorSpy.count(), 0);

    // a server "error" frame is reported and does not emit "received"
    QFile fileError(":/data/jetstream/error.json");
    QVERIFY(fileError.open(QFile::ReadOnly));
    client.testMessageReceivedFromJetStream(fileError.readAll());
    QCOMPARE(receivedSpy.count(), 0);
    QCOMPARE(errorSpy.count(), 1);
    {
        QList<QVariant> args = errorSpy.takeFirst();
        QCOMPARE(args.at(0).toString(), "ConsumerTooSlow");
        QVERIFY(args.at(1).toString().contains("cursor=42"));
    }

    // unreadable JSON is reported as InvalidData
    client.testMessageReceivedFromJetStream(QByteArray("not json"));
    QCOMPARE(receivedSpy.count(), 0);
    QCOMPARE(errorSpy.count(), 1);
    QCOMPARE(errorSpy.takeFirst().at(0).toString(), "InvalidData");
}

void realtime_test::test_JetStreamV2ErrorFrameCloseOnWorkerThread()
{
    // FirehoseReceiverと同じくクライアントを別スレッドへ移した状態で、
    // 受信処理(ワーカースレッド)からの切断がスレッドをまたいだ操作にならないことを確認する
    QTest::failOnWarning(QRegularExpression("another thread|different thread|device not open"));

    QWebSocketServer server("realtime_test", QWebSocketServer::NonSecureMode);
    QVERIFY(server.listen(QHostAddress::LocalHost, 0));
    connect(&server, &QWebSocketServer::newConnection, this, [&server]() {
        QWebSocket *socket = server.nextPendingConnection();
        for (int i = 0; i < 100; i++) {
            socket->sendTextMessage(
                    "{\"$type\":\"message\",\"payload\":{\"$type\":\"x#identity\"}}");
        }
        // サーバー側からは切断せず、クライアント側のclose()で切断させる
        socket->sendTextMessage(
                "{\"$type\":\"error\",\"error\":\"ConsumerTooSlow\",\"message\":\"test\"}");
    });

    ComAtprotoSyncSubscribeReposEx client;
    QThread thread;
    client.moveToThread(&thread);
    thread.start();

    // ワーカースレッドから発行されるシグナルをこのスレッドで受ける
    QStringList errors;
    int disconnected = 0;
    connect(&client, &ComAtprotoSyncSubscribeReposEx::errorOccurred, this,
            [&errors](const QString &code, const QString &) { errors.append(code); });
    connect(&client, &ComAtprotoSyncSubscribeReposEx::disconnectFromService, this,
            [&disconnected]() { disconnected++; });

    client.open(QUrl(QString("ws://127.0.0.1:%1").arg(server.serverPort())),
                ComAtprotoSyncSubscribeReposEx::SubScribeMode::JetStream);

    QTRY_COMPARE_WITH_TIMEOUT(disconnected, 1, 10 * 1000);
    QCOMPARE(errors, QStringList() << "ConsumerTooSlow");
    QTRY_COMPARE(client.state(), QAbstractSocket::UnconnectedState);

    thread.quit();
    thread.wait();
}

void realtime_test::test_Websock()
{

#if 0
    FirehoseReceiver *recv = FirehoseReceiver::getInstance();
    QObject parent1;
    recv->appendSelector(AbstractPostSelector::create(
            QJsonDocument::fromJson("{\"not\":{\"me\":{}}}").object(), &parent1));
    // recv->setServiceEndpoint(m_server.serverUrl().toString());
    recv->getSelector(&parent1)->setDid("did:plc:mqxsuw5b5rhpwo4lw6iwlid5");
    recv->getSelector(&parent1)->setReady(true);

    {
        QSignalSpy spy(recv, SIGNAL(connectedToService()));
        recv->start();
        spy.wait();
        QCOMPARE(spy.count(), 1);
    }
    {
        QSignalSpy spy(recv->getSelector(&parent1), &AbstractPostSelector::selected);
        spy.wait(60 * 1000);
        qDebug().noquote() << "selected : spy.count" << spy.count();
        QCOMPARE(spy.count() , 1);
    }
    {
        QSignalSpy spy(recv, SIGNAL(disconnectFromService()));
        qDebug().noquote() << "before removeSelector";
        recv->removeSelector(&parent1);
        spy.wait();
        QCOMPARE(spy.count(), 1);
    }
#endif
}

void realtime_test::test_RealtimeFeedListModel()
{
    QString uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/realtime/1", "id", "pass", "did:plc:mqxsuw5b5rhpwo4lw6iwlid5",
            "handle", "email", "accessJwt", "refreshJwt", true);

    RealtimeFeedListModel model;
    model.setAccount(uuid);

    // model.setSelectorJson("{\"not\":{\"me\":{}}}");
    // model.setSelectorJson("{\"not\":{\"following\":{}}}");
    // model.setSelectorJson("{\"not\":{\"followers\":{}}}");
    model.setSelectorJson("{\"or\": [{\"following\": {}},{\"followers\": {}},{\"list\": "
                          "{\"uri\":\"at://did:plc:mqxsuw5b5rhpwo4lw6iwlid5/app.bsky.graph.list/"
                          "3kcj52ovctd2h\",\"name\":\"My Accounts\"}}]}");
    {
        QSignalSpy spy(&model, SIGNAL(runningChanged()));
        model.getLatest();
        spy.wait(20 * 1000);
        QCOMPARE(spy.count(), 2);
    }

    qDebug().noquote() << "---------------------------";
    model.getLatest();

    FirehoseReceiver *recv = FirehoseReceiver::getInstance();
    AbstractPostSelector *s = recv->getSelector(&model);
    QCOMPARE_NE(s, nullptr);

    {
        QSignalSpy spy(recv, SIGNAL(connectedToService()));
        recv->start();
        spy.wait();
        QCOMPARE(spy.count(), 1);
    }

    QCOMPARE(s->did(), "did:plc:mqxsuw5b5rhpwo4lw6iwlid5");
    QCOMPARE(recv->selectorIsReady(&model), true);
    QCOMPARE(s->needFollowing(), true);
    QCOMPARE(s->needFollowers(), true);

    QJsonDocument json_doc;

    qDebug().noquote() << "---------------------------";
    json_doc = loadJson(":/data/realtimemodel/recv_data_1.json");
    QVERIFY(json_doc.isObject());
    QCOMPARE(model.rowCount(), 0);
    {
        QSignalSpy spy(&model, SIGNAL(rowsInserted(const QModelIndex &, int, int)));
        recv->testReceived(json_doc.object());
        spy.wait();
        QCOMPARE(spy.count(), 1);
    }
    QCOMPARE(model.rowCount(), 1);

    QVERIFY(model.item(0, TimelineListModel::CidRole).toString()
            == "bafyreigoon4vpg3axqlvrzyxcpmwh4ihra4hbqd5uh3e774bbjjnla5ajq");
    QCOMPARE(model.item(0, TimelineListModel::RecordTextPlainRole).toString(), "reply3");
    // リプライ先は同じgetPostsのリクエストで取得する
    {
        const QList<OperationInfo> infos = s->getOperationInfos(json_doc.object());
        QCOMPARE(infos.count(), 1);
        QCOMPARE(infos.first().reply_parent_uri,
                 "at://did:plc:mqxsuw5b5rhpwo4lw6iwlid5/app.bsky.feed.post/3kx6eow2kyr25");
    }
    QCOMPARE(model.item(0, TimelineListModel::HasReplyRole).toBool(), true);
    QCOMPARE(model.item(0, TimelineListModel::ReplyParentDisplayNameRole).toString(), "iori2");
    QCOMPARE(model.item(0, TimelineListModel::ReplyParentHandleRole).toString(),
             "ioriayane2.bsky.social");

    // ポスト取得より前のリアクションは取得したカウントに含まれているので加算しない
    {
        const QString uri =
                "at://did:plc:l4fsx4ujos7uw7n4ijq2ulgs/app.bsky.feed.post/3kx6ffqxzkj2u";
        const QString cid = "bafyreigoon4vpg3axqlvrzyxcpmwh4ihra4hbqd5uh3e774bbjjnla5ajq";
        const int like_count = model.item(0, TimelineListModel::LikeCountRole).toInt();
        recv->testJudgeReceivedData(
                makeLikeData(uri, cid, QDateTime::currentDateTimeUtc().addSecs(-10 * 60)));
        QTest::qWait(200);
        QCOMPARE(model.item(0, TimelineListModel::LikeCountRole).toInt(), like_count);
        // 取得後のリアクションは反映する
        recv->testJudgeReceivedData(
                makeLikeData(uri, cid, QDateTime::currentDateTimeUtc().addSecs(10 * 60)));
        QTRY_COMPARE(model.item(0, TimelineListModel::LikeCountRole).toInt(), like_count + 1);
    }

    qDebug().noquote() << "---------------------------";
    uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/realtime/2", "id", "pass", "did:plc:mqxsuw5b5rhpwo4lw6iwlid5",
            "handle", "email", "accessJwt", "refreshJwt", true);
    model.setAccount(uuid);
    json_doc = loadJson(":/data/realtimemodel/recv_data_2.json");
    QVERIFY(json_doc.isObject());
    {
        QSignalSpy spy(&model, SIGNAL(rowsInserted(const QModelIndex &, int, int)));
        recv->testReceived(json_doc.object());
        spy.wait();
        QCOMPARE(spy.count(), 1);
    }
    QCOMPARE(model.rowCount(), 2);

    QVERIFY(model.item(0, TimelineListModel::CidRole).toString()
            == "bafyreiadfsi4feaygror6ekk5j7mlhquau7zbf3jlxasmjjcsdjs75zbjq");
    QCOMPARE(model.item(0, TimelineListModel::RecordTextPlainRole).toString(), "update hagoromo");
    QCOMPARE(model.item(0, TimelineListModel::IsRepostedByRole).toBool(), true);
    QCOMPARE(model.item(0, TimelineListModel::RepostedByDisplayNameRole).toString(), "");
    QVERIFY(model.item(0, TimelineListModel::RepostedByHandleRole).toString()
            == "ioriayane.bsky.social");

    QVERIFY(model.item(1, TimelineListModel::CidRole).toString()
            == "bafyreigoon4vpg3axqlvrzyxcpmwh4ihra4hbqd5uh3e774bbjjnla5ajq");
    QCOMPARE(model.item(1, TimelineListModel::RecordTextPlainRole).toString(), "reply3");
    QCOMPARE(model.item(1, TimelineListModel::IsRepostedByRole).toBool(), false);
    QCOMPARE(model.item(0, TimelineListModel::HasReplyRole).toBool(), false);

    // /////////////////

    qDebug().noquote() << "---------------------------";
    uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/realtime/3", "id", "pass", "did:plc:mqxsuw5b5rhpwo4lw6iwlid5",
            "handle", "email", "accessJwt", "refreshJwt", true);
    model.setAccount(uuid);
    json_doc = loadJson(":/data/realtimemodel/recv_data_3.json");
    recv->testReceived(json_doc.object());
    QCOMPARE(model.rowCount(), 2);

    qDebug().noquote() << "---------------------------";
    json_doc = loadJson(":/data/realtimemodel/recv_data_4.json");
    recv->testReceived(json_doc.object());
    QCOMPARE(model.rowCount(), 2);

    qDebug().noquote() << "---------------------------";
    json_doc = loadJson(":/data/realtimemodel/recv_data_3.json");
    QVERIFY(json_doc.isObject());
    {
        QSignalSpy spy(&model, SIGNAL(rowsInserted(const QModelIndex &, int, int)));
        recv->testReceived(json_doc.object());
        spy.wait();
        QCOMPARE(spy.count(), 1);
    }
    QCOMPARE(model.rowCount(), 3);
    QVERIFY(model.item(0, TimelineListModel::CidRole).toString()
            == "bafyreigoon4vpg3axqlvrzyxcpmwh4ihra4hbqd5uh3e774bbjjnla5ajq3");
    QCOMPARE(model.item(0, TimelineListModel::RecordTextPlainRole).toString(), "post 3");
    QCOMPARE(model.item(0, TimelineListModel::IsRepostedByRole).toBool(), false);

    // ///////////////////

    qDebug().noquote() << "---------------------------";
    uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/realtime/4", "id", "pass", "did:plc:mqxsuw5b5rhpwo4lw6iwlid5",
            "handle", "email", "accessJwt", "refreshJwt", true);
    model.setAccount(uuid);
    json_doc = loadJson(":/data/realtimemodel/recv_data_5.json");
    recv->testReceived(json_doc.object());
    QCOMPARE(model.rowCount(), 3);

    qDebug().noquote() << "---------------------------";
    json_doc = loadJson(":/data/realtimemodel/recv_data_6.json");
    recv->testReceived(json_doc.object());
    QCOMPARE(model.rowCount(), 3);

    qDebug().noquote() << "---------------------------";
    json_doc = loadJson(":/data/realtimemodel/recv_data_5.json");
    QVERIFY(json_doc.isObject());
    {
        QSignalSpy spy(&model, SIGNAL(rowsInserted(const QModelIndex &, int, int)));
        recv->testReceived(json_doc.object());
        spy.wait();
        QCOMPARE(spy.count(), 1);
    }
    QCOMPARE(model.rowCount(), 4);
    QVERIFY(model.item(0, TimelineListModel::CidRole).toString()
            == "bafyreigoon4vpg3axqlvrzyxcpmwh4ihra4hbqd5uh3e774bbjjnla5ajq5");
    QCOMPARE(model.item(0, TimelineListModel::RecordTextPlainRole).toString(), "post 5");
    QCOMPARE(model.item(0, TimelineListModel::IsRepostedByRole).toBool(), false);
}

void realtime_test::test_RealtimeFeedListModel_recoverAfterError()
{
    // getLatest() を初めて実行したときの一連の処理
    //（following/followers/list の取得 -> finishGetting()）の途中でエラーが
    // 発生した場合に、次回の getLatest() で最初からやり直せることを確認する。

    FirehoseReceiver *recv = FirehoseReceiver::getInstance();

    // getFollows のレスポンスが用意されていないサービスを使ってエラーを起こす
    QString uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/realtime/error", "id", "pass",
            "did:plc:mqxsuw5b5rhpwo4lw6iwlid5", "handle", "email", "accessJwt", "refreshJwt", true);

    RealtimeFeedListModel model;
    model.setAccount(uuid);
    model.setSelectorJson("{\"following\": {}}");

    QCOMPARE(recv->containsSelector(&model), false);

    {
        QSignalSpy spy(&model, SIGNAL(runningChanged()));
        model.getLatest();
        spy.wait(20 * 1000);
    }

    // finishGetting() に到達できなかったので、不完全な selector が残っていない
    // （= 次回 getLatest() が最初からやり直せる状態になっている）ことを確認する
    QCOMPARE(recv->containsSelector(&model), false);
    QCOMPARE(model.receiving(), false);

    // 同じ selectorJson のまま、正常にレスポンスが返るサービスへ切り替えて再実行する
    uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/realtime/1", "id", "pass", "did:plc:mqxsuw5b5rhpwo4lw6iwlid5",
            "handle", "email", "accessJwt", "refreshJwt", true);
    model.setAccount(uuid);

    {
        QSignalSpy spy(&model, SIGNAL(runningChanged()));
        model.getLatest();
        spy.wait(20 * 1000);
    }

    AbstractPostSelector *s = recv->getSelector(&model);
    QCOMPARE_NE(s, nullptr);
    QCOMPARE(recv->selectorIsReady(&model), true);
    QTRY_COMPARE(s->ready(), true);

    recv->removeSelector(&model);
}

void realtime_test::test_RealtimeFeedListModel_backfill()
{
    FirehoseReceiver *recv = FirehoseReceiver::getInstance();
    recv->testResetCursorState();

    QString uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/realtime/1", "id", "pass", "did:plc:mqxsuw5b5rhpwo4lw6iwlid5",
            "handle", "email", "accessJwt", "refreshJwt", true);

    RealtimeFeedListModel model;
    model.setAccount(uuid);
    model.setSelectorJson("{\"or\": [{\"following\": {}},{\"followers\": {}}]}");
    {
        QSignalSpy spy(&model, SIGNAL(runningChanged()));
        model.getLatest();
        spy.wait(20 * 1000);
        QCOMPARE(spy.count(), 2);
    }
    QCOMPARE(recv->selectorIsReady(&model), true);
    QCOMPARE(model.running(), false);

    // 追いつくまでは取得せずに溜めておく
    // (getPostsのレスポンスには受信する150件すべてのポストが含まれている)
    recv->testSetCatchingUp(true);
    QCOMPARE(model.running(), true);
    const QJsonDocument json_doc = loadJson(":/data/realtimemodel/recv_data_1.json");
    QVERIFY(json_doc.isObject());
    for (int i = 0; i < 150; i++) {
        recv->testReceived(makeBackfillPostData(json_doc.object(), i));
    }
    QTest::qWait(500);
    QCOMPARE(model.rowCount(), 0);

    uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/realtime/5", "id", "pass", "did:plc:mqxsuw5b5rhpwo4lw6iwlid5",
            "handle", "email", "accessJwt", "refreshJwt", true);
    model.setAccount(uuid);

    // 追いついたら新しいものから上限件数まで取得する
    recv->testSetCatchingUp(false);
    QCOMPARE(model.running(), false);
    QTRY_COMPARE_WITH_TIMEOUT(model.rowCount(), 100, 10 * 1000);
    QTest::qWait(500);
    QCOMPARE(model.rowCount(), 100);
    QCOMPARE(model.item(0, TimelineListModel::CidRole).toString(), "bafyreibackfill149");
    QCOMPARE(model.item(0, TimelineListModel::RecordTextPlainRole).toString(), "backfill 149");
    QCOMPARE(model.item(99, TimelineListModel::CidRole).toString(), "bafyreibackfill050");
    QCOMPARE(model.item(99, TimelineListModel::RecordTextPlainRole).toString(), "backfill 50");

    recv->testResetCursorState();
}

void realtime_test::test_RealtimeFeedListModel_retainedData()
{
    FirehoseReceiver *recv = FirehoseReceiver::getInstance();
    recv->testResetCursorState();
    recv->setInitialLookbackMinutes(10);
    recv->testClearRetainedEvents();

    // カラムの開始前に受信したデータ(recv_data_1.jsonと同じポストと、対象外のユーザーのポスト)
    const QJsonDocument json_doc = loadJson(":/data/realtimemodel/recv_data_1.json");
    QVERIFY(json_doc.isObject());
    const QJsonObject record = json_doc.object()
                                       .value("blocks")
                                       .toArray()
                                       .first()
                                       .toObject()
                                       .value("value")
                                       .toObject();
    const QDateTime now = QDateTime::currentDateTimeUtc();
    recv->testRetainReceivedData(makeJetStreamMessage("did:plc:unknownuser", "app.bsky.feed.post",
                                                      "3kx6ffqxzkj2a", "bafyreiunknown", record,
                                                      now.addSecs(-2 * 60)));
    recv->testRetainReceivedData(makeJetStreamMessage(
            "did:plc:l4fsx4ujos7uw7n4ijq2ulgs", "app.bsky.feed.post", "3kx6ffqxzkj2u",
            "bafyreigoon4vpg3axqlvrzyxcpmwh4ihra4hbqd5uh3e774bbjjnla5ajq", record,
            now.addSecs(-1 * 60)));
    QCOMPARE(recv->testRetainedEventCount(), 2);

    QString uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/realtime/1", "id", "pass", "did:plc:mqxsuw5b5rhpwo4lw6iwlid5",
            "handle", "email", "accessJwt", "refreshJwt", true);

    RealtimeFeedListModel model;
    model.setAccount(uuid);
    model.setSelectorJson("{\"or\": [{\"following\": {}},{\"followers\": {}}]}");
    {
        QSignalSpy spy(&model, SIGNAL(runningChanged()));
        model.getLatest();
        spy.wait(20 * 1000);
        QCOMPARE(spy.count(), 2);
    }

    // 開始前に受信していたデータから条件に合うものが表示される
    QTRY_COMPARE_WITH_TIMEOUT(model.rowCount(), 1, 10 * 1000);
    QCOMPARE(model.item(0, TimelineListModel::CidRole).toString(),
             "bafyreigoon4vpg3axqlvrzyxcpmwh4ihra4hbqd5uh3e774bbjjnla5ajq");

    // 保持データから表示したポストへのリアクションも反映される
    const int like_count = model.item(0, TimelineListModel::LikeCountRole).toInt();
    recv->testJudgeReceivedData(
            makeLikeData("at://did:plc:l4fsx4ujos7uw7n4ijq2ulgs/app.bsky.feed.post/3kx6ffqxzkj2u",
                         "bafyreigoon4vpg3axqlvrzyxcpmwh4ihra4hbqd5uh3e774bbjjnla5ajq",
                         QDateTime::currentDateTimeUtc().addSecs(10 * 60)));
    QTRY_COMPARE(model.item(0, TimelineListModel::LikeCountRole).toInt(), like_count + 1);

    recv->testClearRetainedEvents();
}

void realtime_test::test_RealtimeFeedListModel_repostSamePost()
{
    // 同じポストを複数のユーザーがリポストしたときはTimelineListModelと同様に
    // 1行だけ表示し、後からリポストしたユーザーの情報で先頭へ移動する
    FirehoseReceiver *recv = FirehoseReceiver::getInstance();
    recv->testResetCursorState();

    QString uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/realtime/1", "id", "pass", "did:plc:mqxsuw5b5rhpwo4lw6iwlid5",
            "handle", "email", "accessJwt", "refreshJwt", true);

    RealtimeFeedListModel model;
    model.setAccount(uuid);
    model.setSelectorJson("{\"or\": [{\"following\": {}},{\"followers\": {}}]}");
    {
        QSignalSpy spy(&model, SIGNAL(runningChanged()));
        model.getLatest();
        spy.wait(20 * 1000);
        QCOMPARE(spy.count(), 2);
    }
    QCOMPARE(recv->selectorIsReady(&model), true);

    const QString post_uri =
            "at://did:plc:73l5atmh7p3fn3xigbp6ao5x/app.bsky.feed.post/3kxfojryix22r";
    const QString post_cid = "bafyreiadfsi4feaygror6ekk5j7mlhquau7zbf3jlxasmjjcsdjs75zbjq";
    const QString uuid_1 = uuid;
    const QString uuid_2 = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/realtime/2", "id", "pass", "did:plc:mqxsuw5b5rhpwo4lw6iwlid5",
            "handle", "email", "accessJwt", "refreshJwt", true);
    const QDateTime now = QDateTime::currentDateTimeUtc();

    // Bがリポスト
    model.setAccount(uuid_2);
    {
        QSignalSpy spy(&model, SIGNAL(rowsInserted(const QModelIndex &, int, int)));
        recv->testReceived(makeRepostData("did:plc:l4fsx4ujos7uw7n4ijq2ulgs", "3kxqbv4cbm32k",
                                          "bafyreirepostb", post_uri, post_cid, now));
        spy.wait();
        QCOMPARE(spy.count(), 1);
    }
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.item(0, TimelineListModel::CidRole).toString(), post_cid);
    QCOMPARE(model.item(0, TimelineListModel::IsRepostedByRole).toBool(), true);
    const QString handle_b = model.item(0, TimelineListModel::RepostedByHandleRole).toString();
    QVERIFY(!handle_b.isEmpty());

    // 別のポストを受信
    model.setAccount(uuid_1);
    {
        QSignalSpy spy(&model, SIGNAL(rowsInserted(const QModelIndex &, int, int)));
        recv->testReceived(loadJson(":/data/realtimemodel/recv_data_1.json").object());
        spy.wait();
        QCOMPARE(spy.count(), 1);
    }
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.item(1, TimelineListModel::CidRole).toString(), post_cid);

    // Cがリポスト -> 行は増えずに先頭へ移動してCのリポストになる
    model.setAccount(uuid_2);
    {
        QSignalSpy spy_insert(&model, SIGNAL(rowsInserted(const QModelIndex &, int, int)));
        QSignalSpy spy_move(
                &model, SIGNAL(rowsMoved(const QModelIndex &, int, int, const QModelIndex &, int)));
        recv->testReceived(makeRepostData("did:plc:ipj5qejfoqu6eukvt72uhyit", "3kxqbv4cbm33k",
                                          "bafyreirepostc", post_uri, post_cid, now.addSecs(1)));
        spy_move.wait();
        QCOMPARE(spy_move.count(), 1);
        QCOMPARE(spy_insert.count(), 0);
    }
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.item(0, TimelineListModel::CidRole).toString(), post_cid);
    QCOMPARE(model.item(0, TimelineListModel::IsRepostedByRole).toBool(), true);
    QCOMPARE(model.item(0, TimelineListModel::RepostedByHandleRole).toString(),
             "ioriayane.relog.tech");
    QCOMPARE(model.item(1, TimelineListModel::CidRole).toString(),
             "bafyreigoon4vpg3axqlvrzyxcpmwh4ihra4hbqd5uh3e774bbjjnla5ajq");

    // 表示対象外のリポスト(セルフリポスト)は表示中のCのリポストを維持する
    model.setVisibleRepostOfOwn(false);
    {
        QSignalSpy spy(
                &model,
                SIGNAL(dataChanged(const QModelIndex &, const QModelIndex &, const QList<int> &)));
        recv->testReceived(makeRepostData("did:plc:73l5atmh7p3fn3xigbp6ao5x", "3kxqbv4cbm34k",
                                          "bafyreirepostself", post_uri, post_cid, now.addSecs(2)));
        spy.wait();
        QVERIFY(spy.count() >= 1);
    }
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.item(0, TimelineListModel::CidRole).toString(), post_cid);
    QCOMPARE(model.item(0, TimelineListModel::RepostedByHandleRole).toString(),
             "ioriayane.relog.tech");

    recv->removeSelector(&model);
}

void realtime_test::test_RealtimeFeedListModel_editedPost()
{
    // 編集前のポストが一覧にあるときは、行を追加せずに編集後の内容にする
    FirehoseReceiver *recv = FirehoseReceiver::getInstance();
    recv->testResetCursorState();

    QString uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/realtime/1", "id", "pass", "did:plc:mqxsuw5b5rhpwo4lw6iwlid5",
            "handle", "email", "accessJwt", "refreshJwt", true);

    RealtimeFeedListModel model;
    model.setAccount(uuid);
    model.setSelectorJson("{\"or\": [{\"following\": {}},{\"followers\": {}}]}");
    {
        QSignalSpy spy(&model, SIGNAL(runningChanged()));
        model.getLatest();
        spy.wait(20 * 1000);
        QCOMPARE(spy.count(), 2);
    }

    const QString post_uri =
            "at://did:plc:73l5atmh7p3fn3xigbp6ao5x/app.bsky.feed.post/3kxfojryix22r";
    const QString old_cid = "bafyreiadfsi4feaygror6ekk5j7mlhquau7zbf3jlxasmjjcsdjs75zbjq";
    const QString new_cid = "bafyreieditedpost";
    const QDateTime now = QDateTime::currentDateTimeUtc();
    const auto receiveRepost = [&](const QString &response, const QString &rkey, int offset) {
        model.setAccount(AccountManager::getInstance()->updateAccount(
                QString(), m_service + response, "id", "pass", "did:plc:mqxsuw5b5rhpwo4lw6iwlid5",
                "handle", "email", "accessJwt", "refreshJwt", true));
        recv->testReceived(makeRepostData("did:plc:l4fsx4ujos7uw7n4ijq2ulgs", rkey,
                                          "bafyreirepost" + rkey, post_uri, old_cid,
                                          now.addSecs(offset)));
    };

    receiveRepost("/realtime/2", "3kxqbv4cbm32k", 0);
    QTRY_COMPARE(model.rowCount(), 1);
    QCOMPARE(model.item(0, TimelineListModel::CidRole).toString(), old_cid);

    receiveRepost("/realtime/6", "3kxqbv4cbm33k", 1);
    QTRY_COMPARE(model.item(0, TimelineListModel::CidRole).toString(), new_cid);
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.item(0, TimelineListModel::RecordTextPlainRole).toString(), "edited text");

    // 取り込みの遅れた応答で編集前に戻さない
    receiveRepost("/realtime/2", "3kxqbv4cbm34k", 2);
    QTest::qWait(500);
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.item(0, TimelineListModel::CidRole).toString(), new_cid);

    recv->removeSelector(&model);
}

void realtime_test::test_RealtimeFeedListModel_receiveEditedPost()
{
    // ポストの編集(update)を受信したら、行の位置を変えずに編集後の内容にする
    FirehoseReceiver *recv = FirehoseReceiver::getInstance();
    recv->testResetCursorState();
    recv->testClearRetainedEvents();

    const QString post_did = "did:plc:73l5atmh7p3fn3xigbp6ao5x";
    const QString post_path = "app.bsky.feed.post/3kxfojryix22r";
    const QString post_uri = QString("at://%1/%2").arg(post_did, post_path);
    const QString other_cid = "bafyreigoon4vpg3axqlvrzyxcpmwh4ihra4hbqd5uh3e774bbjjnla5ajq";
    const QString old_cid = "bafyreiadfsi4feaygror6ekk5j7mlhquau7zbf3jlxasmjjcsdjs75zbjq";
    const QString new_cid = "bafyreieditedpost";
    const QDateTime now = QDateTime::currentDateTimeUtc();

    RealtimeFeedListModel model;
    const auto setResponse = [&](const QString &response) {
        model.setAccount(AccountManager::getInstance()->updateAccount(
                QString(), m_service + response, "id", "pass", "did:plc:mqxsuw5b5rhpwo4lw6iwlid5",
                "handle", "email", "accessJwt", "refreshJwt", true));
    };
    int get_posts_count = 0;
    QObject context;
    connect(&m_mockServer, &WebServer::receivedGet, &context,
            [&](const QHttpServerRequest &request) {
                if (request.url().path().endsWith("app.bsky.feed.getPosts"))
                    get_posts_count++;
            });
    const auto makeData = [](const QString &repo, const QString &action, const QString &path,
                             const QString &cid, const QDateTime &time, const QJsonObject &value) {
        QJsonObject op;
        op.insert("action", action);
        op.insert("path", path);
        op.insert("cid", cid.isEmpty() ? QJsonValue() : QJsonObject { { "$link", cid } });
        QJsonObject data;
        data.insert("repo", repo);
        data.insert("time", time.toString(Qt::ISODateWithMs));
        data.insert("ops", QJsonArray { op });
        if (!value.isEmpty()) {
            data.insert("blocks",
                        QJsonArray { QJsonObject { { "uri", QString("at://%1/%2").arg(repo, path) },
                                                   { "cid", cid },
                                                   { "value", value } } });
        }
        return data;
    };
    const auto receiveUpdate = [&](const QString &cid, const QDateTime &time) {
        // 実際の受信と同じく受信用のスレッドで判定させる
        recv->testJudgeReceivedData(
                makeData(post_did, "update", post_path, cid, time,
                         QJsonObject { { "$type", "app.bsky.feed.post" }, { "text", "edited" } }));
    };
    const auto receiveLike = [&](const QString &subject_cid, const QString &rkey) {
        const QJsonObject subject { { "uri", post_uri }, { "cid", subject_cid } };
        recv->testJudgeReceivedData(makeData(
                "did:plc:l4fsx4ujos7uw7n4ijq2ulgs", "create", "app.bsky.feed.like/" + rkey,
                "bafyreilike" + rkey, QDateTime::currentDateTimeUtc().addSecs(60),
                QJsonObject { { "$type", "app.bsky.feed.like" }, { "subject", subject } }));
    };
    const auto receiveRepost = [&](const QString &rkey) {
        recv->testReceived(makeRepostData("did:plc:l4fsx4ujos7uw7n4ijq2ulgs", rkey,
                                          "bafyreirepost" + rkey, post_uri, old_cid, now));
    };

    setResponse("/realtime/1");
    model.setSelectorJson("{\"or\": [{\"following\": {}},{\"followers\": {}}]}");
    {
        QSignalSpy spy(&model, SIGNAL(runningChanged()));
        model.getLatest();
        spy.wait(20 * 1000);
        QCOMPARE(spy.count(), 2);
    }

    // 編集されるポストの上に別のポストがある状態にする
    setResponse("/realtime/2");
    receiveRepost("3kxqbv4cbm32k");
    QTRY_COMPARE(model.rowCount(), 1);
    setResponse("/realtime/1");
    recv->testReceived(loadJson(":/data/realtimemodel/recv_data_1.json").object());
    QTRY_COMPARE(model.rowCount(), 2);
    QCOMPARE(model.item(0, TimelineListModel::CidRole).toString(), other_cid);
    QCOMPARE(model.item(1, TimelineListModel::CidRole).toString(), old_cid);
    const QDateTime indexed_at =
            QDateTime::fromString(loadJson(":/response/realtime/2/xrpc/app.bsky.feed.getPosts")
                                          .object()
                                          .value("posts")
                                          .toArray()
                                          .first()
                                          .toObject()
                                          .value("indexedAt")
                                          .toString(),
                                  Qt::ISODateWithMs);
    QVERIFY(indexed_at.isValid());

    // AppViewに反映されない編集では取得しない(期限切れ、同じ内容、一覧にないポスト)
    QTest::qWait(200);
    get_posts_count = 0;
    setResponse("/realtime/2");
    receiveUpdate(new_cid, indexed_at.addSecs(5 * 60 + 1));
    receiveUpdate(old_cid, indexed_at.addSecs(60));
    recv->testJudgeReceivedData(makeData(post_did, "update", "app.bsky.feed.post/unknown", new_cid,
                                         indexed_at.addSecs(60),
                                         QJsonObject { { "text", "edited" } }));
    QTest::qWait(500);
    QCOMPARE(get_posts_count, 0);
    QCOMPARE(model.rowCount(), 2);

    // 反映が遅れているときは取得し直す(行の位置とリポストの情報は変えない)
    receiveUpdate(new_cid, indexed_at.addSecs(60));
    QTRY_COMPARE(get_posts_count, 1);
    QTest::qWait(200);
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.item(1, TimelineListModel::CidRole).toString(), old_cid);
    setResponse("/realtime/6");
    QTRY_COMPARE(model.item(1, TimelineListModel::CidRole).toString(), new_cid);
    QCOMPARE(get_posts_count, 2);
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.item(0, TimelineListModel::CidRole).toString(), other_cid);
    QCOMPARE(model.item(1, TimelineListModel::RecordTextPlainRole).toString(), "edited text");
    QCOMPARE(model.item(1, TimelineListModel::IsRepostedByRole).toBool(), true);

    // 反映済みなら取得しない
    receiveUpdate(new_cid, indexed_at.addSecs(60));
    receiveUpdate("bafyreisecondedit", indexed_at.addSecs(90));
    QTest::qWait(1500);
    QCOMPARE(get_posts_count, 2);

    // 編集前と編集後のどちらのcidへのいいねもカウントする
    const int like_count = model.item(1, TimelineListModel::LikeCountRole).toInt();
    receiveLike(old_cid, "like1");
    QTRY_COMPARE(model.item(1, TimelineListModel::LikeCountRole).toInt(), like_count + 1);
    receiveLike(new_cid, "like2");
    QTRY_COMPARE(model.item(1, TimelineListModel::LikeCountRole).toInt(), like_count + 2);

    // 編集されたポストの削除
    recv->testJudgeReceivedData(
            makeData(post_did, "delete", post_path, QString(), now, QJsonObject()));
    QTRY_COMPARE(model.rowCount(), 1);
    QCOMPARE(model.item(0, TimelineListModel::CidRole).toString(), other_cid);
    recv->removeSelector(&model);

    // 表示する前に編集を受信していて、取得した内容が編集前だった
    RealtimeFeedListModel model2;
    const auto setResponse2 = [&](const QString &response) {
        model2.setAccount(AccountManager::getInstance()->updateAccount(
                QString(), m_service + response, "id", "pass", "did:plc:mqxsuw5b5rhpwo4lw6iwlid5",
                "handle", "email", "accessJwt", "refreshJwt", true));
    };
    setResponse2("/realtime/1");
    model2.setSelectorJson("{\"or\": [{\"following\": {}},{\"followers\": {}}]}");
    {
        QSignalSpy spy(&model2, SIGNAL(runningChanged()));
        model2.getLatest();
        spy.wait(20 * 1000);
        QCOMPARE(spy.count(), 2);
    }
    setResponse2("/realtime/2");
    receiveUpdate(new_cid, indexed_at.addSecs(60));
    QTest::qWait(200);
    receiveRepost("3kxqbv4cbm35k");
    QTRY_COMPARE(model2.rowCount(), 1);
    QCOMPARE(model2.item(0, TimelineListModel::CidRole).toString(), old_cid);
    setResponse2("/realtime/6");
    QTRY_COMPARE(model2.item(0, TimelineListModel::CidRole).toString(), new_cid);
    QCOMPARE(model2.rowCount(), 1);
    recv->removeSelector(&model2);
}

void realtime_test::test_EditSelectorListModel()
{
    EditSelectorListModel model;

    QCOMPARE(model.rowCount(), 0);
    QVERIFY(model.item(0, EditSelectorListModel::EditSelectorListModelRoles::TypeRole)
            == QVariant());
    QCOMPARE(model.valid(), false);

    //----
    model.setSelectorJson("{\"me\":{}}");
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.valid(), true);
    QCOMPARE(model.item(0, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "me");
    QVERIFY(model.item(1, EditSelectorListModel::EditSelectorListModelRoles::TypeRole)
            == QVariant());

    QCOMPARE(model.item(0, EditSelectorListModel::EditSelectorListModelRoles::IndentRole).toInt(),
             0);

    //----
    model.setSelectorJson("{\"not\":{\"me\":{}}}");
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.valid(), true);
    QCOMPARE(model.item(0, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "not");
    QCOMPARE(model.item(1, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "me");
    QCOMPARE(model.item(2, EditSelectorListModel::EditSelectorListModelRoles::TypeRole),
             QVariant());

    QCOMPARE(model.item(0, EditSelectorListModel::EditSelectorListModelRoles::IndentRole).toInt(),
             0);
    QCOMPARE(model.item(1, EditSelectorListModel::EditSelectorListModelRoles::IndentRole).toInt(),
             1);

    //----
    model.setSelectorJson("{\"or\": [{\"following\": {}},{\"followers\": {}}]}");
    QCOMPARE(model.rowCount(), 3);
    QCOMPARE(model.valid(), true);
    QCOMPARE(model.item(0, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "or");
    QCOMPARE(model.item(1, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "following");
    QCOMPARE(model.item(2, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "followers");
    QCOMPARE(model.item(3, EditSelectorListModel::EditSelectorListModelRoles::TypeRole),
             QVariant());

    QCOMPARE(model.item(0, EditSelectorListModel::EditSelectorListModelRoles::IndentRole).toInt(),
             0);
    QCOMPARE(model.item(1, EditSelectorListModel::EditSelectorListModelRoles::IndentRole).toInt(),
             1);
    QCOMPARE(model.item(2, EditSelectorListModel::EditSelectorListModelRoles::IndentRole).toInt(),
             1);

    //----
    model.setSelectorJson("{\"and\": [{\"followers\": {}},{\"following\": {}},{\"me\":{}}]}");
    QCOMPARE(model.rowCount(), 4);
    QCOMPARE(model.valid(), true);
    QCOMPARE(model.item(0, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "and");
    QCOMPARE(model.item(1, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "followers");
    QCOMPARE(model.item(2, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "following");
    QCOMPARE(model.item(3, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "me");
    QVERIFY(model.item(4, EditSelectorListModel::EditSelectorListModelRoles::TypeRole)
            == QVariant());

    QCOMPARE(model.item(0, EditSelectorListModel::EditSelectorListModelRoles::IndentRole).toInt(),
             0);
    QCOMPARE(model.item(1, EditSelectorListModel::EditSelectorListModelRoles::IndentRole).toInt(),
             1);
    QCOMPARE(model.item(2, EditSelectorListModel::EditSelectorListModelRoles::IndentRole).toInt(),
             1);
    QCOMPARE(model.item(3, EditSelectorListModel::EditSelectorListModelRoles::IndentRole).toInt(),
             1);

    //----
    model.setSelectorJson("{\"and\": [{\"not\": {\"following\": {}}},{\"xor\": [{\"following\": "
                          "{}},{\"not\": {\"followers\": {}}}]},{\"following\": {}}]}");
    QCOMPARE(model.rowCount(), 8);
    QCOMPARE(model.valid(), true);
    QCOMPARE(model.item(0, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "and");
    QCOMPARE(model.item(1, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "not");
    QCOMPARE(model.item(2, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "following");
    QCOMPARE(model.item(3, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "xor");
    QCOMPARE(model.item(4, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "following");
    QCOMPARE(model.item(5, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "not");
    QCOMPARE(model.item(6, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "followers");
    QCOMPARE(model.item(7, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "following");
    QVERIFY(model.item(8, EditSelectorListModel::EditSelectorListModelRoles::TypeRole)
            == QVariant());

    QCOMPARE(model.item(0, EditSelectorListModel::EditSelectorListModelRoles::IndentRole).toInt(),
             0);
    QCOMPARE(model.item(1, EditSelectorListModel::EditSelectorListModelRoles::IndentRole).toInt(),
             1);
    QCOMPARE(model.item(2, EditSelectorListModel::EditSelectorListModelRoles::IndentRole).toInt(),
             2);
    QCOMPARE(model.item(3, EditSelectorListModel::EditSelectorListModelRoles::IndentRole).toInt(),
             1);
    QCOMPARE(model.item(4, EditSelectorListModel::EditSelectorListModelRoles::IndentRole).toInt(),
             2);
    QCOMPARE(model.item(5, EditSelectorListModel::EditSelectorListModelRoles::IndentRole).toInt(),
             2);
    QCOMPARE(model.item(6, EditSelectorListModel::EditSelectorListModelRoles::IndentRole).toInt(),
             3);
    QCOMPARE(model.item(7, EditSelectorListModel::EditSelectorListModelRoles::IndentRole).toInt(),
             1);

    QCOMPARE(model.item(0, EditSelectorListModel::EditSelectorListModelRoles::DisplayTypeRole)
                     .toString(),
             "AND");
    QCOMPARE(model.item(6, EditSelectorListModel::EditSelectorListModelRoles::DisplayTypeRole)
                     .toString(),
             "Followers");

    QCOMPARE(model.item(0, EditSelectorListModel::EditSelectorListModelRoles::CanHaveRole).toBool(),
             true);
    QCOMPARE(model.item(6, EditSelectorListModel::EditSelectorListModelRoles::CanHaveRole).toBool(),
             false);
}

void realtime_test::test_EditSelectorListModel_append()
{
    EditSelectorListModel model;

    model.appendChild(-1, "me");
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.valid(), true);
    QCOMPARE(model.item(0, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "me");

    // don't append
    model.appendChild(0, "not");
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.valid(), true);

    model.clear();

    qDebug() << "----";

    model.appendChild(-1, "and");
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.valid(), false);
    QCOMPARE(model.item(0, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "and");

    model.appendChild(0, "following");
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.valid(), true);
    QCOMPARE(model.item(1, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "following");

    model.appendChild(0, "or");
    QCOMPARE(model.rowCount(), 3);
    QCOMPARE(model.valid(), false);
    QCOMPARE(model.item(2, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "or");

    model.appendChild(2, "followers");
    QCOMPARE(model.rowCount(), 4);
    QCOMPARE(model.valid(), true);
    QCOMPARE(model.item(3, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "followers");

    model.appendChild(0, "xor");
    QCOMPARE(model.rowCount(), 5);
    QCOMPARE(model.valid(), false);
    QCOMPARE(model.item(4, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "xor");

    model.appendChild(2, "following");
    QCOMPARE(model.rowCount(), 6);
    QCOMPARE(model.valid(), false);
    QCOMPARE(model.item(4, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "following");
    QCOMPARE(model.item(5, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "xor");

    model.remove(2);
    QCOMPARE(model.rowCount(), 3);
    QCOMPARE(model.valid(), false);

    model.appendChild(2, "following");
    QCOMPARE(model.rowCount(), 4);
    QCOMPARE(model.valid(), true);
    QCOMPARE(model.item(3, EditSelectorListModel::EditSelectorListModelRoles::TypeRole).toString(),
             "following");

    // qDebug().noquote() << model.toJson();

    model.remove(0);
    QCOMPARE(model.rowCount(), 0);
    QCOMPARE(model.valid(), false);
}

void realtime_test::test_EditSelectorListModel_save()
{

    EditSelectorListModel model;

    model.appendChild(-1, "me");
    QCOMPARE(model.count(), 1);
    model.update(0, EditSelectorListModel::HasImageRole, true);
    QCOMPARE(model.item(0, EditSelectorListModel::HasImageRole).toBool(), true);
    model.update(0, EditSelectorListModel::ImageCountRole, 3);
    QCOMPARE(model.item(0, EditSelectorListModel::ImageCountRole).toInt(), 3);
    QCOMPARE(model.toJson(), "{\"me\":{\"image\":{\"has\":true,\"count\":3}}}");
    model.update(0, EditSelectorListModel::HasImageRole, false);
    QCOMPARE(model.item(0, EditSelectorListModel::HasImageRole).toBool(), false);
    QCOMPARE(model.toJson(), "{\"me\":{}}");

    model.update(0, EditSelectorListModel::HasMovieRole, true);
    QCOMPARE(model.item(0, EditSelectorListModel::HasMovieRole).toBool(), true);
    QCOMPARE(model.toJson(), "{\"me\":{\"movie\":{\"has\":true,\"count\":0}}}");
    model.update(0, EditSelectorListModel::HasMovieRole, false);
    QCOMPARE(model.item(0, EditSelectorListModel::HasMovieRole).toBool(), false);
    QCOMPARE(model.toJson(), "{\"me\":{}}");

    qDebug().noquote() << model.toJson();

    model.update(0, EditSelectorListModel::HasQuoteRole, true);
    QCOMPARE(model.item(0, EditSelectorListModel::HasQuoteRole).toBool(), true);
    QCOMPARE(model.toJson(), "{\"me\":{\"quote\":{\"has\":true,\"condition\":0}}}");
    model.update(0, EditSelectorListModel::HasQuoteRole, false);
    QCOMPARE(model.item(0, EditSelectorListModel::HasQuoteRole).toBool(), false);

    model.update(0, EditSelectorListModel::HasImageRole, true);
    model.update(0, EditSelectorListModel::HasMovieRole, true);
    model.update(0, EditSelectorListModel::HasQuoteRole, true);
    model.update(0, EditSelectorListModel::IsRepostRole, true);
    QCOMPARE(model.item(0, EditSelectorListModel::HasImageRole).toBool(), true);
    QCOMPARE(model.item(0, EditSelectorListModel::HasMovieRole).toBool(), true);
    QCOMPARE(model.item(0, EditSelectorListModel::HasQuoteRole).toBool(), true);
    QCOMPARE(model.item(0, EditSelectorListModel::IsRepostRole).toBool(), true);
    QCOMPARE(model.toJson(),
             "{\"me\":{\"image\":{\"has\":true,\"count\":3},"
             "\"movie\":{\"has\":true,"
             "\"count\":0},\"quote\":{\"has\":true,\"condition\":0},"
             "\"repost\":{\"is\":true,\"condition\":0}}}");

    qDebug().noquote() << model.toJson();
    qDebug() << model.toJson();

    model.clear();
    model.appendChild(-1, "list");
    QCOMPARE(model.count(), 1);

    QString uri = "at://did:plc:ipj5qejfoqu6eukvt72uhyit/app.bsky.graph.list/3kgybwfpfag2i";
    QString name = "illust";
    model.update(0, EditSelectorListModel::ListUriRole, uri);
    model.update(0, EditSelectorListModel::ListNameRole, name);
    QCOMPARE(model.item(0, EditSelectorListModel::ListUriRole).toString(), uri);
    QCOMPARE(model.item(0, EditSelectorListModel::ListNameRole).toString(), name);
    QVERIFY(model.toJson()
            == QString("{\"list\":{\"uri\":\"%1\",\"name\":\"%2\"}}").arg(uri, name));

    QString json;

    json = "{\"or\":[{\"and\":[{\"following\":{\"image\":{\"has\":true,\"count\":4}}"
           "},{\"followers\":{\"movie\":{\"has\":true,\"count\":0}}}]},{\"me\":{}},{\"not\":{"
           "\"following\":{\"quote\":{\"has\":true,\"condition\":1},"
           "\"repost\":{\"is\":true,\"condition\":1}}}}]}";
    model.clear();
    model.setSelectorJson(json);
    QCOMPARE(model.toJson(), json);

    json = "{\"and\":[{\"following\":{}},"
           "{\"list\":{\"uri\":\"at://did:plc:mqxsuw5b5rhpwo4lw6iwlid5/app.bsky.graph.list/"
           "3kflf2r3lwg2x\",\"name\":\"ice\"}}]}";
    model.clear();
    model.setSelectorJson(json);
    QCOMPARE(model.toJson(), json);

    json = "{\"and\":[{\"list\":{\"uri\":\"at://did:plc:mqxsuw5b5rhpwo4lw6iwlid5/"
           "app.bsky.graph.list/3kflf2r3lwg2x\",\"name\":\"ice\"}},{\"list\":{\"uri\":\"at://"
           "did:plc:mqxsuw5b5rhpwo4lw6iwlid5/app.bsky.graph.list/"
           "3kflbnc4c4o2x\",\"name\":\"list\"}},{\"or\":[{\"list\":{\"uri\":\"at://"
           "did:plc:mqxsuw5b5rhpwo4lw6iwlid5/app.bsky.graph.list/"
           "3kflf2r3lwg2x\",\"name\":\"ice\"}}]}]}";

    QJsonObject json_obj = QJsonDocument::fromJson(json.toUtf8()).object();
    QCOMPARE(json_obj.isEmpty(), false);
    AbstractPostSelector *selector = AbstractPostSelector::create(json_obj, this);
    QCOMPARE_NE(selector, nullptr);
    QCOMPARE(selector->toString(), json);
    QVERIFY(selector->getListUris()
            == QStringList()
                    << "at://did:plc:mqxsuw5b5rhpwo4lw6iwlid5/app.bsky.graph.list/3kflf2r3lwg2x"
                    << "at://did:plc:mqxsuw5b5rhpwo4lw6iwlid5/app.bsky.graph.list/3kflbnc4c4o2x");
    selector->deleteLater();
}

QByteArray realtime_test::makeJetStreamMessage(const QString &did, const QString &collection,
                                               const QString &rkey, const QString &cid,
                                               const QJsonObject &record,
                                               const QDateTime &time) const
{
    QJsonObject payload;
    payload.insert("$type", "network.bsky.jetstream.subscribeEvents#commit");
    payload.insert("did", did);
    payload.insert("seq", 1);
    payload.insert("time", time.toString(Qt::ISODateWithMs));
    payload.insert("operation", "create");
    payload.insert("collection", collection);
    payload.insert("rkey", rkey);
    payload.insert("rev", "3msx2efqjtc27");
    payload.insert("cid", cid);
    payload.insert("record", record);
    QJsonObject json;
    json.insert("$type", "message");
    json.insert("payload", payload);
    return QJsonDocument(json).toJson(QJsonDocument::Compact);
}

QJsonObject realtime_test::makeLikeData(const QString &subject_uri, const QString &subject_cid,
                                        const QDateTime &time) const
{
    const QString repo = "did:plc:ipj5qejfoqu6eukvt72uhyit";
    const QString path = "app.bsky.feed.like/3kx6ffqxzkj3a";
    const QString cid = "bafyreihr2hrmavhzdpmnc65udreph5vfmd3xceqtw2jm3b4ffkagedoqzm";

    QJsonObject subject;
    subject.insert("uri", subject_uri);
    subject.insert("cid", subject_cid);
    QJsonObject value;
    value.insert("$type", "app.bsky.feed.like");
    value.insert("createdAt", time.toString(Qt::ISODateWithMs));
    value.insert("subject", subject);
    QJsonObject block;
    block.insert("cid", cid);
    block.insert("uri", QString("at://%1/%2").arg(repo, path));
    block.insert("value", value);
    QJsonArray blocks;
    blocks.append(block);

    QJsonObject op_cid;
    op_cid.insert("$link", cid);
    QJsonObject op;
    op.insert("action", "create");
    op.insert("cid", op_cid);
    op.insert("path", path);
    QJsonArray ops;
    ops.append(op);

    QJsonObject json;
    json.insert("repo", repo);
    json.insert("time", time.toString(Qt::ISODateWithMs));
    json.insert("blocks", blocks);
    json.insert("ops", ops);
    return json;
}

QJsonObject realtime_test::makeBackfillPostData(const QJsonObject &base, int index) const
{
    // recv_data_1.jsonを元にリプライではない別々のポストを作る
    const QString repo = base.value("repo").toString();
    const QString rkey = QString("3kxbackfill%1").arg(index, 3, 10, QChar('0'));
    const QString cid = QString("bafyreibackfill%1").arg(index, 3, 10, QChar('0'));
    const QString path = "app.bsky.feed.post/" + rkey;

    QJsonObject block = base.value("blocks").toArray().first().toObject();
    QJsonObject value = block.value("value").toObject();
    value.remove("reply");
    value.insert("text", QString("backfill %1").arg(index));
    block.insert("cid", cid);
    block.insert("uri", QString("at://%1/%2").arg(repo, path));
    block.insert("value", value);
    QJsonArray blocks;
    blocks.append(block);

    QJsonObject op = base.value("ops").toArray().first().toObject();
    QJsonObject op_cid;
    op_cid.insert("$link", cid);
    op.insert("cid", op_cid);
    op.insert("path", path);
    QJsonArray ops;
    ops.append(op);

    QJsonObject json = base;
    json.insert("blocks", blocks);
    json.insert("ops", ops);
    return json;
}

QJsonObject realtime_test::makeRepostData(const QString &repo, const QString &rkey,
                                          const QString &cid, const QString &subject_uri,
                                          const QString &subject_cid, const QDateTime &time) const
{
    const QString path = "app.bsky.feed.repost/" + rkey;

    QJsonObject subject;
    subject.insert("uri", subject_uri);
    subject.insert("cid", subject_cid);
    QJsonObject value;
    value.insert("$type", "app.bsky.feed.repost");
    value.insert("createdAt", time.toString(Qt::ISODateWithMs));
    value.insert("subject", subject);
    QJsonObject block;
    block.insert("cid", cid);
    block.insert("uri", QString("at://%1/%2").arg(repo, path));
    block.insert("value", value);
    QJsonArray blocks;
    blocks.append(block);

    QJsonObject op_cid;
    op_cid.insert("$link", cid);
    QJsonObject op;
    op.insert("action", "create");
    op.insert("cid", op_cid);
    op.insert("path", path);
    QJsonArray ops;
    ops.append(op);

    QJsonObject json;
    json.insert("repo", repo);
    json.insert("time", time.toString(Qt::ISODateWithMs));
    json.insert("blocks", blocks);
    json.insert("ops", ops);
    return json;
}

QList<UserInfo> realtime_test::extractFromArray(const QJsonArray &array) const
{
    QList<UserInfo> ret;
    for (const auto item : array) {
        UserInfo user;
        user.did = item.toObject().value("did").toString();
        user.rkey = item.toObject().value("rkey").toString();
        ret.append(user);
    }
    return ret;
}

QJsonDocument realtime_test::loadJson(const QString &path)
{
    QFile file(path);
    if (file.open(QFile::ReadOnly)) {
        return QJsonDocument::fromJson(file.readAll());
    } else {
        return QJsonDocument();
    }
}

void realtime_test::test_RealtimeFeedRule_id()
{
    AccountManager *manager = AccountManager::getInstance();
    const QString uuid = manager->updateAccount(QString(), m_service + "/realtime/1", "id", "pass",
                                                "did:plc:mqxsuw5b5rhpwo4lw6iwlid5", "handle",
                                                "email", "accessJwt", "refreshJwt", true);
    const QString cond_a = "{\"me\":{}}";
    const QString cond_b = "{\"following\":{}}";
    const QString cond_c = "{\"followers\":{}}";

    // 追加するとIDが付く
    const QString id_a = manager->updateRealtimeFeedRule(uuid, QString(), "rule A", cond_a);
    const QString id_b = manager->updateRealtimeFeedRule(uuid, QString(), "rule B", cond_b);
    QVERIFY(!id_a.isEmpty());
    QVERIFY(!id_b.isEmpty());
    QVERIFY(id_a != id_b);

    // 同じ名前のルールは追加も変更もできない
    QCOMPARE(manager->updateRealtimeFeedRule(uuid, QString(), "rule A", cond_c), QString());
    QCOMPARE(manager->updateRealtimeFeedRule(uuid, id_b, "rule A", cond_c), QString());
    // 存在しないIDは変更できない
    QCOMPARE(manager->updateRealtimeFeedRule(uuid, "unknown", "rule C", cond_c), QString());

    // 名前を変えても同じルールが変わる
    QCOMPARE(manager->updateRealtimeFeedRule(uuid, id_a, "rule A2", cond_c), id_a);
    QList<AtProtocolInterface::RealtimeFeedRule> rules = manager->getRealtimeFeedRules(uuid);
    QCOMPARE(rules.count(), 2);
    QCOMPARE(rules.at(0).id, id_a);
    QCOMPARE(rules.at(0).name, "rule A2");
    QCOMPARE(rules.at(0).condition, cond_c);
    QCOMPARE(rules.at(1).id, id_b);
    QCOMPARE(rules.at(1).name, "rule B");
    QCOMPARE(rules.at(1).condition, cond_b);

    // IDで削除する
    manager->removeRealtimeFeedRule(uuid, id_b);
    rules = manager->getRealtimeFeedRules(uuid);
    QCOMPARE(rules.count(), 1);
    QCOMPARE(rules.at(0).id, id_a);

    manager->removeAccount(uuid);
}

void realtime_test::test_RealtimeFeedRule_presetName()
{
    AccountManager *manager = AccountManager::getInstance();
    const QString uuid = manager->updateAccount(QString(), m_service + "/realtime/1", "id", "pass",
                                                "did:plc:mqxsuw5b5rhpwo4lw6iwlid5", "handle",
                                                "email", "accessJwt", "refreshJwt", true);

    QVERIFY(FeedTypeListModel::isPresetRealtimeFeedName("Following"));
    QVERIFY(FeedTypeListModel::isPresetRealtimeFeedName("Followers"));
    QVERIFY(FeedTypeListModel::isPresetRealtimeFeedName("Mutual following"));
    QVERIFY(FeedTypeListModel::isPresetRealtimeFeedName("Following and Followers"));
    QVERIFY(!FeedTypeListModel::isPresetRealtimeFeedName("following"));
    QVERIFY(!FeedTypeListModel::isPresetRealtimeFeedName("Notification"));

    EditSelectorListModel model;
    model.appendChild(-1, "me");

    // プリセットと同じ名前は追加できない
    model.setName("Followers");
    QCOMPARE(model.save(uuid), QString());
    QCOMPARE(model.ruleId(), QString());
    QCOMPARE(manager->getRealtimeFeedRules(uuid).count(), 0);

    // 違う名前なら追加できる
    model.setName("my rule");
    const QString id = model.save(uuid);
    QVERIFY(!id.isEmpty());
    QCOMPARE(model.ruleId(), id);

    // プリセットと同じ名前には変更できない
    model.setName("Following");
    QCOMPARE(model.save(uuid), QString());
    QCOMPARE(model.ruleId(), id);
    const QList<AtProtocolInterface::RealtimeFeedRule> rules = manager->getRealtimeFeedRules(uuid);
    QCOMPARE(rules.count(), 1);
    QCOMPARE(rules.at(0).name, "my rule");

    manager->removeAccount(uuid);
}

void realtime_test::test_RealtimeFeedRule_loadWithoutId()
{
    // 以前のバージョンで保存したIDのないルールを読み込むとIDが付き、保存し直される
    const QString uuid = "realtime-feed-rule-load-test";
    QJsonObject rule_1;
    rule_1.insert("name", "rule 1");
    rule_1.insert("condition", "{\"me\":{}}");
    QJsonObject rule_2;
    rule_2.insert("id", "saved-id");
    rule_2.insert("name", "rule 2");
    rule_2.insert("condition", "{\"following\":{}}");
    QJsonObject account;
    account.insert("uuid", uuid);
    account.insert("is_main", false);
    account.insert("service", m_service + "/realtime/1");
    account.insert("identifier", "id");
    account.insert("realtime_feed_rules", QJsonArray { rule_1, rule_2 });
    Common::saveJsonDocument(QJsonDocument(QJsonArray { account }), QStringLiteral("account.json"));

    AccountManager *manager = AccountManager::getInstance();
    manager->load();
    const QList<AtProtocolInterface::RealtimeFeedRule> rules = manager->getRealtimeFeedRules(uuid);
    QCOMPARE(rules.count(), 2);
    QVERIFY(!rules.at(0).id.isEmpty());
    QCOMPARE(rules.at(0).name, "rule 1");
    QCOMPARE(rules.at(1).id, "saved-id");

    const QJsonDocument doc = Common::loadJsonDocument(QStringLiteral("account.json"));
    QString saved_id;
    for (const auto &value : doc.array()) {
        if (value.toObject().value("uuid").toString() == uuid) {
            saved_id = value.toObject()
                               .value("realtime_feed_rules")
                               .toArray()
                               .at(0)
                               .toObject()
                               .value("id")
                               .toString();
        }
    }
    QCOMPARE(saved_id, rules.at(0).id);

    manager->removeAccount(uuid);
}

void realtime_test::test_ColumnListModel_realtimeFeedRule()
{
    AccountManager *manager = AccountManager::getInstance();
    const QString uuid = manager->updateAccount(QString(), m_service + "/realtime/1", "id", "pass",
                                                "did:plc:mqxsuw5b5rhpwo4lw6iwlid5", "handle",
                                                "email", "accessJwt", "refreshJwt", true);
    const QString cond_a = "{\"me\":{}}";
    const QString cond_b = "{\"following\":{}}";
    const QString cond_builtin = "{\"followers\": {}}";
    const QString id_a = manager->updateRealtimeFeedRule(uuid, QString(), "rule A", cond_a);
    const QString id_b = manager->updateRealtimeFeedRule(uuid, QString(), "rule B", cond_b);
    QVERIFY(!id_a.isEmpty());
    QVERIFY(!id_b.isEmpty());

    {
        ColumnListModel model;
        // 0: IDなし(以前のバージョン)。名前で紐づき、条件はルールに合わせる
        model.append(uuid, 9, false, 300000, 400, 1, "rule A", "{\"old\":{}}", QStringList());
        // 1: 一致するルールのないID(以前のバージョンでアカウントだけ保存し直された)
        model.append(uuid, 9, false, 300000, 400, 1, "rule B", cond_b, QStringList(), "missing-id");
        // 2: 用意されている条件
        model.append(uuid, 9, false, 300000, 400, 1, "Followers", cond_builtin, QStringList());
        // 3: IDが一致する。名前と条件はルールに合わせる
        model.append(uuid, 9, false, 300000, 400, 1, "old name", "{\"old\":{}}", QStringList(),
                     id_a);
        // 4: 削除されたルール
        model.append(uuid, 9, false, 300000, 400, 1, "deleted", cond_a, QStringList(),
                     "deleted-id");
        // 5: リアルタイムフィード以外は対象外
        model.append(uuid, 4, false, 300000, 400, 1, "rule A", "at://feed", QStringList());
    }

    ColumnListModel model;
    model.load();
    QCOMPARE(model.rowCount(), 6);
    QCOMPARE(model.item(0, ColumnListModel::RuleIdRole).toString(), id_a);
    QCOMPARE(model.item(0, ColumnListModel::NameRole).toString(), "rule A");
    QCOMPARE(model.item(0, ColumnListModel::ValueRole).toString(), cond_a);
    QCOMPARE(model.item(1, ColumnListModel::RuleIdRole).toString(), id_b);
    QCOMPARE(model.item(1, ColumnListModel::ValueRole).toString(), cond_b);
    QCOMPARE(model.item(2, ColumnListModel::RuleIdRole).toString(), QString());
    QCOMPARE(model.item(2, ColumnListModel::NameRole).toString(), "Followers");
    QCOMPARE(model.item(2, ColumnListModel::ValueRole).toString(), cond_builtin);
    QCOMPARE(model.item(3, ColumnListModel::RuleIdRole).toString(), id_a);
    QCOMPARE(model.item(3, ColumnListModel::NameRole).toString(), "rule A");
    QCOMPARE(model.item(3, ColumnListModel::ValueRole).toString(), cond_a);
    QCOMPARE(model.item(4, ColumnListModel::RuleIdRole).toString(), QString());
    QCOMPARE(model.item(4, ColumnListModel::NameRole).toString(), "deleted");
    QCOMPARE(model.item(5, ColumnListModel::RuleIdRole).toString(), QString());
    QCOMPARE(model.item(5, ColumnListModel::ValueRole).toString(), "at://feed");

    // 紐づけた結果は保存されている
    {
        ColumnListModel model2;
        model2.load();
        QCOMPARE(model2.item(1, ColumnListModel::RuleIdRole).toString(), id_b);
    }

    // ルールを使っているカラム
    const QStringList keys = model.keysOfRealtimeFeedRule(uuid, id_a);
    QCOMPARE(keys.count(), 2);
    QCOMPARE(keys.at(0), model.item(0, ColumnListModel::KeyRole).toString());
    QCOMPARE(keys.at(1), model.item(3, ColumnListModel::KeyRole).toString());
    QCOMPARE(model.keysOfRealtimeFeedRule(uuid, QString()).count(), 0);
    QCOMPARE(model.keysOfRealtimeFeedRule("other-uuid", id_a).count(), 0);

    // ルールの変更を反映する
    const QString cond_a2 = "{\"followers\":{}}";
    QCOMPARE(model.updateRealtimeFeedRule(uuid, id_a, "rule A2", cond_a2), 2);
    QCOMPARE(model.item(0, ColumnListModel::NameRole).toString(), "rule A2");
    QCOMPARE(model.item(0, ColumnListModel::ValueRole).toString(), cond_a2);
    QCOMPARE(model.item(3, ColumnListModel::NameRole).toString(), "rule A2");
    QCOMPARE(model.item(3, ColumnListModel::ValueRole).toString(), cond_a2);
    QCOMPARE(model.item(1, ColumnListModel::ValueRole).toString(), cond_b);
    QCOMPARE(model.item(5, ColumnListModel::NameRole).toString(), "rule A");
    // 変わっていなければ更新しない
    QCOMPARE(model.updateRealtimeFeedRule(uuid, id_a, "rule A2", cond_a2), 0);

    manager->removeAccount(uuid);
}

void realtime_test::test_RealtimeFeedListModel_changeSelector()
{
    FirehoseReceiver *recv = FirehoseReceiver::getInstance();
    recv->testResetCursorState();

    QString uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/realtime/1", "id", "pass", "did:plc:mqxsuw5b5rhpwo4lw6iwlid5",
            "handle", "email", "accessJwt", "refreshJwt", true);
    const QString cond_follows = "{\"or\": [{\"following\": {}},{\"followers\": {}}]}";
    const QString cond_me = "{\"me\":{}}";

    RealtimeFeedListModel model;
    model.setAccount(uuid);
    model.setSelectorJson(cond_follows);
    {
        QSignalSpy spy(&model, SIGNAL(runningChanged()));
        model.getLatest();
        spy.wait(20 * 1000);
        QCOMPARE(spy.count(), 2);
    }
    QCOMPARE(recv->selectorIsReady(&model), true);
    QCOMPARE(recv->getSelector(&model)->type(), "or");
    const int selector_count = recv->countSelector();

    const QJsonDocument json_doc = loadJson(":/data/realtimemodel/recv_data_1.json");
    QVERIFY(json_doc.isObject());
    recv->testReceived(json_doc.object());
    QTRY_COMPARE_WITH_TIMEOUT(model.rowCount(), 1, 10 * 1000);

    // 条件を変えると、一覧を空にしてセレクターを置き換える
    model.setSelectorJson(cond_me);
    QCOMPARE(model.rowCount(), 0);
    QCOMPARE(recv->countSelector(), selector_count);
    QCOMPARE(recv->selectorIsReady(&model), true);
    QCOMPARE(recv->getSelector(&model)->type(), "me");
    QCOMPARE(model.running(), false);
    // 新しい条件に合わないポストは表示しない
    recv->testReceived(json_doc.object());
    QTest::qWait(500);
    QCOMPARE(model.rowCount(), 0);

    // フォローなどの取得中に条件を変えると、古い取得結果は使わない
    model.setSelectorJson(cond_follows);
    QCOMPARE(model.running(), true);
    QCOMPARE(recv->selectorIsReady(&model), false);
    model.setSelectorJson(cond_me);
    QCOMPARE(recv->selectorIsReady(&model), true);
    QCOMPARE(model.running(), false);
    QTest::qWait(1000);
    QCOMPARE(recv->getSelector(&model)->type(), "me");
    QCOMPARE(recv->selectorIsReady(&model), true);
    QCOMPARE(model.running(), false);
    QCOMPARE(recv->countSelector(), selector_count);

    recv->testResetCursorState();
}

QTEST_MAIN(realtime_test)

#include "tst_realtime_test.moc"
