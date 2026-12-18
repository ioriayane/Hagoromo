#include <QtTest>
#include <QCoreApplication>

#include "webserver.h"
#include "unittest_common.h"
#include "account/accountmanager.h"
#include "atprotocol/lexicons_func_unknown.h"
#include "standardsite/documentstreamsource.h"
#include "standardsite/publicationresolver.h"
#include "standardsite/standarddocumentlistmodel.h"
#include "standardsite/standarddocumentmodel.h"
#include "standardsite/subscriptiondocumentlistmodel.h"

#define AUTHOR_DID QStringLiteral("did:plc:standardsite_author")
#define DOC_URI(rkey) QString("at://did:plc:standardsite_author/site.standard.document/" rkey)
#define PUB1_URI                                                                                   \
    QStringLiteral("at://did:plc:standardsite_author/site.standard.publication/3mbpub000001")
#define PUB2_URI                                                                                   \
    QStringLiteral("at://did:plc:standardsite_other/site.standard.publication/3mbpub000002")
#define PUBN_URI                                                                                   \
    QStringLiteral("at://did:plc:standardsite_notfound/site.standard.publication/3mbpub000009")

class standardsite_test : public QObject
{
    Q_OBJECT

public:
    standardsite_test();
    ~standardsite_test();

private slots:
    void initTestCase();
    void cleanupTestCase();
    void test_StandardDocumentListModel_otherUser();
    void test_StandardDocumentListModel_ownAccount();
    void test_StandardDocumentListModel_notFound();
    void test_StandardDocumentListModel_scheduledOnlyPage();
    void test_StandardDocumentModel();
    void test_SubscriptionDocumentListModel();
    void test_SubscriptionDocumentListModel_recovery();
    void test_PublicationResolver();
    void test_PublicationResolver_serviceEndpoint();
    void test_DocumentStreamSource_url();
    void test_DocumentStreamSource_connection();
    void test_DocumentStreamSource_reconnecting();
    void test_DocumentStreamSource_backoff();
    void test_SubscriptionDocumentListModel_realtime();

private:
    WebServer m_mockServer;
    quint16 m_listenPort;
    QString m_service;
    // 認証情報付きで受けたGETリクエストのパス
    QStringList m_authorizedGetPaths;
    // 受けたGETリクエストのパスとクエリ
    QStringList m_getRequests;

    void verifyDocuments(const QString &uuid, const QString &target_service);
    QString blobUrl(const QString &repo, const QString &did, const QString &cid) const;
    // JetstreamでStandard.siteのドキュメントを受信したときのデータ
    QByteArray
    makeDocumentEvent(const QString &did, const QString &rkey, const QString &operation,
                      const QString &site, const QString &title, const QString &published_at,
                      qint64 seq,
                      const QString &collection = QStringLiteral("site.standard.document")) const;
};

standardsite_test::standardsite_test()
{
    QCoreApplication::setOrganizationName(QStringLiteral("relog"));
    QCoreApplication::setApplicationName(QStringLiteral("Hagoromo_unittest"));

    m_listenPort = m_mockServer.listen(QHostAddress::LocalHost, 0);
    m_service = QString("http://127.0.0.1:%1/response").arg(m_listenPort);

    connect(&m_mockServer, &WebServer::receivedGet, [=](const QHttpServerRequest &request) {
        m_getRequests.append(request.url().path() + "?" + request.url().query());
        for (const auto &header : request.headers().toListOfPairs()) {
            const QByteArray name = header.first.toLower();
            if (name == "authorization" || name == "dpop") {
                m_authorizedGetPaths.append(request.url().path());
                break;
            }
        }
    });
}

standardsite_test::~standardsite_test() { }

void standardsite_test::initTestCase()
{
    QCOMPARE_NE(m_listenPort, 0);
}

void standardsite_test::cleanupTestCase() { }

void standardsite_test::test_StandardDocumentListModel_otherUser()
{
    // 他のアカウントのドキュメントはDIDドキュメントのPDSから取得する
    const QString uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/repo/viewer", "id", "pass", "did:plc:standardsite_viewer",
            "viewer.example.com", "email", "accessJwt", "refreshJwt", true);
    verifyDocuments(uuid, QString());
    AccountManager::getInstance()->removeAccount(uuid);
}

void standardsite_test::test_StandardDocumentListModel_ownAccount()
{
    // 自分のドキュメントは自分のPDSから取得する
    const QString uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/repo/viewer", "id", "pass", AUTHOR_DID, "author.example.com",
            "email", "accessJwt", "refreshJwt", true);
    AccountManager::getInstance()->updateServiceEndpoint(uuid, m_service + "/repo/author");
    verifyDocuments(uuid, QString());
    AccountManager::getInstance()->removeAccount(uuid);
}

void standardsite_test::test_StandardDocumentListModel_notFound()
{
    const QString uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/repo/viewer", "id", "pass", "did:plc:standardsite_viewer",
            "viewer.example.com", "email", "accessJwt", "refreshJwt", true);

    StandardDocumentListModel model;
    model.setAccount(uuid);
    model.setPlcDirectory(m_service + "/plc");

    // 対象が未指定
    QVERIFY(!model.getLatest());

    // PDSが分からないときは自分のPDSに問い合わせない
    model.setTargetDid("did:plc:standardsite_notfound");
    QSignalSpy spy(&model, SIGNAL(runningChanged()));
    QSignalSpy spy_error(&model, SIGNAL(errorOccurred(const QString &, const QString &)));
    QVERIFY(model.getLatest());
    spy.wait();
    QCOMPARE(spy.count(), 2);
    QVERIFY(!model.running());
    QCOMPARE(spy_error.count(), 1);
    QCOMPARE(model.rowCount(), 0);
    QVERIFY(!model.getNext());

    AccountManager::getInstance()->removeAccount(uuid);
}

void standardsite_test::test_StandardDocumentListModel_scheduledOnlyPage()
{
    // 公開前のドキュメントだけのページが続いても、公開済みのものが見つかるまで続きを取得する
    const QString uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/repo/viewer", "id", "pass", "did:plc:standardsite_viewer",
            "viewer.example.com", "email", "accessJwt", "refreshJwt", true);

    StandardDocumentListModel model;
    model.setAccount(uuid);
    model.setPlcDirectory(m_service + "/plc");
    model.setTargetDid("did:plc:standardsite_scheduled");

    QSignalSpy spy(&model, SIGNAL(runningChanged()));
    QSignalSpy spy_error(&model, SIGNAL(errorOccurred(const QString &, const QString &)));
    QVERIFY(model.getLatest());
    QTRY_VERIFY(!model.running());
    // 続きを取得している間も実行中のまま
    QCOMPARE(spy.count(), 2);
    QCOMPARE(spy_error.count(), 0);
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.item(0, StandardDocumentListModel::UriRole).toString(),
             "at://did:plc:standardsite_scheduled/site.standard.document/3mbsch000002");
    QCOMPARE(model.item(1, StandardDocumentListModel::UriRole).toString(),
             "at://did:plc:standardsite_scheduled/site.standard.document/3mbsch000001");
    // 最後のページまで取得済み
    QVERIFY(!model.getNext());

    AccountManager::getInstance()->removeAccount(uuid);
}

