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
#include "account/accountmanager.h"
#include "operation/scheduledpostoperator.h"
#include "chronosky/scheduledpostlistmodel.h"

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
    void test_ScheduledPostOperator_checkSchedule_data();
    void test_ScheduledPostOperator_checkSchedule();
    void test_ScheduledPostOperator_makeThreadPosts();
    void test_ScheduledPostOperator_makeErrorMessage();
    void test_ScheduledPostOperator_loadUsage();
    void test_ScheduledPostOperator_schedule();
    void test_ScheduledPostOperator_checkScheduledTime();
    void test_ScheduledPostOperator_schedulerAuthorization();
    void test_ScheduledPostOperator_schedulerAuthorization_schedule();
    void test_ScheduledPostOperator_schedulerAuthorizationUrl_data();
    void test_ScheduledPostOperator_schedulerAuthorizationUrl();
    void test_ScheduledPostListModel();
    void test_ScheduledPostListModel_isEditable();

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
    static void setFreeUsage(ScheduledPostOperator &ope);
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
    // schedulerAuthorizationがない応答では初期値のまま
    QCOMPARE(api.schedulerAuthorization().isAuthorized, false);
    QCOMPARE(api.schedulerAuthorization().expiresAt, QString());
    QCOMPARE(api.schedulerAuthorization().authorizationUrl, QString());

    {
        AccountData account = m_account;
        account.service = m_service + "/authorized";
        AtProtocolInterface::AppChronoskyPlanGetUsage api;
        api.setAccount(account);
        QSignalSpy spy(&api, SIGNAL(finished(bool)));
        api.getUsage();
        spy.wait();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.takeFirst().at(0).toBool(), true);
        QCOMPARE(api.schedulerAuthorization().isAuthorized, true);
        QCOMPARE(api.schedulerAuthorization().expiresAt,
                 QStringLiteral("2027-01-20T03:00:00.000Z"));
        QCOMPARE(api.schedulerAuthorization().scopeUpdateRequired, true);
        QCOMPARE(api.schedulerAuthorization().authorizationUrl, QString());
    }
    {
        AccountData account = m_account;
        account.service = m_service + "/unauthorized";
        AtProtocolInterface::AppChronoskyPlanGetUsage api;
        api.setAccount(account);
        QSignalSpy spy(&api, SIGNAL(finished(bool)));
        api.getUsage();
        spy.wait();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.takeFirst().at(0).toBool(), true);
        QCOMPARE(api.schedulerAuthorization().isAuthorized, false);
        QCOMPARE(api.schedulerAuthorization().expiresAt, QString());
        QCOMPARE(api.schedulerAuthorization().authorizationUrl,
                 QStringLiteral("https://chronosky.app/settings/authorization"));
    }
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

void chronosky_test::test_ScheduledPostOperator_checkSchedule_data()
{
    QTest::addColumn<bool>("usage_loaded");
    QTest::addColumn<int>("pending_posts_count");
    QTest::addColumn<int>("monthly_posts_count");
    QTest::addColumn<bool>("thread_posts");
    QTest::addColumn<int>("after_secs");
    QTest::addColumn<int>("image_count");
    QTest::addColumn<QString>("expect");

    // 無料プラン相当: 予約15件、月75件、30日先まで、スレッド5件まで、画像10枚
    QTest::newRow("ok") << true << 3 << 12 << true << 3600 << 0 << QString();
    QTest::newRow("just 5 minutes") << true << 3 << 12 << true << 300 << 0 << QString();
    QTest::newRow("too soon") << true << 3 << 12 << true << 299 << 0 << "ScheduleTooSoon";
    QTest::newRow("too soon without usage")
            << false << 0 << 0 << true << 60 << 0 << "ScheduleTooSoon";
    QTest::newRow("30 days") << true << 3 << 12 << true << 30 * 86400 << 0 << QString();
    QTest::newRow("over 30 days") << true << 3 << 12 << true << 30 * 86400 + 60 << 0
                                  << "ScheduleDaysExceeded";
    QTest::newRow("over 30 days without usage")
            << false << 0 << 0 << true << 30 * 86400 + 60 << 0 << QString();
    // 予約中のリポストも同じ上限に数える(3+1 / 15)
    QTest::newRow("pending limit")
            << true << 14 << 12 << true << 3600 << 0 << "PendingPostsLimitExceeded";
    QTest::newRow("pending under limit") << true << 13 << 12 << true << 3600 << 0 << QString();
    QTest::newRow("monthly limit")
            << true << 3 << 75 << true << 3600 << 0 << "MonthlyPostsLimitExceeded";
    QTest::newRow("10 images") << true << 3 << 12 << true << 3600 << 10 << QString();
    QTest::newRow("11 images thread") << true << 3 << 12 << true << 3600 << 11 << QString();
    QTest::newRow("thread not supported")
            << true << 3 << 12 << false << 3600 << 11 << "ThreadNotSupported";
    QTest::newRow("50 images") << true << 3 << 12 << true << 3600 << 50 << QString();
    QTest::newRow("51 images") << true << 3 << 12 << true << 3600 << 51 << "ThreadLimitExceeded";
    QTest::newRow("250 images without usage")
            << false << 0 << 0 << true << 3600 << 250 << QString();
    QTest::newRow("251 images without usage")
            << false << 0 << 0 << true << 3600 << 251 << "ThreadLimitExceeded";
}

