#include <QtTest>
#include <QCoreApplication>

#include "webserver.h"
#include "unittest_common.h"
#include "account/accountmanager.h"
#include "atprotocol/lexicons_func_unknown.h"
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

QTEST_MAIN(standardsite_test)

#include "tst_standardsite_test.moc"
