#include <QtTest>
#include <QCoreApplication>
#include <QImage>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTimeZone>

#include "webserver.h"
#include "unittest_common.h"
#include "atprotocol/app/chronosky/plan/appchronoskyplangetusage.h"
#include "atprotocol/app/chronosky/schedule/appchronoskyscheduledeletepost.h"
#include "atprotocol/app/chronosky/schedule/appchronoskyschedulegetpost.h"
#include "atprotocol/app/chronosky/schedule/appchronoskyschedulelistitems.h"
#include "extension/app/chronosky/appchronoskymediauploadblob.h"
#include "extension/app/chronosky/appchronoskyschedulecreatepost.h"
#include "extension/app/chronosky/appchronoskyscheduleupdatepost.h"

#define CHRONOSKY_PROXY QStringLiteral("did:web:api.chronosky.app#scheduler_api")
#define QUOTE_URI QStringLiteral("at://did:plc:quoted/app.bsky.feed.post/3quote")

Q_DECLARE_METATYPE(AtProtocolInterface::ChronoskyThreadPostData)
Q_DECLARE_METATYPE(AtProtocolType::ComAtprotoRepoStrongRef::Main)
Q_DECLARE_METATYPE(AtProtocolType::ThreadGateAllow)

using AtProtocolInterface::AccountData;
using AtProtocolInterface::ChronoskyThreadPostData;
using namespace AtProtocolType;

class chronosky_test : public QObject
{
    Q_OBJECT

public:
    chronosky_test();
    ~chronosky_test();

private slots:
    void initTestCase();
    void cleanupTestCase();
    void init();

    void test_AppChronoskyPlanGetUsage();
    void test_AppChronoskyPlanGetUsage_userNotRegistered();
    void test_AppChronoskyScheduleListItems();
    void test_AppChronoskyScheduleListItems_limitExceeded();
    void test_AppChronoskyScheduleGetPost();
    void test_AppChronoskyScheduleCreatePost_data();
    void test_AppChronoskyScheduleCreatePost();
    void test_AppChronoskyScheduleUpdatePost();
    void test_AppChronoskyScheduleDeletePost();
    void test_AppChronoskyMediaUploadBlob();

private:
    WebServer m_mockServer;
    quint16 m_listenPort;
    QString m_service;
    AccountData m_account;

    // 受けたリクエスト(キーはパス)
    QHash<QString, QByteArray> m_postBodies;
    QHash<QString, QString> m_contentTypes;
    QHash<QString, QString> m_proxyHeaders;
    QHash<QString, QString> m_queries;

    void recordHeaders(const QHttpServerRequest &request);
    static QDateTime scheduledAt();
    static QList<Blob> makeBlobs(int count);
    static ComAtprotoRepoStrongRef::Main makeRef(const QString &uri, const QString &cid);
};

chronosky_test::chronosky_test() : m_listenPort(0)
{
    QCoreApplication::setOrganizationName(QStringLiteral("relog"));
    QCoreApplication::setApplicationName(QStringLiteral("Hagoromo_unittest"));

    m_listenPort = m_mockServer.listen(QHostAddress::LocalHost, 0);
    m_service = QString("http://127.0.0.1:%1/response").arg(m_listenPort);

    connect(&m_mockServer, &WebServer::receivedGet, this, [=](const QHttpServerRequest &request) {
        recordHeaders(request);
        m_queries[request.url().path()] = request.url().query();
    });
    connect(&m_mockServer, &WebServer::receivedPost, this,
            [=](const QHttpServerRequest &request, bool &result, QString &json) {
                recordHeaders(request);
                m_postBodies[request.url().path()] = request.body();
                QByteArray data;
                result = WebServer::readFile(":" + request.url().path(), data);
                json = QString::fromUtf8(data);
            });
}

chronosky_test::~chronosky_test() { }

void chronosky_test::initTestCase()
{
    QCOMPARE_NE(m_listenPort, 0);
    m_account.did = "did:plc:chronosky_test";
    m_account.handle = "chronosky.test";
    m_account.accessJwt = "hoge hoge accessJwt";
    m_account.refreshJwt = "hoge hoge refreshJwt";
    m_account.service = m_service;
}