void standardsite_test::test_StandardDocumentModel()
{
    m_authorizedGetPaths.clear();
    const QString uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/repo/viewer", "id", "pass", "did:plc:standardsite_viewer",
            "viewer.example.com", "email", "accessJwt", "refreshJwt", true);

    StandardDocumentModel model;
    model.setAccount(uuid);
    model.setPlcDirectory(m_service + "/plc");

    QSignalSpy spy(&model, SIGNAL(runningChanged()));
    QSignalSpy spy_error(&model, SIGNAL(errorOccurred(const QString &, const QString &)));

    // ドキュメント以外のuriは取得しない
    model.setUri(PUB1_URI);
    QVERIFY(model.getLatest());
    QTRY_VERIFY(!model.running());
    QCOMPARE(model.rowCount(), 0);

    // 所有者のPDSからuriのドキュメントを取得する
    const QString uri = QStringLiteral(
            "at://did:plc:standardsite_scheduled/site.standard.document/3mbsch000002");
    const QString repo = m_service + "/repo/scheduled";
    spy.clear();
    spy_error.clear();
    model.setUri(uri);
    QCOMPARE(model.uri(), uri);
    QVERIFY(model.getLatest());
    spy.wait();
    QCOMPARE(spy.count(), 2);
    QCOMPARE(spy_error.count(), 0);
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.item(0, StandardDocumentListModel::UriRole).toString(), uri);
    QCOMPARE(model.item(0, StandardDocumentListModel::TitleRole).toString(), "Published post");
    // 全文は前後の空白を除いて切り詰めない
    QString text_content;
    for (int i = 0; i < 300; i++) {
        text_content += QStringLiteral("本文");
    }
    QCOMPARE(model.item(0, StandardDocumentListModel::TextContentRole).toString(), text_content);
    QCOMPARE(model.item(0, StandardDocumentListModel::PreviewRole).toString(),
             text_content.left(StandardDocumentListModel::PREVIEW_LENGTH) + QChar(0x2026));
    QCOMPARE(model.item(0, StandardDocumentListModel::CoverImageRole).toString(),
             blobUrl(repo, "did:plc:standardsite_scheduled", "bafkreicover000002"));
    QCOMPARE(model.item(0, StandardDocumentListModel::BskyPostUriRole).toString(),
             "at://did:plc:standardsite_scheduled/app.bsky.feed.post/3mbpost00001");
    QCOMPARE(model.item(0, StandardDocumentListModel::PermalinkRole).toString(),
             "https://scheduled.example.com/posts/3mbsch000002");
    QVERIFY(!model.getNext());

    // ドキュメント以外のレコードが返ってきたときは表示しない
    spy.clear();
    model.setUri(DOC_URI("3mbdoc000003"));
    QVERIFY(model.getLatest());
    spy.wait();
    QCOMPARE(spy.count(), 2);
    QCOMPARE(model.rowCount(), 0);
    QCOMPARE(spy_error.count(), 1);
    QCOMPARE(spy_error.first().at(0).toString(), "InvalidRecord");

    // 他のアカウントのPDSに認証情報を送らない
    QCOMPARE(m_authorizedGetPaths, QStringList());

    AccountManager::getInstance()->removeAccount(uuid);
}

void standardsite_test::test_SubscriptionDocumentListModel()
{
    // 自分の購読情報にあるpublicationのドキュメントを所有者ごとに取得する
    m_authorizedGetPaths.clear();
    const QString uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/repo/viewer", "id", "pass", "did:plc:standardsite_viewer",
            "viewer.example.com", "email", "accessJwt", "refreshJwt", true);

    SubscriptionDocumentListModel model;
    model.setAccount(uuid);
    model.setPlcDirectory(m_service + "/plc");

    QSignalSpy spy(&model, SIGNAL(runningChanged()));
    QSignalSpy spy_error(&model, SIGNAL(errorOccurred(const QString &, const QString &)));
    QVERIFY(model.getLatest());
    QTRY_VERIFY(!model.running());
    QCOMPARE(spy.count(), 2);
    // 所有者を解決できないpublicationや不正な購読情報は飛ばす(エラーにしない)
    QCOMPARE(spy_error.count(), 0);

    // 購読しているpublicationの公開済みのドキュメントだけ
    // (所有者のリポジトリにあっても別のpublicationを名乗るものは含めない)
    QCOMPARE(model.rowCount(), 2);
    // (他の所有者のドキュメントのURIや別のコレクションのURIを返すレコードも含めない)
    QCOMPARE(model.item(0, StandardDocumentListModel::UriRole).toString(), DOC_URI("3mbdoc000003"));
    QCOMPARE(model.item(0, StandardDocumentListModel::DidRole).toString(),
             "did:plc:standardsite_author");
    QCOMPARE(model.item(0, StandardDocumentListModel::TitleRole).toString(), "Updated document");
    QCOMPARE(model.item(1, StandardDocumentListModel::UriRole).toString(),
             "at://did:plc:standardsite_other/site.standard.document/3mbodoc00001");
    QCOMPARE(model.item(1, StandardDocumentListModel::DidRole).toString(),
             "did:plc:standardsite_other");

    // 自動更新は表示中の一覧を消さず、続きの取得位置も変えない
    // (新しいドキュメントがなくても続きのページを取得しにいかない)
    const auto refresh = [&]() {
        m_getRequests.clear();
        spy.clear();
        model.setLoadingInterval(100);
        model.setAutoLoading(true);
        QTRY_VERIFY(spy.count() >= 1);
        model.setAutoLoading(false);
        QTRY_VERIFY(!model.running());
        QVERIFY(!m_getRequests.isEmpty());
        for (const auto &request : qAsConst(m_getRequests)) {
            QVERIFY2(!request.contains("cursor="), qPrintable(request));
        }
    };
    refresh();
    if (QTest::currentTestFailed())
        return;
    QCOMPARE(model.loadingInterval(), 100);
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(spy_error.count(), 0);

    // 続きは続きのある所有者だけ取得する(続きのページには購読中のpublicationのものがない)
    m_getRequests.clear();
    spy.clear();
    QVERIFY(model.getNext());
    QTRY_VERIFY(!model.running());
    QCOMPARE(spy.count(), 2);
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(m_getRequests.filter("/repo/author/xrpc/com.atproto.repo.listRecords").size(), 1);
    QVERIFY(m_getRequests.filter("/repo/author/xrpc/com.atproto.repo.listRecords")
                    .first()
                    .contains("cursor=3mbdoc000002"));
    QCOMPARE(m_getRequests.filter("/repo/other/").size(), 0);
    QVERIFY(!model.getNext());

    // 最後まで読み込んだ後に自動更新しても、読み込み済みのページを取得し直さない
    refresh();
    if (QTest::currentTestFailed())
        return;
    QCOMPARE(model.rowCount(), 2);
    QVERIFY(!model.getNext());

    // 他のアカウントのPDSに認証情報を送らない
    QCOMPARE(m_authorizedGetPaths, QStringList());

    AccountManager::getInstance()->removeAccount(uuid);
}