void chronosky_test::test_ScheduledPostOperator_checkSchedule()
{
    QFETCH(bool, usage_loaded);
    QFETCH(int, pending_posts_count);
    QFETCH(int, monthly_posts_count);
    QFETCH(bool, thread_posts);
    QFETCH(int, after_secs);
    QFETCH(int, image_count);
    QFETCH(QString, expect);

    ScheduledPostOperator ope;
    if (usage_loaded) {
        AppChronoskyPlanGetUsage::CurrentPlan plan;
        AppChronoskyPlanGetUsage::PlanLimits limits;
        AppChronoskyPlanGetUsage::UsageStats usage;
        limits.monthlyPostsLimit = 75;
        limits.pendingPostsLimit = 15;
        limits.maxScheduleDays = 30;
        limits.maxImagesPerPost = 10;
        limits.threadPosts = thread_posts;
        limits.threadPostsLimit = 5;
        usage.pendingPostsCount = pending_posts_count;
        usage.pendingRepostsCount = 1;
        usage.monthlyPostsCount = monthly_posts_count;
        ope.setUsage(plan, limits, usage);
    }

    const QDateTime now(QDate(2027, 1, 10), QTime(12, 0, 0), QTimeZone::UTC);
    const QString actual = ope.checkScheduleAt(now.addSecs(after_secs), image_count, now);
    QCOMPARE(actual, expect);
    QCOMPARE(ope.checkMessage(actual).isEmpty(), expect.isEmpty());

    QCOMPARE(ope.checkScheduleAt(QDateTime(), 0, now), QStringLiteral("ScheduleNotSet"));
}