void chronosky_test::cleanupTestCase() { }

void chronosky_test::init()
{
    m_postBodies.clear();
    m_contentTypes.clear();
    m_proxyHeaders.clear();
    m_queries.clear();
}

void chronosky_test::test_AppChronoskyPlanGetUsage()
{
    AtProtocolInterface::AppChronoskyPlanGetUsage api;
    api.setAccount(m_account);
    QSignalSpy spy(&api, SIGNAL(finished(bool)));
    api.getUsage();
    spy.wait();
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.takeFirst().at(0).toBool(), true);

    QCOMPARE(m_proxyHeaders.value("/response/xrpc/app.chronosky.plan.getUsage"), CHRONOSKY_PROXY);

    QCOMPARE(api.currentPlan().tier, QStringLiteral("FREE"));
    QCOMPARE(api.currentPlan().isActive, true);
    QCOMPARE(api.limits().monthlyPostsLimit, 75);
    QCOMPARE(api.limits().pendingPostsLimit, 15);
    QCOMPARE(api.limits().maxScheduleDays, 30);
    QCOMPARE(api.limits().scheduleIntervalMinutes, 5);
    QCOMPARE(api.limits().maxImagesPerPost, 10);
    QCOMPARE(api.limits().threadPosts, true);
    QCOMPARE(api.limits().threadPostsLimit, 5);
    QCOMPARE(api.limits().videoUpload, false);
    // 応答にない項目は初期値のまま
    QCOMPARE(api.limits().maxVideoSizeMb, 0);
    QCOMPARE(api.usage().pendingPostsCount, 3);
    QCOMPARE(api.usage().monthlyPostsCount, 12);
    QCOMPARE(api.usage().pendingRepostsCount, 1);
    QCOMPARE(api.usage().monthlyPeriodEnd, QStringLiteral("2027-01-09T00:00:00.000Z"));
}

void chronosky_test::test_AppChronoskyPlanGetUsage_userNotRegistered()
{
    AccountData account = m_account;
    account.service = m_service + "/unregistered";

    AtProtocolInterface::AppChronoskyPlanGetUsage api;
    api.setAccount(account);
    QSignalSpy spy(&api, SIGNAL(finished(bool)));
    api.getUsage();
    spy.wait();
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.takeFirst().at(0).toBool(), false);
    QCOMPARE(api.errorCode(), QStringLiteral("USER_NOT_REGISTERED"));
}