void standardsite_test::test_SubscriptionDocumentListModel_recovery()
{
    // 取得に失敗した所有者は、次の自動更新で取得し直せる
    const QString uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/repo/viewer", "id", "pass", "did:plc:standardsite_viewer",
            "viewer.example.com", "email", "accessJwt", "refreshJwt", true);

    const auto refresh = [&](SubscriptionDocumentListModel &model) {
        m_getRequests.clear();
        QSignalSpy spy(&model, SIGNAL(runningChanged()));
        model.setLoadingInterval(100);
        model.setAutoLoading(true);
        QTRY_VERIFY(spy.count() >= 1);
        model.setAutoLoading(false);
        QTRY_VERIFY(!model.running());
    };

    {
        // 初回にPDSを解決できなかった所有者も、復旧後は続きを取得できる
        SubscriptionDocumentListModel model;
        model.setAccount(uuid);
        model.setPlcDirectory(m_service + "/plc/none");
        QVERIFY(model.getLatest());
        QTRY_VERIFY(!model.running());
        QCOMPARE(model.rowCount(), 0);
        QVERIFY(!model.getNext());

        model.setPlcDirectory(m_service + "/plc");
        refresh(model);
        if (QTest::currentTestFailed())
            return;
        QCOMPARE(model.rowCount(), 2);

        m_getRequests.clear();
        QVERIFY(model.getNext());
        QTRY_VERIFY(!model.running());
        QCOMPARE(m_getRequests.filter("/repo/author/xrpc/com.atproto.repo.listRecords").size(), 1);
        QVERIFY(m_getRequests.filter("/repo/author/xrpc/com.atproto.repo.listRecords")
                        .first()
                        .contains("cursor=3mbdoc000002"));
    }
    {
        // PDSを移行した所有者は、以前のPDSに取得できなくなったらDIDから解決し直す
        SubscriptionDocumentListModel model;
        model.setAccount(uuid);
        model.setPlcDirectory(m_service + "/plc/moved");
        m_getRequests.clear();
        QVERIFY(model.getLatest());
        QTRY_VERIFY(!model.running());
        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(m_getRequests.filter("/repo/moved/xrpc/com.atproto.repo.listRecords").size(), 1);

        model.setPlcDirectory(m_service + "/plc");
        refresh(model);
        if (QTest::currentTestFailed())
            return;
        QCOMPARE(m_getRequests.filter("/repo/moved/").size(), 0);
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.item(0, StandardDocumentListModel::UriRole).toString(),
                 DOC_URI("3mbdoc000003"));
    }

    AccountManager::getInstance()->removeAccount(uuid);
}

void standardsite_test::test_PublicationResolver()
{
    AtProtocolInterface::AccountData account;
    account.did = "did:plc:standardsite_viewer";
    account.service = m_service + "/repo/viewer";
    account.accessJwt = "accessJwt";

    PublicationResolver resolver;
    resolver.setAccount(account);
    resolver.setPlcDirectory(m_service + "/plc");
    QSignalSpy spy(&resolver, SIGNAL(resolved(const QString &, bool)));

    // 形式が不正なuriはすぐに失敗する
    const QString invalid_uri =
            "at://did:plc:standardsite_other/site.standard.document/3mbdoc000001";
    resolver.resolve(invalid_uri);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.takeFirst().at(1).toBool(), false);
    QVERIFY(resolver.status(invalid_uri) == PublicationResolver::Status::Failed);

    // 同じpublicationは1回だけ取得する
    resolver.resolve(PUB2_URI);
    QVERIFY(resolver.status(PUB2_URI) == PublicationResolver::Status::Resolving);
    resolver.resolve(PUB2_URI);
    QVERIFY(spy.wait());
    QCOMPARE(spy.count(), 1);
    {
        const QList<QVariant> arguments = spy.takeFirst();
        QCOMPARE(arguments.at(0).toString(), PUB2_URI);
        QCOMPARE(arguments.at(1).toBool(), true);
    }
    QVERIFY(resolver.status(PUB2_URI) == PublicationResolver::Status::Resolved);
    {
        const StandardPublicationItem item = resolver.publication(PUB2_URI);
        QCOMPARE(item.uri, PUB2_URI);
        QCOMPARE(item.cid, "bafyreipub000002");
        QCOMPARE(item.did, "did:plc:standardsite_other");
        QCOMPARE(item.serviceEndpoint, m_service + "/repo/other");
        QCOMPARE(item.record.url, "https://other.example.com/magazine");
        QCOMPARE(item.record.name, "Other Magazine");
        QCOMPARE(item.record.icon.cid, QString());
    }
    // 取得済みなら何もしない
    resolver.resolve(PUB2_URI);
    QVERIFY(!spy.wait(500));

    // 登録済みのPDSを使う(DIDドキュメントは取得しない)
    resolver.setServiceEndpoint(AUTHOR_DID, m_service + "/repo/author");
    resolver.resolve(PUB1_URI);
    QVERIFY(spy.wait());
    QCOMPARE(spy.takeFirst().at(1).toBool(), true);
    QCOMPARE(resolver.publication(PUB1_URI).record.name, "Author Blog");
    QCOMPARE(resolver.publication(PUB1_URI).record.icon.cid, "bafkreiicon000001");

    // PDSが分からない
    resolver.resolve(PUBN_URI);
    QVERIFY(spy.wait());
    QCOMPARE(spy.takeFirst().at(1).toBool(), false);
    QVERIFY(resolver.status(PUBN_URI) == PublicationResolver::Status::Failed);
    resolver.resolve(PUBN_URI);
    QCOMPARE(spy.count(), 0);

    // 失敗したものだけ再取得できるようになる
    resolver.resetFailed();
    QVERIFY(resolver.status(PUBN_URI) == PublicationResolver::Status::Unknown);
    QVERIFY(resolver.status(invalid_uri) == PublicationResolver::Status::Unknown);
    QVERIFY(resolver.status(PUB1_URI) == PublicationResolver::Status::Resolved);
    QVERIFY(resolver.status(PUB2_URI) == PublicationResolver::Status::Resolved);
}