void chronosky_test::test_ScheduledPostOperator_makeThreadPosts()
{
    {
        // 画像が多いときは10枚ずつのスレッドにする
        ScheduledPostOperator ope;
        setFreeUsage(ope);
        ope.setText("text");
        ope.setPostLanguages(QStringList() << "ja");
        ope.setSelfLabels(QStringList() << "sexual");
        ope.setQuote("quote_cid", QUOTE_URI);
        const QList<ChronoskyThreadPostData> posts = ope.makeThreadPosts(makeBlobs(25));
        QCOMPARE(posts.length(), 3);
        QCOMPARE(posts.at(0).text, QStringLiteral("text\n(1/3)"));
        QCOMPARE(posts.at(1).text, QStringLiteral("(2/3)"));
        QCOMPARE(posts.at(2).text, QStringLiteral("(3/3)"));
        QCOMPARE(posts.at(0).images.length(), 10);
        QCOMPARE(posts.at(1).images.length(), 10);
        QCOMPARE(posts.at(2).images.length(), 5);
        QCOMPARE(posts.at(0).images.first().cid, QStringLiteral("cid1"));
        QCOMPARE(posts.at(1).images.first().cid, QStringLiteral("cid11"));
        QCOMPARE(posts.at(2).images.last().cid, QStringLiteral("cid25"));
        for (const auto &post : posts) {
            QCOMPARE(post.langs, QStringList() << "ja");
            QCOMPARE(post.self_labels, QStringList() << "sexual");
        }
        // 引用は先頭のポストだけ
        QCOMPARE(posts.at(0).quote.uri, QUOTE_URI);
        QCOMPARE(posts.at(1).quote.uri, QString());
        QCOMPARE(posts.at(2).quote.uri, QString());
    }
    {
        // プランの上限が10枚より少ないときはその枚数で分ける
        ScheduledPostOperator ope;
        AppChronoskyPlanGetUsage::PlanLimits limits;
        limits.maxImagesPerPost = 4;
        limits.threadPosts = true;
        ope.setUsage(AppChronoskyPlanGetUsage::CurrentPlan(), limits,
                     AppChronoskyPlanGetUsage::UsageStats());
        ope.setText("text");
        const QList<ChronoskyThreadPostData> posts = ope.makeThreadPosts(makeBlobs(9));
        QCOMPARE(posts.length(), 3);
        QCOMPARE(posts.at(0).images.length(), 4);
        QCOMPARE(posts.at(1).images.length(), 4);
        QCOMPARE(posts.at(2).images.length(), 1);
        QCOMPARE(ope.maxImagesPerPost(), 4);
    }
    {
        // 画像がなければ1件で、番号を付けない
        ScheduledPostOperator ope;
        ope.setText("text");
        ope.setExternalLink("https://example.com/", "title", "description",
                            "https://example.com/thumb.jpg");
        const QList<ChronoskyThreadPostData> posts = ope.makeThreadPosts(QList<Blob>());
        QCOMPARE(posts.length(), 1);
        QCOMPARE(posts.at(0).text, QStringLiteral("text"));
        QCOMPARE(posts.at(0).external_uri, QStringLiteral("https://example.com/"));
        QCOMPARE(posts.at(0).external_title, QStringLiteral("title"));
        QCOMPARE(posts.at(0).external_description, QStringLiteral("description"));
        QCOMPARE(posts.at(0).external_thumb_url, QStringLiteral("https://example.com/thumb.jpg"));
    }
    {
        // ローカルファイルのサムネイルは送らない
        ScheduledPostOperator ope;
        ope.setText("text");
        ope.setExternalLink("https://example.com/", "title", "description",
                            "file:///tmp/thumb.jpg");
        const QList<ChronoskyThreadPostData> posts = ope.makeThreadPosts(QList<Blob>());
        QCOMPARE(posts.at(0).external_thumb_url, QString());
    }
    {
        // フィードのリンクは引用にする。引用があるときは引用を優先する
        ScheduledPostOperator ope;
        ope.setText("text");
        ope.setFeedGeneratorLink("at://did:plc:feed/app.bsky.feed.generator/feed", "feed_cid");
        QCOMPARE(ope.makeThreadPosts(QList<Blob>()).at(0).quote.cid, QStringLiteral("feed_cid"));
        ope.clear();
        ope.setQuote("quote_cid", QUOTE_URI);
        ope.setFeedGeneratorLink("at://did:plc:feed/app.bsky.feed.generator/feed", "feed_cid");
        QCOMPARE(ope.makeThreadPosts(QList<Blob>()).at(0).quote.cid, QStringLiteral("quote_cid"));
    }
}

void chronosky_test::test_ScheduledPostOperator_makeErrorMessage()
{
    QCOMPARE(ScheduledPostOperator::makeErrorMessage(
                     "Pending posts limit exceeded",
                     "{\"error\":\"PENDING_POSTS_LIMIT_EXCEEDED\",\"message\":\"Pending posts "
                     "limit exceeded\",\"limit\":15,\"current\":15,\"upgradeRequired\":true}"),
             QStringLiteral("Pending posts limit exceeded (15/15)"));
    QCOMPARE(ScheduledPostOperator::makeErrorMessage(
                     "Too soon", "{\"error\":\"SCHEDULE_TOO_SOON\",\"message\":\"Too soon\"}"),
             QStringLiteral("Too soon"));
    QCOMPARE(ScheduledPostOperator::makeErrorMessage("message", "not json"),
             QStringLiteral("message"));
}

void chronosky_test::test_ScheduledPostOperator_loadUsage()
{
    {
        const QString uuid = AccountManager::getInstance()->updateAccount(
                QString(), m_service, "id", "pass", "did:plc:chronosky_ope", "chronosky.ope",
                "email", "accessJwt", "refreshJwt", true);
        ScheduledPostOperator ope;
        ope.setAccount(uuid);
        QSignalSpy spy(&ope, SIGNAL(finishedLoadUsage(bool)));
        ope.loadUsage();
        spy.wait();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.takeFirst().at(0).toBool(), true);
        QCOMPARE(ope.usageLoaded(), true);
        QCOMPARE(ope.planName().isEmpty(), false);
        // 予約中のリポストを含む
        QCOMPARE(ope.pendingPostsCount(), 4);
        QCOMPARE(ope.pendingPostsLimit(), 15);
        QCOMPARE(ope.monthlyPostsCount(), 12);
        QCOMPARE(ope.monthlyPostsLimit(), 75);
        QCOMPARE(ope.maxScheduleDays(), 30);
        QCOMPARE(ope.maxImagesPerPost(), 10);
        QCOMPARE(ope.threadPosts(), true);
        QCOMPARE(ope.threadPostsLimit(), 5);
        QCOMPARE(ope.running(), false);

        // アカウントを変えると取得し直す必要がある
        ope.setAccount(QStringLiteral("other"));
        QCOMPARE(ope.usageLoaded(), false);
        AccountManager::getInstance()->removeAccount(uuid);
    }
    {
        // Chronoskyに登録していない
        const QString uuid = AccountManager::getInstance()->updateAccount(
                QString(), m_service + "/unregistered", "id", "pass", "did:plc:chronosky_unreg",
                "chronosky.unreg", "email", "accessJwt", "refreshJwt", true);
        ScheduledPostOperator ope;
        ope.setAccount(uuid);
        QSignalSpy spy(&ope, SIGNAL(finishedLoadUsage(bool)));
        QSignalSpy spy_error(&ope, SIGNAL(errorOccurred(QString, QString)));
        ope.loadUsage();
        spy.wait();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.takeFirst().at(0).toBool(), false);
        QCOMPARE(spy_error.count(), 1);
        QCOMPARE(spy_error.takeFirst().at(0).toString(), QStringLiteral("USER_NOT_REGISTERED"));
        QCOMPARE(ope.usageLoaded(), false);
        AccountManager::getInstance()->removeAccount(uuid);
    }
}