void chronosky_test::test_AppChronoskyScheduleListItems()
{
    AtProtocolInterface::AppChronoskyScheduleListItems api;
    api.setAccount(m_account);
    QSignalSpy spy(&api, SIGNAL(finished(bool)));
    api.listItems(QStringLiteral("PENDING"), QStringLiteral("POST"), 2, 20, QString());
    spy.wait();
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.takeFirst().at(0).toBool(), true);

    const QString path = "/response/xrpc/app.chronosky.schedule.listItems";
    QCOMPARE(m_proxyHeaders.value(path), CHRONOSKY_PROXY);
    const QUrlQuery query(m_queries.value(path));
    QCOMPARE(query.queryItemValue("status"), QStringLiteral("PENDING"));
    QCOMPARE(query.queryItemValue("kind"), QStringLiteral("POST"));
    QCOMPARE(query.queryItemValue("page"), QStringLiteral("2"));
    QCOMPARE(query.queryItemValue("limit"), QStringLiteral("20"));
    QCOMPARE(query.hasQueryItem("month"), false);

    QCOMPARE(api.itemsList().count(), 2);
    const auto &item0 = api.itemsList().at(0);
    QCOMPARE(item0.id, QStringLiteral("sp-0001"));
    QCOMPARE(item0.kind, QStringLiteral("POST"));
    QCOMPARE(item0.status, QStringLiteral("PENDING"));
    QCOMPARE(item0.scheduledAt, QStringLiteral("2027-01-10T12:00:00.000Z"));
    QCOMPARE(item0.text, QStringLiteral("thread head"));
    QCOMPARE(item0.langs, QStringList() << "ja");
    QCOMPARE(item0.embed_type,
             AppChronoskyScheduleListItems::ScheduleItemEmbedType::
                     embed_AppChronoskyScheduleListPosts_ImageView);
    QCOMPARE(item0.embed_AppChronoskyScheduleListPosts_ImageView.images.count(), 1);
    QCOMPARE(item0.embed_AppChronoskyScheduleListPosts_ImageView.images.at(0).thumb,
             QStringLiteral("https://example.com/thumb1.jpg"));
    QCOMPARE(item0.embed_AppChronoskyScheduleListPosts_ImageView.images.at(0).cid,
             QStringLiteral("bafkreiaaaa"));
    QCOMPARE(item0.children.count(), 1);
    QCOMPARE(item0.children.at(0)->id, QStringLiteral("sp-0002"));
    QCOMPARE(item0.children.at(0)->text, QStringLiteral("thread child"));

    const auto &item1 = api.itemsList().at(1);
    QCOMPARE(item1.id, QStringLiteral("sp-0003"));
    QCOMPARE(item1.status, QStringLiteral("FAILED"));
    QCOMPARE(item1.errorMsg, QStringLiteral("Session expired"));
    QCOMPARE(item1.retryCount, 3);
    QCOMPARE(item1.children.count(), 0);

    QCOMPARE(api.pagination().page, 1);
    QCOMPARE(api.pagination().total, 2);
    QCOMPARE(api.pagination().totalPages, 1);
}

void chronosky_test::test_AppChronoskyScheduleListItems_limitExceeded()
{
    AccountData account = m_account;
    account.service = m_service + "/limit";

    AtProtocolInterface::AppChronoskyScheduleListItems api;
    api.setAccount(account);
    QSignalSpy spy(&api, SIGNAL(finished(bool)));
    api.listItems(QString(), QString(), 0, 0, QString());
    spy.wait();
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.takeFirst().at(0).toBool(), false);
    QCOMPARE(api.errorCode(), QStringLiteral("PENDING_POSTS_LIMIT_EXCEEDED"));
    // 上限の値は応答のJSONから取り出せる
    const QJsonObject json = QJsonDocument::fromJson(api.replyJson().toUtf8()).object();
    QCOMPARE(json.value("limit").toInt(), 10);
    QCOMPARE(json.value("current").toInt(), 10);
}

void chronosky_test::test_AppChronoskyScheduleGetPost()
{
    AtProtocolInterface::AppChronoskyScheduleGetPost api;
    api.setAccount(m_account);
    QSignalSpy spy(&api, SIGNAL(finished(bool)));
    api.getPost(QStringLiteral("sp-0001"));
    spy.wait();
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.takeFirst().at(0).toBool(), true);

    const QString path = "/response/xrpc/app.chronosky.schedule.getPost";
    QCOMPARE(m_proxyHeaders.value(path), CHRONOSKY_PROXY);
    QCOMPARE(QUrlQuery(m_queries.value(path)).queryItemValue("id"), QStringLiteral("sp-0001"));

    QCOMPARE(api.post().id, QStringLiteral("sp-0001"));
    QCOMPARE(api.post().status, QStringLiteral("PENDING"));
    QCOMPARE(api.post().children.count(), 1);
    QCOMPARE(api.post().children.at(0)->parentPostId, QStringLiteral("sp-0001"));
    QCOMPARE(api.post().children.at(0)->threadPosition, 1);
}