void standardsite_test::test_PublicationResolver_serviceEndpoint()
{
    m_authorizedGetPaths.clear();
    const QString author_repo = m_service + "/repo/author";

    // 自分のpublicationでも、登録されたPDSを自分のPDSより優先する
    // (自分のPDSにはpublicationのレコードがない)
    {
        AtProtocolInterface::AccountData account;
        account.did = AUTHOR_DID;
        account.service = m_service + "/repo/viewer";
        account.accessJwt = "accessJwt";

        PublicationResolver resolver;
        resolver.setAccount(account);
        resolver.setServiceEndpoint(AUTHOR_DID, author_repo);
        QSignalSpy spy(&resolver, SIGNAL(resolved(const QString &, bool)));
        resolver.resolve(PUB1_URI);
        QVERIFY(spy.wait());
        QCOMPARE(spy.takeFirst().at(1).toBool(), true);
        QCOMPARE(resolver.publication(PUB1_URI).serviceEndpoint, author_repo);
    }

    // 自分のPDSから取得したpublicationも実際のURLで保持する
    // (アカウントを切り替えても別のアカウントのPDSを参照しない)
    {
        AtProtocolInterface::AccountData account;
        account.did = AUTHOR_DID;
        account.service = m_service + "/repo/viewer";
        account.service_endpoint = author_repo + "/";
        account.accessJwt = "accessJwt";

        PublicationResolver resolver;
        resolver.setAccount(account);
        // 自分のPDSとして空で登録しても実際のURLになる
        resolver.setServiceEndpoint(AUTHOR_DID, QString());
        // 他のアカウントのPDSは空では登録しない
        resolver.setServiceEndpoint("did:plc:standardsite_other", QString());
        QSignalSpy spy(&resolver, SIGNAL(resolved(const QString &, bool)));
        resolver.resolve(PUB1_URI);
        QVERIFY(spy.wait());
        QCOMPARE(spy.takeFirst().at(1).toBool(), true);
        QCOMPARE(resolver.publication(PUB1_URI).serviceEndpoint, author_repo);

        AtProtocolInterface::AccountData other_account;
        other_account.did = "did:plc:standardsite_viewer";
        other_account.service = m_service + "/repo/viewer";
        other_account.accessJwt = "accessJwt";
        resolver.setAccount(other_account);
        QCOMPARE(resolver.publication(PUB1_URI).serviceEndpoint, author_repo);

        // 他のアカウントのPDSはDIDドキュメントから解決する
        resolver.setPlcDirectory(m_service + "/plc");
        resolver.resolve(PUB2_URI);
        QVERIFY(spy.wait());
        QCOMPARE(spy.takeFirst().at(1).toBool(), true);
        QCOMPARE(resolver.publication(PUB2_URI).serviceEndpoint, m_service + "/repo/other");
    }

    // 他のアカウントのPDSに認証情報を送らない
    QCOMPARE(m_authorizedGetPaths, QStringList());
}

void standardsite_test::verifyDocuments(const QString &uuid, const QString &target_service)
{
    m_authorizedGetPaths.clear();

    StandardDocumentListModel model;
    model.setAccount(uuid);
    model.setPlcDirectory(m_service + "/plc");
    model.setTargetDid(AUTHOR_DID);
    model.setTargetServiceEndpoint(target_service);

    QStringList changed_uris;
    connect(&model, &QAbstractItemModel::dataChanged,
            [&](const QModelIndex &top_left, const QModelIndex &bottom_right,
                const QList<int> &roles) {
                Q_UNUSED(bottom_right)
                if (roles.contains(StandardDocumentListModel::PublicationNameRole)) {
                    changed_uris.append(
                            model.item(top_left.row(), StandardDocumentListModel::UriRole)
                                    .toString());
                }
            });

    QSignalSpy spy(&model, SIGNAL(runningChanged()));
    QSignalSpy spy_error(&model, SIGNAL(errorOccurred(const QString &, const QString &)));

    // 1ページ目: 公開日時が未来のドキュメントは除き、更新日時の新しい順に並ぶ
    QVERIFY(model.getLatest());
    QVERIFY(!model.getLatest());
    spy.wait();
    QCOMPARE(spy.count(), 2);
    QVERIFY(!model.running());
    QCOMPARE(spy_error.count(), 0);
    QCOMPARE(model.rowCount(), 3);
    QCOMPARE(model.item(0, StandardDocumentListModel::UriRole).toString(), DOC_URI("3mbdoc000003"));
    QCOMPARE(model.item(1, StandardDocumentListModel::UriRole).toString(), DOC_URI("3mbdoc000004"));
    QCOMPARE(model.item(2, StandardDocumentListModel::UriRole).toString(), DOC_URI("3mbdoc000002"));

    // 2ページ目: 同じuriは置き換え、取得済みの行の間にも並び順どおりに入る
    spy.clear();
    QVERIFY(model.getNext());
    spy.wait();
    QCOMPARE(spy.count(), 2);
    QCOMPARE(spy_error.count(), 0);
    QCOMPARE(model.rowCount(), 4);
    QCOMPARE(model.item(0, StandardDocumentListModel::UriRole).toString(), DOC_URI("3mbdoc000004"));
    QCOMPARE(model.item(1, StandardDocumentListModel::UriRole).toString(), DOC_URI("3mbdoc000003"));
    QCOMPARE(model.item(2, StandardDocumentListModel::UriRole).toString(), DOC_URI("3mbdoc000001"));
    QCOMPARE(model.item(3, StandardDocumentListModel::UriRole).toString(), DOC_URI("3mbdoc000002"));
    // 続きはない
    QVERIFY(!model.getNext());

    // publicationの取得を待つ(取得できなかったものも通知される)
    QTRY_VERIFY(changed_uris.contains(DOC_URI("3mbdoc000003")));
    QTRY_VERIFY(changed_uris.contains(DOC_URI("3mbdoc000002")));
    QTRY_VERIFY(changed_uris.contains(DOC_URI("3mbdoc000001")));
    // publicationの取得が終わったらpermalinkは確定(取得できなかったものも含む)
    for (int i = 0; i < model.rowCount(); i++) {
        QVERIFY(model.item(i, StandardDocumentListModel::PermalinkReadyRole).toBool());
    }
    QVERIFY(model.isSameUrl(model.item(0, StandardDocumentListModel::PermalinkRole).toString(),
                            "https://loose.example.com/"));
    QVERIFY(!model.isSameUrl(model.item(0, StandardDocumentListModel::PermalinkRole).toString(),
                             "https://other.example.com/"));

    const QString author_repo = m_service + "/repo/author";
    int row;

    // publicationに属さないドキュメント(更新されたもの)
    row = 0;
    QCOMPARE(model.item(row, StandardDocumentListModel::CidRole).toString(), "bafyrei3mbdoc000004");
    QCOMPARE(model.item(row, StandardDocumentListModel::DidRole).toString(), AUTHOR_DID);
    QCOMPARE(model.item(row, StandardDocumentListModel::TitleRole).toString(),
             "Loose document (updated)");
    QCOMPARE(model.item(row, StandardDocumentListModel::PreviewRole).toString(),
             "A document without publication record.");
    QCOMPARE(model.item(row, StandardDocumentListModel::PublishedAtRole).toString(),
             AtProtocolType::LexiconsTypeUnknown::formatDateTime("2026-11-01T00:00:00.000Z", true));
    QCOMPARE(model.item(row, StandardDocumentListModel::UpdatedAtRole).toString(),
             AtProtocolType::LexiconsTypeUnknown::formatDateTime("2026-11-25T00:00:00.000Z", true));
    QCOMPARE(model.item(row, StandardDocumentListModel::PermalinkRole).toString(),
             "https://loose.example.com");
    QCOMPARE(model.item(row, StandardDocumentListModel::PublicationUriRole).toString(), QString());
    QCOMPARE(model.item(row, StandardDocumentListModel::PublicationNameRole).toString(),
             "loose.example.com");
    QCOMPARE(model.item(row, StandardDocumentListModel::PublicationUrlRole).toString(),
             "https://loose.example.com/");
    QCOMPARE(model.item(row, StandardDocumentListModel::PublicationIconRole).toString(), QString());
    QCOMPARE(model.item(row, StandardDocumentListModel::CoverImageRole).toString(), QString());

    // 自分のpublicationに属するドキュメント
    row = 1;
    QCOMPARE(model.item(row, StandardDocumentListModel::TitleRole).toString(), "Updated document");
    QCOMPARE(model.item(row, StandardDocumentListModel::PreviewRole).toString(),
             "Updated later than published.");
    QCOMPARE(model.item(row, StandardDocumentListModel::UpdatedAtRole).toString(),
             AtProtocolType::LexiconsTypeUnknown::formatDateTime("2026-11-20T08:30:00.000Z", true));
    QCOMPARE(model.item(row, StandardDocumentListModel::LabelsRole).toStringList(),
             QStringList() << "graphic-media");
    QCOMPARE(model.item(row, StandardDocumentListModel::PermalinkRole).toString(),
             "https://blog.example.com/posts/no-leading-slash");
    QCOMPARE(model.item(row, StandardDocumentListModel::PublicationUriRole).toString(), PUB1_URI);
    QCOMPARE(model.item(row, StandardDocumentListModel::PublicationNameRole).toString(),
             "Author Blog");
    QCOMPARE(model.item(row, StandardDocumentListModel::PublicationUrlRole).toString(),
             "https://blog.example.com/");
    QCOMPARE(model.item(row, StandardDocumentListModel::PublicationIconRole).toString(),
             blobUrl(author_repo, AUTHOR_DID, "bafkreiicon000001"));

    // publicationを取得できなかったドキュメント
    row = 2;
    QCOMPARE(model.item(row, StandardDocumentListModel::TitleRole).toString(),
             "Unknown publication");
    QCOMPARE(model.item(row, StandardDocumentListModel::PermalinkRole).toString(), QString());
    QCOMPARE(model.item(row, StandardDocumentListModel::PublicationUriRole).toString(), PUBN_URI);
    QCOMPARE(model.item(row, StandardDocumentListModel::PublicationNameRole).toString(), QString());
    QCOMPARE(model.item(row, StandardDocumentListModel::PublicationUrlRole).toString(), QString());

    // 他のアカウントのpublicationに属するドキュメント
    row = 3;
    QCOMPARE(model.item(row, StandardDocumentListModel::TitleRole).toString(), "Long document");
    QCOMPARE(model.item(row, StandardDocumentListModel::DescriptionRole).toString(),
             "How to get started.");
    // 本文は先頭だけ(サロゲートペアの途中で切らない)
    QCOMPARE(model.item(row, StandardDocumentListModel::PreviewRole).toString(),
             QString(499, 'a') + QChar(0x2026));
    QCOMPARE(model.item(row, StandardDocumentListModel::UpdatedAtRole).toString(), QString());
    QCOMPARE(model.item(row, StandardDocumentListModel::TagsRole).toStringList(),
             QStringList() << "atproto"
                           << "blog");
    QCOMPARE(model.item(row, StandardDocumentListModel::LabelsRole).toStringList(), QStringList());
    QCOMPARE(model.item(row, StandardDocumentListModel::CoverImageRole).toString(),
             blobUrl(author_repo, AUTHOR_DID, "bafkreicover000001"));
    QCOMPARE(model.item(row, StandardDocumentListModel::BskyPostUriRole).toString(),
             "at://did:plc:standardsite_author/app.bsky.feed.post/3mbpost00001");
    QCOMPARE(model.item(row, StandardDocumentListModel::PermalinkRole).toString(),
             "https://other.example.com/magazine/posts/getting-started");
    QCOMPARE(model.item(row, StandardDocumentListModel::PublicationNameRole).toString(),
             "Other Magazine");
    QCOMPARE(model.item(row, StandardDocumentListModel::PublicationIconRole).toString(), QString());

    // 階層のない一覧なので子の行はない
    QCOMPARE(model.rowCount(model.index(0)), 0);

    // 他のアカウントのPDSに認証情報を送らない
    QCOMPARE(m_authorizedGetPaths, QStringList());

    // アカウントを切り替えても取得元のPDSのURLは変わらない
    const QString other_uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/repo/viewer", "id", "pass", "did:plc:standardsite_viewer2",
            "viewer2.example.com", "email", "accessJwt", "refreshJwt", true);
    model.setAccount(other_uuid);
    QCOMPARE(model.item(1, StandardDocumentListModel::PublicationIconRole).toString(),
             blobUrl(author_repo, AUTHOR_DID, "bafkreiicon000001"));
    QCOMPARE(model.item(3, StandardDocumentListModel::CoverImageRole).toString(),
             blobUrl(author_repo, AUTHOR_DID, "bafkreicover000001"));
    model.setAccount(uuid);
    AccountManager::getInstance()->removeAccount(other_uuid);

    // 取得し直すと最初の状態に戻る
    spy.clear();
    QVERIFY(model.getLatest());
    QCOMPARE(model.rowCount(), 0);
    spy.wait();
    QCOMPARE(spy.count(), 2);
    QCOMPARE(model.rowCount(), 3);
    QCOMPARE(model.item(0, StandardDocumentListModel::TitleRole).toString(), "Updated document");
    // publicationは取得済みのものを使う
    QCOMPARE(model.item(0, StandardDocumentListModel::PublicationNameRole).toString(),
             "Author Blog");
}