void chronosky_test::test_ScheduledPostOperator_schedule()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QStringList images;
    for (int i = 0; i < 2; i++) {
        const QString image_path = dir.filePath(QString("image%1.png").arg(i));
        QImage image(40, 30, QImage::Format_RGB32);
        image.fill(Qt::white);
        QVERIFY(image.save(image_path));
        images.append(QUrl::fromLocalFile(image_path).toString());
    }

    const QString uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service, "id", "pass", "did:plc:chronosky_ope", "chronosky.ope", "email",
            "accessJwt", "refreshJwt", true);
    const QDateTime scheduled_at = QDateTime::currentDateTimeUtc().addDays(1);

    ScheduledPostOperator ope;
    ope.setAccount(uuid);
    ope.clear();
    ope.setText("scheduled text");
    ope.setPostLanguages(QStringList() << "ja");
    ope.setImages(images,
                  QStringList() << "alt0"
                                << "alt1");
    ope.setThreadGate("nobody", QStringList());
    ope.setPostGate(false, QStringList());
    ope.setScheduledAt(scheduled_at);

    QSignalSpy spy(&ope, SIGNAL(finished(bool, QString, QDateTime)));
    ope.schedule();
    spy.wait();
    QCOMPARE(spy.count(), 1);
    const QList<QVariant> arguments = spy.takeFirst();
    QCOMPARE(arguments.at(0).toBool(), true);
    QCOMPARE(arguments.at(1).toString(), QStringLiteral("sp-0100"));
    QCOMPARE(arguments.at(2).toDateTime(), scheduled_at);
    QCOMPARE(ope.running(), false);
    QCOMPARE(ope.progressMessage(), QString());
    // 応答にschedulerAuthorizationがないので状態は分からない
    QCOMPARE(ope.schedulerAuthorizationKnown(), false);
    QCOMPARE(ope.checkSchedulerAuthorization(scheduled_at), QString());

    const QString path = "/response/xrpc/app.chronosky.schedule.createPost";
    QCOMPARE(m_proxyHeaders.value(path), CHRONOSKY_PROXY);
    const QJsonObject actual = QJsonDocument::fromJson(m_postBodies.value(path)).object();
    QCOMPARE(
            actual.value("scheduledAt").toString(),
            AtProtocolInterface::AppChronoskyScheduleCreatePost::toScheduledAtString(scheduled_at));
    QCOMPARE(actual.value("threadgateRules").toArray(), QJsonArray());
    QCOMPARE(actual.value("disableQuotePosts").toBool(), true);
    QCOMPARE(actual.contains("replyTo"), false);
    const QJsonArray posts = actual.value("posts").toArray();
    QCOMPARE(posts.count(), 1);
    const QJsonObject post = posts.first().toObject();
    QCOMPARE(post.value("text").toString(), QStringLiteral("scheduled text"));
    QCOMPARE(post.value("langs").toArray(), QJsonArray({ "ja" }));
    const QJsonObject embed = post.value("embed").toObject();
    QCOMPARE(embed.value("$type").toString(), QStringLiteral("app.bsky.embed.images"));
    const QJsonArray embed_images = embed.value("images").toArray();
    QCOMPARE(embed_images.count(), 2);
    QCOMPARE(embed_images.at(0).toObject().value("alt").toString(), QStringLiteral("alt0"));
    QCOMPARE(embed_images.at(1).toObject().value("alt").toString(), QStringLiteral("alt1"));

    {
        // 予約時刻が近すぎるときは送らない
        m_postBodies.clear();
        ope.clear();
        ope.setText("too soon");
        ope.setScheduledAt(QDateTime::currentDateTimeUtc().addSecs(60));
        QSignalSpy spy_error(&ope, SIGNAL(errorOccurred(QString, QString)));
        QSignalSpy spy_finished(&ope, SIGNAL(finished(bool, QString, QDateTime)));
        ope.schedule();
        QCOMPARE(spy_error.count(), 1);
        QCOMPARE(spy_error.takeFirst().at(0).toString(), QStringLiteral("ScheduleTooSoon"));
        QCOMPARE(spy_finished.count(), 1);
        QCOMPARE(spy_finished.takeFirst().at(0).toBool(), false);
        QCOMPARE(m_postBodies.contains(path), false);
        QCOMPARE(ope.running(), false);
    }
    AccountManager::getInstance()->removeAccount(uuid);
}