void chronosky_test::test_AppChronoskyScheduleCreatePost_data()
{
    QTest::addColumn<QList<ChronoskyThreadPostData>>("posts");
    QTest::addColumn<ComAtprotoRepoStrongRef::Main>("reply_parent");
    QTest::addColumn<ComAtprotoRepoStrongRef::Main>("reply_root");
    QTest::addColumn<int>("thread_gate_type");
    QTest::addColumn<QList<ThreadGateAllow>>("thread_gate_rules");
    QTest::addColumn<bool>("disable_quote_posts");
    QTest::addColumn<QString>("expect_path");

    const ComAtprotoRepoStrongRef::Main empty_ref;
    const QList<ThreadGateAllow> no_rules;
    ChronoskyThreadPostData post;

    post = ChronoskyThreadPostData();
    post.text = "hello";
    post.langs << "ja"
               << "en";
    post.self_labels << "nudity";
    QTest::newRow("text") << (QList<ChronoskyThreadPostData>() << post) << empty_ref << empty_ref
                          << static_cast<int>(ThreadGateType::Everybody) << no_rules << false
                          << ":/data/createPost_text.json";

    post = ChronoskyThreadPostData();
    post.text = "images";
    post.images = makeBlobs(4);
    QTest::newRow("images4") << (QList<ChronoskyThreadPostData>() << post) << empty_ref << empty_ref
                             << static_cast<int>(ThreadGateType::Everybody) << no_rules << false
                             << ":/data/createPost_images4.json";

    post = ChronoskyThreadPostData();
    post.text = "gallery";
    post.images = makeBlobs(5);
    QTest::newRow("images5") << (QList<ChronoskyThreadPostData>() << post) << empty_ref << empty_ref
                             << static_cast<int>(ThreadGateType::Everybody) << no_rules << false
                             << ":/data/createPost_images5.json";

    post = ChronoskyThreadPostData();
    post.text = "link";
    post.external_uri = "https://example.com/article";
    post.external_title = "Example title";
    post.external_description = "Example description";
    post.external_thumb_url = "https://example.com/ogp.jpg";
    // リンクカードがあるときは画像を添付しない
    post.images = makeBlobs(1);
    QTest::newRow("external") << (QList<ChronoskyThreadPostData>() << post) << empty_ref
                              << empty_ref << static_cast<int>(ThreadGateType::Everybody)
                              << no_rules << false << ":/data/createPost_external.json";

    post = ChronoskyThreadPostData();
    post.text = "quote";
    post.quote = makeRef(QUOTE_URI, "quote-cid");
    QTest::newRow("quote") << (QList<ChronoskyThreadPostData>() << post) << empty_ref << empty_ref
                           << static_cast<int>(ThreadGateType::Everybody) << no_rules << false
                           << ":/data/createPost_quote.json";

    post = ChronoskyThreadPostData();
    post.text = "quote with images";
    post.quote = makeRef(QUOTE_URI, "quote-cid");
    post.images = makeBlobs(2);
    QTest::newRow("quote_images") << (QList<ChronoskyThreadPostData>() << post) << empty_ref
                                  << empty_ref << static_cast<int>(ThreadGateType::Everybody)
                                  << no_rules << false << ":/data/createPost_quote_images.json";

    post = ChronoskyThreadPostData();
    post.text = "quote with link";
    post.quote = makeRef(QUOTE_URI, "quote-cid");
    post.external_uri = "https://example.com/article";
    post.external_title = "Example title";
    post.external_description = "Example description";
    QTest::newRow("quote_external") << (QList<ChronoskyThreadPostData>() << post) << empty_ref
                                    << empty_ref << static_cast<int>(ThreadGateType::Everybody)
                                    << no_rules << false << ":/data/createPost_quote_external.json";

    post = ChronoskyThreadPostData();
    post.text = "reply";
    QList<ThreadGateAllow> rules;
    ThreadGateAllow rule;
    rule.type = ThreadGateAllowType::Mentioned;
    rules.append(rule);
    rule.type = ThreadGateAllowType::Follower;
    rules.append(rule);
    rule.type = ThreadGateAllowType::List;
    rule.uri = "at://did:plc:owner/app.bsky.graph.list/3list";
    rules.append(rule);
    QTest::newRow("reply_threadgate")
            << (QList<ChronoskyThreadPostData>() << post)
            << makeRef("at://did:plc:parent/app.bsky.feed.post/3parent", "parent-cid")
            << makeRef("at://did:plc:root/app.bsky.feed.post/3root", "root-cid")
            << static_cast<int>(ThreadGateType::Choice) << rules << true
            << ":/data/createPost_reply_threadgate.json";

    ChronoskyThreadPostData post2;
    post = ChronoskyThreadPostData();
    post.text = "thread 1/2";
    post.langs << "ja";
    post2.text = "(2/2)";
    post2.langs << "ja";
    QTest::newRow("thread_nobody")
            << (QList<ChronoskyThreadPostData>() << post << post2) << empty_ref << empty_ref
            << static_cast<int>(ThreadGateType::Nobody) << no_rules << false
            << ":/data/createPost_thread_nobody.json";
}