QString standardsite_test::blobUrl(const QString &repo, const QString &did,
                                   const QString &cid) const
{
    return QString("%1/xrpc/com.atproto.sync.getBlob?did=%2&cid=%3").arg(repo, did, cid);
}

void standardsite_test::test_DocumentStreamSource_url()
{
    const QStringList dids = QStringList() << "did:plc:b"
                                           << "did:plc:a";
    QUrl url = DocumentStreamSource::makeUrl("wss://jetstream.example.com/", dids, 0);
    QCOMPARE(url.toString(QUrl::FullyDecoded),
             "wss://jetstream.example.com/xrpc/network.bsky.jetstream.subscribeEvents"
             "?collections=site.standard.document&kinds=commit&dids=did:plc:a&dids=did:plc:b");

    // 受信位置の指定
    url = DocumentStreamSource::makeUrl("wss://jetstream.example.com", dids, 1765000000000000);
    QCOMPARE(QUrlQuery(url).queryItemValue("cursor"), "1765000000000000");

    // DIDが多すぎるときはdidsを付けない(受信側で絞り込む)
    QStringList many_dids;
    for (int i = 0; i <= DocumentStreamSource::MAX_URL_DIDS; i++) {
        many_dids.append(QString("did:plc:owner%1").arg(i));
    }
    url = DocumentStreamSource::makeUrl("wss://jetstream.example.com", many_dids, 0);
    QVERIFY(!QUrlQuery(url).hasQueryItem("dids"));
    QCOMPARE(QUrlQuery(url).queryItemValue("collections"), "site.standard.document");
    many_dids.removeLast();
    url = DocumentStreamSource::makeUrl("wss://jetstream.example.com", many_dids, 0);
    QCOMPARE(QUrlQuery(url).allQueryItemValues("dids").length(),
             DocumentStreamSource::MAX_URL_DIDS);
}