void chronosky_test::test_ScheduledPostOperator_schedulerAuthorization()
{
    const QDateTime expires_at = QDateTime(QDate(2027, 1, 20), QTime(3, 0), QTimeZone::UTC);
    {
        // 応答にschedulerAuthorizationがないときは未認可とみなさない
        const QString uuid = AccountManager::getInstance()->updateAccount(
                QString(), m_service, "id", "pass", "did:plc:chronosky_ope", "chronosky.ope",
                "email", "accessJwt", "refreshJwt", true);
        ScheduledPostOperator ope;
        ope.setAccount(uuid);
        QSignalSpy spy(&ope, SIGNAL(finishedLoadUsage(bool)));
        ope.loadUsage();
        spy.wait();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.takeFirst().at(0).toBool(), true);
        QCOMPARE(ope.schedulerAuthorizationKnown(), false);
        QCOMPARE(ope.schedulerAuthorized(), true);
        QCOMPARE(ope.schedulerAuthorizationExpiresAt().isValid(), false);
        QCOMPARE(ope.schedulerAuthorizationUrl(), QStringLiteral("https://chronosky.app/"));
        QCOMPARE(ope.checkSchedulerAuthorization(QDateTime()), QString());
        QCOMPARE(ope.checkSchedulerAuthorization(expires_at.addDays(1)), QString());
        AccountManager::getInstance()->removeAccount(uuid);
    }
    {
        // 認可済み
        const QString uuid = AccountManager::getInstance()->updateAccount(
                QString(), m_service + "/authorized", "id", "pass", "did:plc:chronosky_auth",
                "chronosky.auth", "email", "accessJwt", "refreshJwt", true);
        ScheduledPostOperator ope;
        ope.setAccount(uuid);
        QSignalSpy spy(&ope, SIGNAL(finishedLoadUsage(bool)));
        QSignalSpy spy_changed(&ope, SIGNAL(schedulerAuthorizationChanged()));
        ope.loadUsage();
        spy.wait();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.takeFirst().at(0).toBool(), true);
        QVERIFY(spy_changed.count() > 0);
        QCOMPARE(ope.schedulerAuthorizationKnown(), true);
        QCOMPARE(ope.schedulerAuthorized(), true);
        QCOMPARE(ope.schedulerAuthorizationExpiresAt(), expires_at);
        QCOMPARE(ope.schedulerAuthorizationExpiresAt().timeSpec(), Qt::LocalTime);
        // URLがないときはChronoskyのトップページ
        QCOMPARE(ope.schedulerAuthorizationUrl(), QStringLiteral("https://chronosky.app/"));
        QCOMPARE(ope.checkSchedulerAuthorization(QDateTime()), QString());
        QCOMPARE(ope.checkSchedulerAuthorization(expires_at), QString());
        QCOMPARE(ope.checkSchedulerAuthorization(expires_at.addSecs(-60)), QString());
        // 予約日時より前に期限が切れる
        QCOMPARE(ope.checkSchedulerAuthorization(expires_at.addSecs(60)),
                 QStringLiteral("SchedulerAuthorizationExpiresBeforeSchedule"));
        QCOMPARE(ope.checkMessage(QStringLiteral("SchedulerAuthorizationExpiresBeforeSchedule"))
                         .isEmpty(),
                 false);

        // アカウントを変えると分からなくなる
        ope.setAccount(QStringLiteral("other"));
        QCOMPARE(ope.schedulerAuthorizationKnown(), false);
        QCOMPARE(ope.checkSchedulerAuthorization(expires_at.addSecs(60)), QString());
        AccountManager::getInstance()->removeAccount(uuid);
    }
    {
        // 未認可
        const QString uuid = AccountManager::getInstance()->updateAccount(
                QString(), m_service + "/unauthorized", "id", "pass", "did:plc:chronosky_unauth",
                "chronosky.unauth", "email", "accessJwt", "refreshJwt", true);
        ScheduledPostOperator ope;
        ope.setAccount(uuid);
        QSignalSpy spy(&ope, SIGNAL(finishedLoadUsage(bool)));
        ope.loadUsage();
        spy.wait();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.takeFirst().at(0).toBool(), true);
        QCOMPARE(ope.schedulerAuthorizationKnown(), true);
        QCOMPARE(ope.schedulerAuthorized(), false);
        QCOMPARE(ope.schedulerAuthorizationExpiresAt().isValid(), false);
        QCOMPARE(ope.schedulerAuthorizationUrl(),
                 QStringLiteral("https://chronosky.app/settings/authorization"));
        QCOMPARE(ope.checkSchedulerAuthorization(QDateTime()),
                 QStringLiteral("SchedulerNotAuthorized"));
        QCOMPARE(ope.checkSchedulerAuthorization(expires_at),
                 QStringLiteral("SchedulerNotAuthorized"));
        QCOMPARE(ope.checkMessage(QStringLiteral("SchedulerNotAuthorized")).isEmpty(), false);
        // clear()では消さない
        ope.clear();
        QCOMPARE(ope.schedulerAuthorizationKnown(), true);
        AccountManager::getInstance()->removeAccount(uuid);
    }
    {
        // getUsageが失敗したときは分からない
        const QString uuid = AccountManager::getInstance()->updateAccount(
                QString(), m_service + "/unregistered", "id", "pass", "did:plc:chronosky_unreg",
                "chronosky.unreg", "email", "accessJwt", "refreshJwt", true);
        ScheduledPostOperator ope;
        ope.setAccount(uuid);
        AppChronoskyPlanGetUsage::SchedulerAuthorization authorization;
        authorization.isAuthorized = false;
        ope.setSchedulerAuthorization(true, authorization);
        QSignalSpy spy(&ope, SIGNAL(finishedLoadUsage(bool)));
        ope.loadUsage();
        spy.wait();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.takeFirst().at(0).toBool(), false);
        QCOMPARE(ope.schedulerAuthorizationKnown(), false);
        AccountManager::getInstance()->removeAccount(uuid);
    }
}