void chronosky_test::test_AppChronoskyScheduleCreatePost()
{
    QFETCH(QList<ChronoskyThreadPostData>, posts);
    QFETCH(ComAtprotoRepoStrongRef::Main, reply_parent);
    QFETCH(ComAtprotoRepoStrongRef::Main, reply_root);
    QFETCH(int, thread_gate_type);
    QFETCH(QList<ThreadGateAllow>, thread_gate_rules);
    QFETCH(bool, disable_quote_posts);
    QFETCH(QString, expect_path);

    AtProtocolInterface::AppChronoskyScheduleCreatePost api;
    api.setAccount(m_account);
    QSignalSpy spy(&api, SIGNAL(finished(bool)));
    api.createPost(posts, scheduledAt(), reply_parent, reply_root,
                   static_cast<ThreadGateType>(thread_gate_type), thread_gate_rules,
                   disable_quote_posts);
    spy.wait();
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.takeFirst().at(0).toBool(), true);

    const QString path = "/response/xrpc/app.chronosky.schedule.createPost";
    QCOMPARE(m_proxyHeaders.value(path), CHRONOSKY_PROXY);
    const QJsonObject actual = QJsonDocument::fromJson(m_postBodies.value(path)).object();
    const QJsonObject expect = UnitTestCommon::loadJson(expect_path).object();
    if (actual != expect) {
        qDebug().noquote() << "actual:" << QJsonDocument(actual).toJson();
        qDebug().noquote() << "expect:" << QJsonDocument(expect).toJson();
    }
    QVERIFY(actual == expect);

    QCOMPARE(api.id(), QStringLiteral("sp-0100"));
    QCOMPARE(api.scheduledAt(), QStringLiteral("2027-01-10T12:00:00.000Z"));
    QCOMPARE(api.postCount(), 2);
}

void chronosky_test::test_AppChronoskyScheduleUpdatePost()
{
    const QString path = "/response/xrpc/app.chronosky.schedule.updatePost";
    {
        AtProtocolInterface::AppChronoskyScheduleUpdatePost api;
        api.setAccount(m_account);
        QSignalSpy spy(&api, SIGNAL(finished(bool)));
        api.updatePost(QStringLiteral("sp-0001"), QStringLiteral("updated text"),
                       QDateTime(QDate(2027, 1, 11), QTime(12, 30, 0),
                                 QTimeZone::fromSecondsAheadOfUtc(9 * 3600)));
        spy.wait();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.takeFirst().at(0).toBool(), true);

        QCOMPARE(m_proxyHeaders.value(path), CHRONOSKY_PROXY);
        QJsonObject expect;
        expect.insert("id", "sp-0001");
        expect.insert("text", "updated text");
        expect.insert("scheduledAt", "2027-01-11T03:30:00.000Z");
        QCOMPARE(QJsonDocument::fromJson(m_postBodies.value(path)).object(), expect);

        QCOMPARE(api.scheduledPost().id, QStringLiteral("sp-0001"));
        QCOMPARE(api.scheduledPost().text, QStringLiteral("updated text"));
        QCOMPARE(api.scheduledPost().scheduledAt, QStringLiteral("2027-01-11T03:30:00.000Z"));
    }
    {
        // 指定しない項目は送らない
        AtProtocolInterface::AppChronoskyScheduleUpdatePost api;
        api.setAccount(m_account);
        QSignalSpy spy(&api, SIGNAL(finished(bool)));
        api.updatePost(QStringLiteral("sp-0001"), QString(), QDateTime());
        spy.wait();
        QCOMPARE(spy.count(), 1);
        QJsonObject expect;
        expect.insert("id", "sp-0001");
        QCOMPARE(QJsonDocument::fromJson(m_postBodies.value(path)).object(), expect);
    }
}