void standardsite_test::test_DocumentStreamSource_connection()
{
    DocumentStreamSource source;
    source.forUnittest = true;
    source.setServiceEndpoint("wss://jetstream.example.com");

    QHash<QString, DocumentStreamSource::Target> targets;
    DocumentStreamSource::Target target;
    target.publications.insert(PUB1_URI);
    targets.insert(AUTHOR_DID, target);
    targets.insert("did:plc:standardsite_other", target);

    // 指定した時刻から受信する
    const qint64 start_us = 1764500000000000;
    source.start(targets, start_us);
    QVERIFY(source.running());
    QCOMPARE(source.testConnectCount(), 1);
    QCOMPARE(QUrlQuery(source.testLastUrl()).allQueryItemValues("dids"),
             QStringList() << AUTHOR_DID << "did:plc:standardsite_other");
    QCOMPARE(QUrlQuery(source.testLastUrl()).queryItemValue("cursor"), QString::number(start_us));

    // 受信したイベントの時刻(Jetstreamが受け取った時刻)で受信位置を進める
    const qint64 event_us =
            QDateTime::fromString("2026-12-01T00:00:00.000Z", Qt::ISODateWithMs).toMSecsSinceEpoch()
            * 1000;
    source.testReceived(makeDocumentEvent(AUTHOR_DID, "3mbrt0000001", "create", PUB1_URI,
                                          "Realtime", "2026-12-01T00:00:00.000Z", 1));
    QCOMPARE(source.testCursor(), event_us);
    // 古い時刻のイベントを受信しても戻らない
    QJsonObject json = QJsonDocument::fromJson(makeDocumentEvent(AUTHOR_DID, "3mbrt0000001",
                                                                 "update", PUB1_URI, "Realtime",
                                                                 "2026-12-01T00:00:00.000Z", 2))
                               .object();
    QJsonObject payload = json.value("payload").toObject();
    payload.insert("time", "2026-11-30T00:00:00.000Z");
    json.insert("payload", payload);
    source.testReceived(QJsonDocument(json).toJson(QJsonDocument::Compact));
    QCOMPARE(source.testCursor(), event_us);

    // 接続状態を通知する
    QSignalSpy spy_connected(&source, SIGNAL(connectedChanged(bool)));
    QVERIFY(!source.connected());
    source.testConnected();
    QVERIFY(source.connected());
    QCOMPARE(spy_connected.count(), 1);

    // 切断やDNSなどの失敗では受信位置を残し、続きから受信する
    source.testError("SocketError", "HostNotFoundError");
    source.testDisconnected();
    QVERIFY(!source.connected());
    QCOMPARE(spy_connected.count(), 2);
    QCOMPARE(source.testCursor(), event_us);

    // 接続先を変えても受信位置(時刻)はそのまま使う
    source.setServiceEndpoint("wss://jetstream2.example.com");
    QCOMPARE(source.testConnectCount(), 2);
    QCOMPARE(source.testLastUrl().host(), "jetstream2.example.com");
    QCOMPARE(QUrlQuery(source.testLastUrl()).queryItemValue("cursor"), QString::number(event_us));

    // 受信の遅れが原因で切断されたときは受信位置を捨てる
    source.testError("ConsumerTooSlow", "too slow");
    QCOMPARE(source.testCursor(), 0);
    // 受信位置を指定せずに接続したときは、接続した時刻から少し戻した時刻を受信位置にする
    const qint64 before_us = QDateTime::currentMSecsSinceEpoch() * 1000;
    source.testConnected();
    QVERIFY(source.testCursor() >= before_us - DocumentStreamSource::CLOCK_MARGIN_US);
    QVERIFY(source.testCursor() < before_us);

    // 開始し直すと受信対象と受信位置を置き換える(接続中は切断し終えてから接続し直す)
    targets.remove("did:plc:standardsite_other");
    source.start(targets, start_us);
    QCOMPARE(source.testConnectCount(), 2);
    source.testDisconnected();
    QCOMPARE(source.testConnectCount(), 3);
    QCOMPARE(QUrlQuery(source.testLastUrl()).allQueryItemValues("dids"),
             QStringList() << AUTHOR_DID);
    QCOMPARE(QUrlQuery(source.testLastUrl()).queryItemValue("cursor"), QString::number(start_us));

    // 停止中は接続しない
    source.stop();
    QVERIFY(!source.running());
    source.setServiceEndpoint("wss://jetstream.example.com");
    QCOMPARE(source.testConnectCount(), 3);
}

void standardsite_test::test_DocumentStreamSource_reconnecting()
{
    DocumentStreamSource source;
    source.forUnittest = true;
    source.setServiceEndpoint("wss://jetstream.example.com");

    QHash<QString, DocumentStreamSource::Target> targets;
    DocumentStreamSource::Target target;
    target.publications.insert(PUB1_URI);
    targets.insert(AUTHOR_DID, target);

    int received_count = 0;
    int removed_count = 0;
    connect(&source, &DocumentStreamSource::documentReceived,
            [&](const StandardDocumentItem &) { received_count++; });
    connect(&source, &DocumentStreamSource::documentRemoved,
            [&](const QString &) { removed_count++; });

    const qint64 start_us = 1764500000000000;
    const qint64 event_us =
            QDateTime::fromString("2026-12-01T00:00:00.000Z", Qt::ISODateWithMs).toMSecsSinceEpoch()
            * 1000;
    source.start(targets, start_us);
    QCOMPARE(source.testConnectCount(), 1);
    source.testConnected();
    source.testReceived(makeDocumentEvent(AUTHOR_DID, "3mbrt0000001", "create", PUB1_URI,
                                          "Realtime", "2026-12-01T00:00:00.000Z", 1));
    QCOMPARE(received_count, 1);
    QCOMPARE(source.testCursor(), event_us);

    // 一覧を取得し直したときのように、受信位置を巻き戻して開始し直す
    // 切断し終えるまでに前の接続から届いたものは使わず、受信位置も進めない
    // (進めると、巻き戻した位置から受信し直すはずの変更を取りこぼす)
    source.start(targets, start_us);
    QCOMPARE(source.testConnectCount(), 1);
    QCOMPARE(source.testCursor(), start_us);
    source.testReceived(makeDocumentEvent(AUTHOR_DID, "3mbrt0000002", "create", PUB1_URI,
                                          "While closing", "2026-12-01T00:00:00.000Z", 2));
    source.testReceived(makeDocumentEvent(AUTHOR_DID, "3mbrt0000001", "delete", QString(),
                                          QString(), QString(), 3));
    QCOMPARE(received_count, 1);
    QCOMPARE(removed_count, 0);
    QCOMPARE(source.testCursor(), start_us);

    // 切断し終えたら巻き戻した受信位置から接続し直し、そこからは受信したものを使う
    source.testDisconnected();
    QCOMPARE(source.testConnectCount(), 2);
    QCOMPARE(QUrlQuery(source.testLastUrl()).queryItemValue("cursor"), QString::number(start_us));
    source.testConnected();
    source.testReceived(makeDocumentEvent(AUTHOR_DID, "3mbrt0000002", "create", PUB1_URI,
                                          "After reconnect", "2026-12-01T00:00:00.000Z", 2));
    QCOMPARE(received_count, 2);
    QCOMPARE(source.testCursor(), event_us);

    // 接続先の変更で接続し直すときも、切断し終えるまでに届いたものは使わない
    // (受信位置は残したまま続きから受信し直すので、そこで受信できる)
    source.setServiceEndpoint("wss://jetstream2.example.com");
    QCOMPARE(source.testConnectCount(), 2);
    source.testReceived(makeDocumentEvent(AUTHOR_DID, "3mbrt0000003", "create", PUB1_URI,
                                          "While closing", "2026-12-01T00:00:00.000Z", 4));
    QCOMPARE(received_count, 2);
    source.testDisconnected();
    QCOMPARE(source.testConnectCount(), 3);
    QCOMPARE(source.testLastUrl().host(), "jetstream2.example.com");
    QCOMPARE(QUrlQuery(source.testLastUrl()).queryItemValue("cursor"), QString::number(event_us));

    // 切断し終える前に停止したら接続し直さず、停止後に開始すれば受信できる
    source.testConnected();
    source.start(targets, start_us);
    source.stop();
    source.testDisconnected();
    QCOMPARE(source.testConnectCount(), 3);
    source.start(targets, start_us);
    QCOMPARE(source.testConnectCount(), 4);
    source.testReceived(makeDocumentEvent(AUTHOR_DID, "3mbrt0000003", "create", PUB1_URI,
                                          "After restart", "2026-12-01T00:00:00.000Z", 5));
    QCOMPARE(received_count, 3);
}