void chronosky_test::test_ScheduledPostOperator_schedulerAuthorization_schedule()
{
    // 未認可でも予約は成功し、finishedを受けた時点で状態が更新されている
    const QString uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/unauthorized", "id", "pass", "did:plc:chronosky_unauth",
            "chronosky.unauth", "email", "accessJwt", "refreshJwt", true);
    const QDateTime scheduled_at = QDateTime::currentDateTimeUtc().addDays(1);

    ScheduledPostOperator ope;
    ope.setAccount(uuid);
    ope.clear();
    ope.setText("scheduled text");
    ope.setScheduledAt(scheduled_at);

    QString code_in_finished;
    connect(&ope, &ScheduledPostOperator::finished, this,
            [&](bool success, const QString &, const QDateTime &at) {
                if (success) {
                    code_in_finished = ope.checkSchedulerAuthorization(at);
                }
            });
    QSignalSpy spy(&ope, SIGNAL(finished(bool, QString, QDateTime)));
    ope.schedule();
    spy.wait();
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.takeFirst().at(0).toBool(), true);
    QCOMPARE(code_in_finished, QStringLiteral("SchedulerNotAuthorized"));
    QCOMPARE(ope.schedulerAuthorizationKnown(), true);
    QCOMPARE(ope.schedulerAuthorized(), false);
    QCOMPARE(ope.schedulerAuthorizationUrl(),
             QStringLiteral("https://chronosky.app/settings/authorization"));
    AccountManager::getInstance()->removeAccount(uuid);
}

void chronosky_test::test_ScheduledPostOperator_schedulerAuthorizationUrl_data()
{
    QTest::addColumn<bool>("known");
    QTest::addColumn<QString>("authorization_url");
    QTest::addColumn<QString>("expected");

    const QString top = QStringLiteral("https://chronosky.app/");
    QTest::newRow("https") << true << QStringLiteral("https://chronosky.app/authorize?x=1")
                           << QStringLiteral("https://chronosky.app/authorize?x=1");
    QTest::newRow("empty") << true << QString() << top;
    QTest::newRow("http") << true << QStringLiteral("http://chronosky.app/authorize") << top;
    QTest::newRow("javascript") << true << QStringLiteral("javascript:alert(1)") << top;
    QTest::newRow("file") << true << QStringLiteral("file:///etc/passwd") << top;
    QTest::newRow("no host") << true << QStringLiteral("https:///authorize") << top;
    QTest::newRow("unknown") << false << QStringLiteral("https://chronosky.app/authorize") << top;
}