void chronosky_test::test_AppChronoskyScheduleDeletePost()
{
    AtProtocolInterface::AppChronoskyScheduleDeletePost api;
    api.setAccount(m_account);
    QSignalSpy spy(&api, SIGNAL(finished(bool)));
    api.deletePost(QStringLiteral("sp-0001"));
    spy.wait();
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.takeFirst().at(0).toBool(), true);

    const QString path = "/response/xrpc/app.chronosky.schedule.deletePost";
    QCOMPARE(m_proxyHeaders.value(path), CHRONOSKY_PROXY);
    QJsonObject expect;
    expect.insert("id", "sp-0001");
    QCOMPARE(QJsonDocument::fromJson(m_postBodies.value(path)).object(), expect);
    QCOMPARE(api.success(), true);
}

void chronosky_test::test_AppChronoskyMediaUploadBlob()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString image_path = dir.filePath("image.png");
    QImage image(40, 30, QImage::Format_RGB32);
    image.fill(Qt::white);
    QVERIFY(image.save(image_path));

    AtProtocolInterface::AppChronoskyMediaUploadBlob api;
    api.setAccount(m_account);
    QSignalSpy spy(&api, SIGNAL(finished(bool)));
    api.uploadBlob(image_path, 0);
    spy.wait();
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.takeFirst().at(0).toBool(), true);

    const QString path = "/response/xrpc/app.chronosky.media.uploadBlob";
    QCOMPARE(m_proxyHeaders.value(path), CHRONOSKY_PROXY);
    QVERIFY(m_contentTypes.value(path).startsWith("image/"));
    QVERIFY(!m_postBodies.value(path).isEmpty());

    QCOMPARE(api.cid(), QStringLiteral("bafkreichronoskyblob"));
    QCOMPARE(api.mimeType(), QStringLiteral("image/jpeg"));
    QCOMPARE(api.size(), 12345);
    QCOMPARE(api.aspectRatio(), QSize(40, 30));
}

void chronosky_test::recordHeaders(const QHttpServerRequest &request)
{
    for (const auto &header : request.headers().toListOfPairs()) {
        const QByteArray name = header.first.toLower();
        if (name == "atproto-proxy") {
            m_proxyHeaders[request.url().path()] = QString::fromUtf8(header.second);
        } else if (name == "content-type") {
            m_contentTypes[request.url().path()] = QString::fromUtf8(header.second);
        }
    }
}

QDateTime chronosky_test::scheduledAt()
{
    // UTCでは2027-01-10T12:00:00.000Z
    return QDateTime(QDate(2027, 1, 10), QTime(21, 0, 0),
                     QTimeZone::fromSecondsAheadOfUtc(9 * 3600));
}

QList<Blob> chronosky_test::makeBlobs(int count)
{
    QList<Blob> blobs;
    for (int i = 1; i <= count; i++) {
        Blob blob;
        blob.cid = QString("cid%1").arg(i);
        blob.mimeType = "image/jpeg";
        blob.size = 100 + i;
        blob.alt = QString("alt%1").arg(i);
        if (i == 1) {
            blob.aspect_ratio = QSize(640, 480);
        }
        blobs.append(blob);
    }
    return blobs;
}

ComAtprotoRepoStrongRef::Main chronosky_test::makeRef(const QString &uri, const QString &cid)
{
    ComAtprotoRepoStrongRef::Main ref;
    ref.uri = uri;
    ref.cid = cid;
    return ref;
}

QTEST_MAIN(chronosky_test)

#include "tst_chronosky_test.moc"