void standardsite_test::test_DocumentStreamSource_backoff()
{
    DocumentStreamSource source;
    source.forUnittest = true;
    source.setServiceEndpoint("wss://jetstream.example.com");

    QHash<QString, DocumentStreamSource::Target> targets;
    DocumentStreamSource::Target target;
    target.publications.insert(PUB1_URI);
    targets.insert(AUTHOR_DID, target);

    const int initial = DocumentStreamSource::RECONNECT_INTERVAL;
    source.start(targets, 1764500000000000);
    QCOMPARE(source.testReconnectInterval(), initial);

    // 接続できてもすぐに切断される状況では、再接続の間隔を戻さずに広げていく
    source.testConnected();
    source.testDisconnected();
    QCOMPARE(source.testReconnectInterval(), initial * 2);
    source.testConnected();
    source.testDisconnected();
    QCOMPARE(source.testReconnectInterval(), initial * 4);

    // pingに応答があれば接続が生きているとみなして間隔を戻す
    source.testConnected();
    source.testPong();
    QCOMPARE(source.testReconnectInterval(), initial);
    source.testDisconnected();
    QCOMPARE(source.testReconnectInterval(), initial * 2);

    // イベントを受信したときも間隔を戻す
    source.testConnected();
    source.testReceived(makeDocumentEvent(AUTHOR_DID, "3mbrt0000001", "create", PUB1_URI,
                                          "Realtime", "2026-12-01T00:00:00.000Z", 1));
    QCOMPARE(source.testReconnectInterval(), initial);
    source.testDisconnected();

    // 上限を超えて広げない
    for (int i = 0; i < 20; i++) {
        source.testConnected();
        source.testDisconnected();
    }
    QCOMPARE(source.testReconnectInterval(), DocumentStreamSource::MAX_RECONNECT_INTERVAL);

    // 停止したあとに開始し直したら初期値から始める
    source.stop();
    source.start(targets, 1764500000000000);
    QCOMPARE(source.testReconnectInterval(), initial);
}