void chronosky_test::test_ScheduledPostOperator_schedulerAuthorizationUrl()
{
    QFETCH(bool, known);
    QFETCH(QString, authorization_url);
    QFETCH(QString, expected);

    ScheduledPostOperator ope;
    AppChronoskyPlanGetUsage::SchedulerAuthorization authorization;
    authorization.isAuthorized = false;
    authorization.authorizationUrl = authorization_url;
    ope.setSchedulerAuthorization(known, authorization);
    QCOMPARE(ope.schedulerAuthorizationUrl(), expected);
}

void chronosky_test::test_ScheduledPostOperator_checkScheduledTime()
{
    ScheduledPostOperator ope;
    const QDateTime now(QDate(2027, 1, 10), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(ope.checkScheduledTimeAt(QDateTime(), now), QStringLiteral("ScheduleNotSet"));
    QCOMPARE(ope.checkScheduledTimeAt(now.addSecs(299), now), QStringLiteral("ScheduleTooSoon"));
    QCOMPARE(ope.checkScheduledTimeAt(now.addDays(60), now), QString());

    // 編集では予約数の上限を確認しない
    AppChronoskyPlanGetUsage::PlanLimits limits;
    limits.pendingPostsLimit = 15;
    limits.maxScheduleDays = 30;
    AppChronoskyPlanGetUsage::UsageStats usage;
    usage.pendingPostsCount = 15;
    ope.setUsage(AppChronoskyPlanGetUsage::CurrentPlan(), limits, usage);
    QCOMPARE(ope.checkScheduledTimeAt(now.addSecs(3600), now), QString());
    QCOMPARE(ope.checkScheduledTimeAt(now.addDays(31), now),
             QStringLiteral("ScheduleDaysExceeded"));
}

void chronosky_test::test_ScheduledPostListModel()
{
    const QString uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service, "id", "pass", "did:plc:chronosky_list", "chronosky.list", "email",
            "accessJwt", "refreshJwt", true);

    ScheduledPostListModel model;
    model.setAccount(uuid);
    QCOMPARE(model.status(), QStringLiteral("PENDING"));
    {
        QSignalSpy spy(&model, SIGNAL(finished(bool)));
        model.getLatest();
        spy.wait();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.takeFirst().at(0).toBool(), true);
    }
    const QUrlQuery query(m_queries.value("/response/xrpc/app.chronosky.schedule.listItems"));
    QCOMPARE(query.queryItemValue("status"), QStringLiteral("PENDING"));
    QCOMPARE(query.queryItemValue("kind"), QStringLiteral("POST"));
    QCOMPARE(query.queryItemValue("page"), QStringLiteral("1"));
    QCOMPARE(query.queryItemValue("limit"), QStringLiteral("20"));

    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.hasMore(), false);
    QCOMPARE(model.item(0, ScheduledPostListModel::IdRole).toString(), QStringLiteral("sp-0001"));
    QCOMPARE(model.item(0, ScheduledPostListModel::TextRole).toString(),
             QStringLiteral("thread head"));
    QCOMPARE(model.item(0, ScheduledPostListModel::StatusRole).toString(),
             QStringLiteral("PENDING"));
    QCOMPARE(model.item(0, ScheduledPostListModel::ScheduledAtDateTimeRole).toDateTime(),
             QDateTime(QDate(2027, 1, 10), QTime(12, 0, 0), QTimeZone::UTC));
    QCOMPARE(model.item(0, ScheduledPostListModel::ImageThumbsRole).toStringList(),
             QStringList() << "https://example.com/thumb1.jpg");
    QCOMPARE(model.item(0, ScheduledPostListModel::ImageCountRole).toInt(), 1);
    QCOMPARE(model.item(0, ScheduledPostListModel::ThreadCountRole).toInt(), 2);
    QCOMPARE(model.item(0, ScheduledPostListModel::LangsRole).toStringList(),
             QStringList() << "ja");
    QCOMPARE(model.item(1, ScheduledPostListModel::IdRole).toString(), QStringLiteral("sp-0003"));
    QCOMPARE(model.item(1, ScheduledPostListModel::ErrorMsgRole).toString(),
             QStringLiteral("Session expired"));
    QCOMPARE(model.item(1, ScheduledPostListModel::ImageCountRole).toInt(), 0);
    QCOMPARE(model.item(1, ScheduledPostListModel::ThreadCountRole).toInt(), 1);
    QCOMPARE(model.item(1, ScheduledPostListModel::EditableRole).toBool(), false);

    {
        // 変更後の本文と日時が行に反映される
        QSignalSpy spy(&model, SIGNAL(finishedUpdate(bool)));
        model.update("sp-0001", "updated text",
                     QDateTime(QDate(2027, 1, 11), QTime(3, 30, 0), QTimeZone::UTC));
        spy.wait();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.takeFirst().at(0).toBool(), true);
        QCOMPARE(model.item(0, ScheduledPostListModel::TextRole).toString(),
                 QStringLiteral("updated text"));
        QCOMPARE(model.item(0, ScheduledPostListModel::ScheduledAtDateTimeRole).toDateTime(),
                 QDateTime(QDate(2027, 1, 11), QTime(3, 30, 0), QTimeZone::UTC));
    }
    {
        // 削除した行はなくなる
        QSignalSpy spy(&model, SIGNAL(finishedRemove(bool)));
        model.remove("sp-0001");
        spy.wait();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.takeFirst().at(0).toBool(), true);
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.indexOf("sp-0001"), -1);
        QCOMPARE(model.indexOf("sp-0003"), 0);
        QJsonObject expect;
        expect.insert("id", "sp-0001");
        QCOMPARE(QJsonDocument::fromJson(
                         m_postBodies.value("/response/xrpc/app.chronosky.schedule.deletePost"))
                         .object(),
                 expect);
    }
    {
        // 状態を切り替えて読み直す
        model.setStatus("FAILED");
        QSignalSpy spy(&model, SIGNAL(finished(bool)));
        model.getLatest();
        spy.wait();
        QCOMPARE(spy.count(), 1);
        const QUrlQuery query_failed(
                m_queries.value("/response/xrpc/app.chronosky.schedule.listItems"));
        QCOMPARE(query_failed.queryItemValue("status"), QStringLiteral("FAILED"));
        QCOMPARE(model.rowCount(), 2);
    }
    AccountManager::getInstance()->removeAccount(uuid);

    {
        // 上限エラーは上限と現在の値を付けて通知する
        const QString uuid_limit = AccountManager::getInstance()->updateAccount(
                QString(), m_service + "/limit", "id", "pass", "did:plc:chronosky_limit",
                "chronosky.limit", "email", "accessJwt", "refreshJwt", true);
        ScheduledPostListModel model_limit;
        model_limit.setAccount(uuid_limit);
        QSignalSpy spy(&model_limit, SIGNAL(finished(bool)));
        QSignalSpy spy_error(&model_limit, SIGNAL(errorOccurred(QString, QString)));
        model_limit.getLatest();
        spy.wait();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.takeFirst().at(0).toBool(), false);
        QCOMPARE(spy_error.count(), 1);
        const QList<QVariant> arguments = spy_error.takeFirst();
        QCOMPARE(arguments.at(0).toString(), QStringLiteral("PENDING_POSTS_LIMIT_EXCEEDED"));
        QVERIFY(arguments.at(1).toString().endsWith("(10/10)"));
        QCOMPARE(model_limit.rowCount(), 0);
        AccountManager::getInstance()->removeAccount(uuid_limit);
    }
}

void chronosky_test::test_ScheduledPostListModel_isEditable()
{
    const QDateTime now(QDate(2027, 1, 10), QTime(12, 0, 0), QTimeZone::UTC);
    QCOMPARE(ScheduledPostListModel::isEditable("PENDING", "2027-01-10T12:02:01.000Z", now), true);
    // 予約時刻の2分前を過ぎると編集できない
    QCOMPARE(ScheduledPostListModel::isEditable("PENDING", "2027-01-10T12:02:00.000Z", now), false);
    QCOMPARE(ScheduledPostListModel::isEditable("FAILED", "2027-01-11T12:00:00.000Z", now), false);
    QCOMPARE(ScheduledPostListModel::isEditable("PENDING", "invalid", now), false);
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

void chronosky_test::setFreeUsage(ScheduledPostOperator &ope)
{
    AppChronoskyPlanGetUsage::PlanLimits limits;
    limits.monthlyPostsLimit = 75;
    limits.pendingPostsLimit = 15;
    limits.maxScheduleDays = 30;
    limits.maxImagesPerPost = 10;
    limits.threadPosts = true;
    limits.threadPostsLimit = 5;
    ope.setUsage(AppChronoskyPlanGetUsage::CurrentPlan(), limits,
                 AppChronoskyPlanGetUsage::UsageStats());
}

QTEST_MAIN(chronosky_test)

#include "tst_chronosky_test.moc"