void standardsite_test::test_SubscriptionDocumentListModel_realtime()
{
    const QString uuid = AccountManager::getInstance()->updateAccount(
            QString(), m_service + "/repo/viewer", "id", "pass", "did:plc:standardsite_viewer",
            "viewer.example.com", "email", "accessJwt", "refreshJwt", true);

    SubscriptionDocumentListModel model;
    model.setAccount(uuid);
    model.setPlcDirectory(m_service + "/plc");
    DocumentStreamSource *stream = model.testStreamSource();
    stream->forUnittest = true;
    stream->setServiceEndpoint("wss://jetstream.example.com");

    // 購読情報から取得し終えるまでは接続しない
    model.setRealtime(true);
    QCOMPARE(stream->testConnectCount(), 0);

    const qint64 started_us = QDateTime::currentMSecsSinceEpoch() * 1000;
    QVERIFY(model.getLatest());
    QTRY_VERIFY(!model.running());
    QCOMPARE(model.rowCount(), 2);

    // 購読しているpublicationの所有者だけを受信し、一覧を取得し始めた時刻から受信する
    QCOMPARE(stream->testConnectCount(), 1);
    const QUrlQuery query(stream->testLastUrl());
    QCOMPARE(query.queryItemValue("collections"), "site.standard.document");
    QCOMPARE(query.queryItemValue("kinds"), "commit");
    const QStringList dids = query.allQueryItemValues("dids");
    QVERIFY(dids.contains(AUTHOR_DID));
    QVERIFY(dids.contains("did:plc:standardsite_other"));
    QVERIFY(!dids.contains("did:plc:standardsite_viewer"));
    QVERIFY(query.queryItemValue("cursor").toLongLong() >= started_us);

    const QString new_uri = DOC_URI("3mbrt0000001");

    // 作成されたドキュメントを並び順どおりに追加する
    stream->testReceived(makeDocumentEvent(AUTHOR_DID, "3mbrt0000001", "create", PUB1_URI,
                                           "Realtime post", "2026-12-01T00:00:00.000Z", 101));
    QCOMPARE(model.rowCount(), 3);
    QCOMPARE(model.item(0, StandardDocumentListModel::UriRole).toString(), new_uri);
    QCOMPARE(model.item(0, StandardDocumentListModel::TitleRole).toString(), "Realtime post");
    QCOMPARE(model.item(1, StandardDocumentListModel::UriRole).toString(), DOC_URI("3mbdoc000003"));

    // 購読していないpublication、他の所有者のpublicationを名乗るもの、
    // 購読していない所有者、ドキュメント以外のコレクションは無視する
    stream->testReceived(makeDocumentEvent(AUTHOR_DID, "3mbrt0000002", "create",
                                           "at://did:plc:standardsite_author/"
                                           "site.standard.publication/3mbpub000099",
                                           "Not subscribed", "2026-12-01T00:00:00.000Z", 102));
    stream->testReceived(makeDocumentEvent("did:plc:standardsite_other", "3mbrt0000003", "create",
                                           PUB1_URI, "Claims author publication",
                                           "2026-12-01T00:00:00.000Z", 103));
    stream->testReceived(makeDocumentEvent("did:plc:standardsite_unknown", "3mbrt0000004", "create",
                                           PUB1_URI, "Unknown owner", "2026-12-01T00:00:00.000Z",
                                           104));
    stream->testReceived(makeDocumentEvent(AUTHOR_DID, "3mbrt0000005", "create", PUB1_URI,
                                           "Other collection", "2026-12-01T00:00:00.000Z", 105,
                                           "site.standard.publication"));
    QCOMPARE(model.rowCount(), 3);

    // 更新されたドキュメントを置き換える
    stream->testReceived(makeDocumentEvent(AUTHOR_DID, "3mbrt0000001", "update", PUB1_URI,
                                           "Realtime post (edited)", "2026-12-01T00:00:00.000Z",
                                           106));
    QCOMPARE(model.rowCount(), 3);
    QCOMPARE(model.item(0, StandardDocumentListModel::TitleRole).toString(),
             "Realtime post (edited)");

    // 公開日時が未来に変わったものは一覧から除く
    stream->testReceived(makeDocumentEvent(AUTHOR_DID, "3mbrt0000001", "update", PUB1_URI,
                                           "Realtime post (scheduled)", "2999-01-01T00:00:00.000Z",
                                           107));
    QCOMPARE(model.rowCount(), 2);

    // 削除されたドキュメントを一覧から除く
    stream->testReceived(makeDocumentEvent(AUTHOR_DID, "3mbrt0000001", "create", PUB1_URI,
                                           "Realtime post", "2026-12-01T00:00:00.000Z", 108));
    QCOMPARE(model.rowCount(), 3);
    stream->testReceived(makeDocumentEvent(AUTHOR_DID, "3mbrt0000001", "delete", QString(),
                                           QString(), QString(), 109));
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.item(0, StandardDocumentListModel::UriRole).toString(), DOC_URI("3mbdoc000003"));

    // 購読していないpublicationへ変更されたものは一覧から除く
    stream->testReceived(makeDocumentEvent(AUTHOR_DID, "3mbdoc000003", "update",
                                           "at://did:plc:standardsite_author/"
                                           "site.standard.publication/3mbpub000099",
                                           "Moved", "2026-12-01T00:00:00.000Z", 110));
    QCOMPARE(model.rowCount(), 1);

    // リアルタイム更新中は自動更新(定期的な取得)をしない
    model.setLoadingInterval(100);
    model.setAutoLoading(true);
    QVERIFY(model.autoLoading());
    QVERIFY(!model.testTimerActive());

    // 一覧を取得し直したら、その受信対象で取得し始めた時刻から受信し直す
    // (取得中の変更は取得結果を反映したあとに受信し直すので、受信した内容が優先される)
    const qint64 reload_us = QDateTime::currentMSecsSinceEpoch() * 1000;
    QVERIFY(model.getLatest());
    QTRY_VERIFY(!model.running());
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(stream->testConnectCount(), 2);
    QVERIFY(QUrlQuery(stream->testLastUrl()).queryItemValue("cursor").toLongLong() >= reload_us);

    // PDSを解決できていない所有者のドキュメントの画像は自分のPDSへ問い合わせない
    // (解決できている所有者はそのPDSから取得する)
    const auto add_cover = [](const QByteArray &message) {
        QJsonObject json = QJsonDocument::fromJson(message).object();
        QJsonObject payload = json.value("payload").toObject();
        QJsonObject record = payload.value("record").toObject();
        QJsonObject ref;
        ref.insert("$link", "bafkreicover");
        QJsonObject blob;
        blob.insert("$type", "blob");
        blob.insert("ref", ref);
        blob.insert("mimeType", "image/png");
        blob.insert("size", 1);
        record.insert("coverImage", blob);
        payload.insert("record", record);
        json.insert("payload", payload);
        return QJsonDocument(json).toJson(QJsonDocument::Compact);
    };
    stream->testReceived(add_cover(
            makeDocumentEvent("did:plc:standardsite_notfound", "3mbrt0000007", "create", PUBN_URI,
                              "Unresolved owner", "2026-12-02T00:00:00.000Z", 114)));
    stream->testReceived(
            add_cover(makeDocumentEvent(AUTHOR_DID, "3mbrt0000008", "create", PUB1_URI,
                                        "Resolved owner", "2026-12-01T00:00:00.000Z", 115)));
    QCOMPARE(model.rowCount(), 4);
    QCOMPARE(model.item(0, StandardDocumentListModel::TitleRole).toString(), "Unresolved owner");
    QCOMPARE(model.item(0, StandardDocumentListModel::CoverImageRole).toString(), QString());
    QCOMPARE(model.item(1, StandardDocumentListModel::TitleRole).toString(), "Resolved owner");
    QCOMPARE(model.item(1, StandardDocumentListModel::CoverImageRole).toString(),
             blobUrl(m_service + "/repo/author", AUTHOR_DID, "bafkreicover"));
    stream->testReceived(makeDocumentEvent("did:plc:standardsite_notfound", "3mbrt0000007",
                                           "delete", QString(), QString(), QString(), 116));
    stream->testReceived(makeDocumentEvent(AUTHOR_DID, "3mbrt0000008", "delete", QString(),
                                           QString(), QString(), 117));
    QCOMPARE(model.rowCount(), 2);

    // 止めたら受信せず、自動更新が指定されていれば定期的な取得に切り替える
    model.setRealtime(false);
    QVERIFY(!stream->running());
    QVERIFY(model.testTimerActive());
    model.setAutoLoading(false);
    QVERIFY(!model.testTimerActive());
    QCOMPARE(model.rowCount(), 2);
    stream->testReceived(makeDocumentEvent(AUTHOR_DID, "3mbrt0000006", "create", PUB1_URI,
                                           "After stop", "2026-12-01T00:00:00.000Z", 111));
    QCOMPARE(model.rowCount(), 2);

    // 自動更新中にリアルタイム更新へ切り替えたら、定期的な取得を止めて受信を始める
    model.setAutoLoading(true);
    QVERIFY(model.testTimerActive());
    model.setRealtime(true);
    QVERIFY(!model.testTimerActive());
    QVERIFY(stream->running());

    // Jetstreamとの接続状態を通知する(カラムのヘッダーのアイコンの表示用)
    QSignalSpy spy_receiving(&model, SIGNAL(receivingChanged()));
    QVERIFY(!model.receiving());
    stream->testConnected();
    QVERIFY(model.receiving());
    stream->testDisconnected();
    QVERIFY(!model.receiving());
    stream->testConnected();
    QVERIFY(model.receiving());
    model.setRealtime(false);
    QVERIFY(!model.receiving());
    QCOMPARE(spy_receiving.count(), 4);

    AccountManager::getInstance()->removeAccount(uuid);
}

QByteArray standardsite_test::makeDocumentEvent(const QString &did, const QString &rkey,
                                                const QString &operation, const QString &site,
                                                const QString &title, const QString &published_at,
                                                qint64 seq, const QString &collection) const
{
    QJsonObject payload;
    payload.insert("$type", "network.bsky.jetstream.subscribeEvents#commit");
    payload.insert("did", did);
    payload.insert("seq", seq);
    payload.insert("time", "2026-12-01T00:00:00.000Z");
    payload.insert("operation", operation);
    payload.insert("collection", collection);
    payload.insert("rkey", rkey);
    payload.insert("rev", "3msx2efqjtc27");
    if (operation != "delete") {
        QJsonObject record;
        record.insert("$type", collection);
        record.insert("site", site);
        record.insert("path", "/posts/" + rkey);
        record.insert("title", title);
        record.insert("publishedAt", published_at);
        payload.insert("cid", "bafyrei" + rkey);
        payload.insert("record", record);
    }
    QJsonObject json;
    json.insert("$type", "message");
    json.insert("payload", payload);
    return QJsonDocument(json).toJson(QJsonDocument::Compact);
}

QTEST_MAIN(standardsite_test)

#include "tst_standardsite_test.moc"
