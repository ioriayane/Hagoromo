#include <QtTest>
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include "webserver.h"
#include "blogclient.h"
#include "blogcommands.h"
#include "blogrecords.h"
#include "sessionstore.h"

using namespace BlogRecords;

class standardsitewriter_test : public QObject
{
    Q_OBJECT

public:
    standardsitewriter_test();
    ~standardsitewriter_test();

private slots:
    void initTestCase();
    void cleanupTestCase();
    void init();

    void test_BlogRecords_entryRecord();
    void test_BlogRecords_documentRecord();
    void test_BlogRecords_parseRelativeDateTime();
    void test_BlogRecords_toPlainText();
    void test_BlogRecords_paths();
    void test_BlogRecords_articleHtml();
    void test_SessionStore();
    void test_BlogClient_isTokenExpired();
    void test_BlogClient_pdsFromDidDoc();
    void test_BlogClient_login();
    void test_BlogClient_refresh();
    void test_BlogClient_expiredToken();
    void test_BlogCommands_createEntries();
    void test_BlogCommands_createEntries_draft();
    void test_BlogCommands_createEntries_documentOnly();
    void test_BlogCommands_updateEntry();
    void test_BlogCommands_deleteEntry();
    void test_BlogCommands_subscribe();
    void test_BlogCommands_clean();
    void test_BlogCommands_export();

private:
    WebServer m_mockServer;
    quint16 m_listenPort = 0;
    QString m_service;

    // POSTされた内容(パスとJSON)
    QStringList m_postPaths;
    QList<QJsonObject> m_postJsons;
    // POSTへの応答(パスの末尾 -> JSON)
    QHash<QString, QString> m_postReplies;
    QStringList m_getPaths;
    QStringList m_getAuthorizations;

    static QString makeJwt(qint64 exp);
    Session makeSession(const QString &repo) const;
    QList<QJsonObject> writesOf(int index) const;
};

standardsitewriter_test::standardsitewriter_test()
{
    QCoreApplication::setOrganizationName(QStringLiteral("relog"));
    QCoreApplication::setApplicationName(QStringLiteral("Hagoromo_unittest"));

    m_listenPort = m_mockServer.listen(QHostAddress::LocalHost, 0);
    m_service = QString("http://127.0.0.1:%1/response").arg(m_listenPort);

    connect(&m_mockServer, &WebServer::receivedPost,
            [=](const QHttpServerRequest &request, bool &result, QString &json) {
                const QString path = request.url().path();
                m_postPaths.append(path);
                m_postJsons.append(QJsonDocument::fromJson(request.body()).object());
                result = false;
                for (auto it = m_postReplies.cbegin(); it != m_postReplies.cend(); ++it) {
                    if (path.endsWith(it.key())) {
                        json = it.value();
                        result = true;
                        break;
                    }
                }
            });
    connect(&m_mockServer, &WebServer::receivedGet, [=](const QHttpServerRequest &request) {
        m_getPaths.append(request.url().path());
        QString authorization;
        for (const auto &header : request.headers().toListOfPairs()) {
            if (header.first.toLower() == "authorization") {
                authorization = QString::fromUtf8(header.second);
            }
        }
        m_getAuthorizations.append(authorization);
    });
}

standardsitewriter_test::~standardsitewriter_test() { }

void standardsitewriter_test::initTestCase()
{
    QCOMPARE_NE(m_listenPort, 0);
}

void standardsitewriter_test::cleanupTestCase() { }

void standardsitewriter_test::init()
{
    m_postPaths.clear();
    m_postJsons.clear();
    m_postReplies.clear();
    m_getPaths.clear();
    m_getAuthorizations.clear();
    m_postReplies.insert("/xrpc/com.atproto.repo.applyWrites",
                         "{\"commit\":{\"cid\":\"bafyreicommit\",\"rev\":\"rev\"},\"results\":[]}");
}

QString standardsitewriter_test::makeJwt(qint64 exp)
{
    QJsonObject payload;
    payload.insert("scope", "com.atproto.appPass");
    payload.insert("sub", "did:plc:blog");
    payload.insert("exp", exp);
    const auto options = QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals;
    return QString("%1.%2.%3")
            .arg(QString::fromUtf8(QByteArray("{\"alg\":\"ES256K\"}").toBase64(options)),
                 QString::fromUtf8(
                         QJsonDocument(payload).toJson(QJsonDocument::Compact).toBase64(options)),
                 QStringLiteral("signature"));
}

Session standardsitewriter_test::makeSession(const QString &repo) const
{
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    Session session;
    session.did = "did:plc:blog";
    session.handle = "blog.example.com";
    session.service = m_service + "/repo/" + repo;
    session.accessJwt = makeJwt(now + 3600);
    session.refreshJwt = makeJwt(now + 86400);
    return session;
}

QList<QJsonObject> standardsitewriter_test::writesOf(int index) const
{
    QList<QJsonObject> writes;
    for (const auto &value : m_postJsons.at(index).value("writes").toArray()) {
        writes.append(value.toObject());
    }
    return writes;
}

void standardsitewriter_test::test_BlogRecords_entryRecord()
{
    Entry entry;
    entry.publication = "at://did:plc:blog/site.standard.publication/pub1";
    entry.title = "title";
    entry.path = "/entries/abc";
    entry.content = "body";
    entry.draft = true;
    entry.tags = QStringList() << "a"
                               << "b";
    entry.coverImage.cid = "bafkreicover";
    entry.coverImage.mimeType = "image/jpeg";
    entry.coverImage.size = 1234;
    entry.createdAt = parseDateTime("2026-12-01T00:00:00.000Z");

    const QJsonObject record = makeEntryRecord(entry);
    QCOMPARE(record.value("$type").toString(), ENTRY_COLLECTION);
    QCOMPARE(record.value("status").toString(), "draft");
    QCOMPARE(record.value("createdAt").toString(), "2026-12-01T00:00:00.000Z");
    QVERIFY(!record.contains("publishedAt"));
    QVERIFY(!record.contains("updatedAt"));
    QCOMPARE(record.value("coverImage").toObject().value("ref").toObject().value("$link"),
             "bafkreicover");

    const Entry parsed = parseEntryRecord(record);
    QCOMPARE(parsed.publication, entry.publication);
    QCOMPARE(parsed.title, entry.title);
    QCOMPARE(parsed.path, entry.path);
    QCOMPARE(parsed.content, entry.content);
    QCOMPARE(parsed.draft, true);
    QCOMPARE(parsed.tags, entry.tags);
    QCOMPARE(parsed.coverImage.cid, entry.coverImage.cid);
    QCOMPARE(parsed.coverImage.size, 1234);
    QCOMPARE(parsed.createdAt, entry.createdAt);
    QVERIFY(!parsed.publishedAt.isValid());
}

void standardsitewriter_test::test_BlogRecords_documentRecord()
{
    Entry entry;
    entry.publication = "at://did:plc:blog/site.standard.publication/pub1";
    entry.title = "title";
    entry.path = "/entries/abc";
    entry.content = "# Heading\n\nBody text";
    entry.createdAt = parseDateTime("2026-12-01T00:00:00.000Z");
    entry.updatedAt = parseDateTime("2026-12-03T00:00:00.000Z");

    QJsonObject record = makeDocumentRecord(entry, DocumentOptions());
    QCOMPARE(record.value("$type").toString(), DOCUMENT_COLLECTION);
    QCOMPARE(record.value("site").toString(), entry.publication);
    QCOMPARE(record.value("path").toString(), "/entries/abc");
    QCOMPARE(record.value("textContent").toString(), "Heading\n\nBody text");
    QCOMPARE(record.value("description").toString(), "Heading Body text");
    // 公開日時がなければ作成日時
    QCOMPARE(record.value("publishedAt").toString(), "2026-12-01T00:00:00.000Z");
    QCOMPARE(record.value("updatedAt").toString(), "2026-12-03T00:00:00.000Z");
    QVERIFY(!record.contains("content"));

    entry.publishedAt = parseDateTime("2026-12-02T00:00:00.000Z");
    DocumentOptions options;
    options.site = "https://example.com";
    options.withoutTextContent = true;
    record = makeDocumentRecord(entry, options);
    QCOMPARE(record.value("site").toString(), "https://example.com");
    QCOMPARE(record.value("publishedAt").toString(), "2026-12-02T00:00:00.000Z");
    QVERIFY(!record.contains("textContent"));
}

void standardsitewriter_test::test_BlogRecords_parseRelativeDateTime()
{
    const QDateTime now = parseDateTime("2026-12-14T12:00:00.000Z");
    QCOMPARE(parseRelativeDateTime("", now), now);
    QCOMPARE(parseRelativeDateTime("now", now), now);
    QCOMPARE(parseRelativeDateTime("+30s", now), now.addSecs(30));
    QCOMPARE(parseRelativeDateTime("-5m", now), now.addSecs(-300));
    QCOMPARE(parseRelativeDateTime("+1h", now), now.addSecs(3600));
    QCOMPARE(parseRelativeDateTime("-2d", now), now.addDays(-2));
    QCOMPARE(parseRelativeDateTime("2026-12-31T00:00:00Z", now),
             parseDateTime("2026-12-31T00:00:00.000Z"));
    QVERIFY(!parseRelativeDateTime("tomorrow", now).isValid());
    QVERIFY(!parseRelativeDateTime("+1y", now).isValid());
}

void standardsitewriter_test::test_BlogRecords_toPlainText()
{
    QCOMPARE(toPlainText(
                     "## Title\n\n- item **bold** and *em*\n> quote [link](https://example.com)\n"
                     "```\n# code\n```\n`inline`"),
             "Title\n\nitem bold and em\nquote link\n# code\ninline");

    QCOMPARE(makeDescription("short\ntext"), "short text");
    const QString long_text = QString(200, QChar('a'));
    const QString description = makeDescription(long_text);
    QCOMPARE(description.length(), DESCRIPTION_LENGTH + 1);
    QVERIFY(description.endsWith(QStringLiteral("…")));
}

void standardsitewriter_test::test_BlogRecords_paths()
{
    QCOMPARE(wellKnownPath("https://example.com"), ".well-known/site.standard.publication");
    QCOMPARE(wellKnownPath("https://example.com/"), ".well-known/site.standard.publication");
    QCOMPARE(wellKnownPath("https://ioriayane.relog.tech/test_blog"),
             ".well-known/site.standard.publication/test_blog");
    QCOMPARE(articleFilePath("https://ioriayane.relog.tech/test_blog", "/entries/abc"),
             "test_blog/entries/abc/index.html");
    QCOMPARE(articleFilePath("https://example.com", "/entries/abc/"), "entries/abc/index.html");

    QString did, collection, rkey;
    QVERIFY(splitAtUri("at://did:plc:blog/site.standard.publication/pub1", did, collection, rkey));
    QCOMPARE(did, "did:plc:blog");
    QCOMPARE(collection, PUBLICATION_COLLECTION);
    QCOMPARE(rkey, "pub1");
    QVERIFY(!splitAtUri("https://example.com/a/b", did, collection, rkey));
    QVERIFY(!splitAtUri("at://did:plc:blog/site.standard.publication", did, collection, rkey));
    QCOMPARE(makeAtUri("did:plc:blog", DOCUMENT_COLLECTION, "abc"),
             "at://did:plc:blog/site.standard.document/abc");
}

void standardsitewriter_test::test_BlogRecords_articleHtml()
{
    Entry entry;
    entry.title = "<Title>";
    entry.content = "First\nline\n\nSecond & last";
    entry.createdAt = parseDateTime("2026-12-01T00:00:00.000Z");
    const QString html =
            makeArticleHtml(entry, "at://did:plc:blog/site.standard.document/abc",
                            "at://did:plc:blog/site.standard.publication/pub1", "Test Blog");
    QVERIFY(html.contains("<link rel=\"site.standard.document\" "
                          "href=\"at://did:plc:blog/site.standard.document/abc\">"));
    QVERIFY(html.contains("<link rel=\"site.standard.publication\" "
                          "href=\"at://did:plc:blog/site.standard.publication/pub1\">"));
    QVERIFY(html.contains("<title>&lt;Title&gt;</title>"));
    QVERIFY(html.contains("<p>First<br>\nline</p>"));
    QVERIFY(html.contains("<p>Second &amp; last</p>"));
    QVERIFY(html.contains("2026-12-01T00:00:00.000Z"));
}

void standardsitewriter_test::test_SessionStore()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString store_dir = dir.filePath("config");
    SessionStore store(store_dir);

    QVERIFY(SessionStore::isValidAccountName("default"));
    QVERIFY(SessionStore::isValidAccountName("blog-1_a"));
    QVERIFY(!SessionStore::isValidAccountName(""));
    QVERIFY(!SessionStore::isValidAccountName("../blog"));
    QVERIFY(!SessionStore::isValidAccountName("a/b"));
    QVERIFY(!SessionStore::isValidAccountName(QString(65, QChar('a'))));

    Session session;
    QVERIFY(!store.load("blog", session));

    session.did = "did:plc:blog";
    session.handle = "blog.example.com";
    session.service = "https://pds.example.com";
    session.accessJwt = "access-token-value";
    session.refreshJwt = "refresh-token-value";
    QVERIFY(!store.save("../blog", session));
    QVERIFY(store.save("blog", session));
    QCOMPARE(store.filePath("blog"), QDir(store_dir).absoluteFilePath("session_blog.json"));

    // トークンは暗号化して保存する
    QFile file(store.filePath("blog"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray data = file.readAll();
    file.close();
    QVERIFY(!data.contains("access-token-value"));
    QVERIFY(!data.contains("refresh-token-value"));
    QVERIFY(data.contains("did:plc:blog"));
#ifndef Q_OS_WIN
    QCOMPARE(QFile::permissions(store.filePath("blog"))
                     & (QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ReadOther
                        | QFileDevice::WriteOther),
             QFileDevice::Permissions());
#endif

    Session loaded;
    QVERIFY(store.load("blog", loaded));
    QCOMPARE(loaded.did, session.did);
    QCOMPARE(loaded.handle, session.handle);
    QCOMPARE(loaded.service, session.service);
    QCOMPARE(loaded.accessJwt, session.accessJwt);
    QCOMPARE(loaded.refreshJwt, session.refreshJwt);

    // 上書きしても読める
    session.accessJwt = "access-token-value-2";
    QVERIFY(store.save("blog", session));
    QVERIFY(store.load("blog", loaded));
    QCOMPARE(loaded.accessJwt, "access-token-value-2");

    QVERIFY(store.remove("blog"));
    QVERIFY(!QFile::exists(store.filePath("blog")));
    QVERIFY(store.remove("blog"));
    QVERIFY(!store.load("blog", loaded));
}

void standardsitewriter_test::test_BlogClient_isTokenExpired()
{
    const QDateTime now = QDateTime::fromSecsSinceEpoch(1800000000, QTimeZone::UTC);
    QVERIFY(!BlogClient::isTokenExpired(makeJwt(1800000000 + 120), now, 60));
    QVERIFY(BlogClient::isTokenExpired(makeJwt(1800000000 + 60), now, 60));
    QVERIFY(BlogClient::isTokenExpired(makeJwt(1800000000 - 1), now, 0));
    QVERIFY(BlogClient::isTokenExpired("invalid", now, 0));
    QVERIFY(BlogClient::isTokenExpired("a.b.c", now, 0));
}

void standardsitewriter_test::test_BlogClient_pdsFromDidDoc()
{
    const QJsonObject did_doc =
            QJsonDocument::fromJson(
                    "{\"id\":\"did:plc:blog\",\"service\":["
                    "{\"id\":\"#atproto_labeler\",\"type\":\"AtprotoLabeler\","
                    "\"serviceEndpoint\":\"https://labeler.example.com\"},"
                    "{\"id\":\"#atproto_pds\",\"type\":\"AtprotoPersonalDataServer\","
                    "\"serviceEndpoint\":\"https://pds.example.com\"}]}")
                    .object();
    QCOMPARE(BlogClient::pdsFromDidDoc(did_doc), "https://pds.example.com");
    QCOMPARE(BlogClient::pdsFromDidDoc(QJsonObject()), QString());
}

void standardsitewriter_test::test_BlogClient_login()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    SessionStore store(dir.path());

    const QString access = makeJwt(QDateTime::currentSecsSinceEpoch() + 3600);
    const QString refresh = makeJwt(QDateTime::currentSecsSinceEpoch() + 86400);
    m_postReplies.insert(
            "/xrpc/com.atproto.server.createSession",
            QString("{\"accessJwt\":\"%1\",\"refreshJwt\":\"%2\",\"handle\":\"blog.example.com\","
                    "\"did\":\"did:plc:blog\",\"didDoc\":{\"id\":\"did:plc:blog\",\"service\":["
                    "{\"id\":\"#atproto_pds\",\"type\":\"AtprotoPersonalDataServer\","
                    "\"serviceEndpoint\":\"%3\"}]}}")
                    .arg(access, refresh, m_service + "/repo/blog"));

    BlogClient client(store, "blog");
    QVERIFY(client.login(m_service + "/entryway", "blog.example.com", "app-pass-word"));
    QCOMPARE(m_postPaths.length(), 1);
    QVERIFY(m_postPaths.at(0).startsWith("/response/entryway/"));
    QCOMPARE(m_postJsons.at(0).value("identifier").toString(), "blog.example.com");
    QCOMPARE(m_postJsons.at(0).value("password").toString(), "app-pass-word");

    // PDSはDIDドキュメントのものを使う。パスワードは保存しない
    Session session;
    QVERIFY(store.load("blog", session));
    QCOMPARE(session.did, "did:plc:blog");
    QCOMPARE(session.handle, "blog.example.com");
    QCOMPARE(session.service, m_service + "/repo/blog");
    QCOMPARE(session.accessJwt, access);
    QCOMPARE(session.refreshJwt, refresh);
    QFile file(store.filePath("blog"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    QVERIFY(!file.readAll().contains("app-pass-word"));

    // 以降の通信は保存したセッションで行う
    QString output;
    QTextStream out(&output);
    BlogClient client2(store, "blog");
    BlogCommands commands(client2, out);
    QVERIFY(commands.listBlogs());
    QCOMPARE(m_getPaths.length(), 1);
    QVERIFY(m_getPaths.at(0).startsWith("/response/repo/blog/"));
    RecordItem record;
    QVERIFY(client2.getRecord("did:plc:blog", ENTRY_COLLECTION, "e1", record));
    QCOMPARE(record.value.value("title").toString(), "Entry <1>");
    QCOMPARE(m_getAuthorizations.at(1), "Bearer " + access);

    // ログインに失敗したらセッションを保存しない
    m_postReplies.remove("/xrpc/com.atproto.server.createSession");
    BlogClient client3(store, "other");
    QVERIFY(!client3.login(m_service + "/entryway", "blog.example.com", "app-pass-word"));
    QVERIFY(!QFile::exists(store.filePath("other")));
}

void standardsitewriter_test::test_BlogClient_refresh()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    SessionStore store(dir.path());
    Session session = makeSession("blog");
    session.accessJwt = makeJwt(QDateTime::currentSecsSinceEpoch() - 10);
    QVERIFY(store.save("blog", session));

    const QString access = makeJwt(QDateTime::currentSecsSinceEpoch() + 7200);
    const QString refresh = makeJwt(QDateTime::currentSecsSinceEpoch() + 172800);
    m_postReplies.insert("/xrpc/com.atproto.server.refreshSession",
                         QString("{\"accessJwt\":\"%1\",\"refreshJwt\":\"%2\","
                                 "\"handle\":\"blog.example.com\",\"did\":\"did:plc:blog\"}")
                                 .arg(access, refresh));

    // 期限の切れたアクセストークンは使う前に更新して保存する
    QString output;
    QTextStream out(&output);
    BlogClient client(store, "blog");
    BlogCommands commands(client, out);
    QVERIFY(commands.listBlogs());
    QCOMPARE(m_postPaths.length(), 1);
    QVERIFY(m_postPaths.at(0).endsWith("/repo/blog/xrpc/com.atproto.server.refreshSession"));
    QVERIFY(output.contains("pub1\tTest Blog\thttps://example.com/test_blog"));
    RecordItem record;
    QVERIFY(client.getRecord("did:plc:blog", ENTRY_COLLECTION, "e1", record));
    QCOMPARE(m_postPaths.length(), 1);
    QCOMPARE(m_getAuthorizations.length(), 2);
    QCOMPARE(m_getAuthorizations.at(1), "Bearer " + access);

    Session loaded;
    QVERIFY(store.load("blog", loaded));
    QCOMPARE(loaded.accessJwt, access);
    QCOMPARE(loaded.refreshJwt, refresh);

    // 更新に失敗したら再ログインを求める(セッションは変えない)
    session.accessJwt = makeJwt(QDateTime::currentSecsSinceEpoch() - 10);
    QVERIFY(store.save("blog", session));
    m_postReplies.remove("/xrpc/com.atproto.server.refreshSession");
    BlogClient client2(store, "blog");
    BlogCommands commands2(client2, out);
    QVERIFY(!commands2.listBlogs());
    QVERIFY(commands2.errorMessage().contains("Run login again"));
    QVERIFY(store.load("blog", loaded));
    QCOMPARE(loaded.refreshJwt, session.refreshJwt);
}

void standardsitewriter_test::test_BlogClient_expiredToken()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    SessionStore store(dir.path());
    QVERIFY(store.save("blog", makeSession("expired")));

    const QString access = makeJwt(QDateTime::currentSecsSinceEpoch() + 7200);
    m_postReplies.insert("/xrpc/com.atproto.server.refreshSession",
                         QString("{\"accessJwt\":\"%1\",\"refreshJwt\":\"%2\","
                                 "\"handle\":\"blog.example.com\",\"did\":\"did:plc:blog\"}")
                                 .arg(access, makeJwt(QDateTime::currentSecsSinceEpoch() + 1000)));

    // ExpiredTokenなら更新して1回だけ送り直す
    BlogClient client(store, "blog");
    RecordItem record;
    QVERIFY(!client.getRecord("did:plc:blog", ENTRY_COLLECTION, "e1", record));
    QCOMPARE(client.errorCode(), "ExpiredToken");
    QCOMPARE(m_postPaths.length(), 1);
    QVERIFY(m_postPaths.at(0).endsWith("/xrpc/com.atproto.server.refreshSession"));
    QCOMPARE(m_getPaths.length(), 2);
    QCOMPARE(m_getAuthorizations.at(1), "Bearer " + access);
}

void standardsitewriter_test::test_BlogCommands_createEntries()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    SessionStore store(dir.path());
    QVERIFY(store.save("blog", makeSession("blog")));

    QString output;
    QTextStream out(&output);
    BlogClient client(store, "blog");
    BlogCommands commands(client, out);

    EntryOptions options;
    options.title = "Test";
    options.content = "Hello **world**";
    options.hasContent = true;
    options.tags = QStringList() << "tag1";
    options.publishedAt = "2026-12-01T00:00:00Z";
    options.count = 2;
    QVERIFY2(commands.createEntries(options), qPrintable(commands.errorMessage()));

    QCOMPARE(m_postPaths.length(), 2);
    QString prev_rkey;
    for (int i = 0; i < 2; i++) {
        QVERIFY(m_postPaths.at(i).endsWith("/repo/blog/xrpc/com.atproto.repo.applyWrites"));
        QCOMPARE(m_postJsons.at(i).value("repo").toString(), "did:plc:blog");
        QCOMPARE(m_postJsons.at(i).value("validate").toBool(true), false);
        const QList<QJsonObject> writes = writesOf(i);
        QCOMPARE(writes.length(), 2);
        // entryとdocumentを同じrkeyで1回に書く
        QCOMPARE(writes.at(0).value("$type").toString(), "com.atproto.repo.applyWrites#create");
        QCOMPARE(writes.at(0).value("collection").toString(), ENTRY_COLLECTION);
        QCOMPARE(writes.at(1).value("$type").toString(), "com.atproto.repo.applyWrites#create");
        QCOMPARE(writes.at(1).value("collection").toString(), DOCUMENT_COLLECTION);
        const QString rkey = writes.at(0).value("rkey").toString();
        QCOMPARE(writes.at(1).value("rkey").toString(), rkey);
        QVERIFY(!rkey.isEmpty());
        QVERIFY(rkey != prev_rkey);
        prev_rkey = rkey;

        const QJsonObject entry = writes.at(0).value("value").toObject();
        QCOMPARE(entry.value("publication").toString(),
                 "at://did:plc:blog/site.standard.publication/pub1");
        QCOMPARE(entry.value("title").toString(), QString("Test (%1/2)").arg(i + 1));
        QCOMPARE(entry.value("path").toString(), "/entries/" + rkey);
        QCOMPARE(entry.value("status").toString(), "published");
        QCOMPARE(entry.value("content").toString(), "Hello **world**");
        // 最後の記事が指定した日時になる
        QCOMPARE(entry.value("publishedAt").toString(),
                 i == 0 ? "2026-11-30T23:59:59.000Z" : "2026-12-01T00:00:00.000Z");

        const QJsonObject document = writes.at(1).value("value").toObject();
        QCOMPARE(document.value("$type").toString(), DOCUMENT_COLLECTION);
        QCOMPARE(document.value("site").toString(),
                 "at://did:plc:blog/site.standard.publication/pub1");
        QCOMPARE(document.value("path").toString(), "/entries/" + rkey);
        QCOMPARE(document.value("textContent").toString(), "Hello world");
        QCOMPARE(document.value("publishedAt").toString(), entry.value("publishedAt").toString());
        QCOMPARE(document.value("tags").toArray().first().toString(), "tag1");
    }
    QVERIFY(output.contains("Created entry: " + prev_rkey));

    // 不正な指定は書き込まない
    m_postPaths.clear();
    options.publishedAt = "tomorrow";
    QVERIFY(!commands.createEntries(options));
    options.publishedAt.clear();
    options.path = "../escape";
    QVERIFY(!commands.createEntries(options));
    options.path.clear();
    options.count = 0;
    QVERIFY(!commands.createEntries(options));
    QCOMPARE(m_postPaths.length(), 0);
}

void standardsitewriter_test::test_BlogCommands_createEntries_draft()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    SessionStore store(dir.path());
    QVERIFY(store.save("blog", makeSession("blog")));

    QString output;
    QTextStream out(&output);
    BlogClient client(store, "blog");
    BlogCommands commands(client, out);

    // 下書きはentryだけ
    EntryOptions options;
    options.title = "Draft";
    options.draft = true;
    options.path = "/drafts/a";
    QVERIFY2(commands.createEntries(options), qPrintable(commands.errorMessage()));
    QCOMPARE(m_postPaths.length(), 1);
    const QList<QJsonObject> writes = writesOf(0);
    QCOMPARE(writes.length(), 1);
    QCOMPARE(writes.at(0).value("collection").toString(), ENTRY_COLLECTION);
    const QJsonObject entry = writes.at(0).value("value").toObject();
    QCOMPARE(entry.value("status").toString(), "draft");
    QCOMPARE(entry.value("path").toString(), "/drafts/a");
    QVERIFY(!entry.contains("publishedAt"));
    QVERIFY(entry.value("content").toString().contains("standardsitewriter"));

    options.documentOnly = true;
    QVERIFY(!commands.createEntries(options));
    QCOMPARE(m_postPaths.length(), 1);
}

void standardsitewriter_test::test_BlogCommands_createEntries_documentOnly()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    SessionStore store(dir.path());
    QVERIFY(store.save("blog", makeSession("blog")));

    QString output;
    QTextStream out(&output);
    BlogClient client(store, "blog");
    BlogCommands commands(client, out);

    // siteがhttpsの単独の記事(publicationを調べない)
    EntryOptions options;
    options.title = "Standalone";
    options.documentOnly = true;
    options.site = "https://example.com";
    options.withoutTextContent = true;
    QVERIFY2(commands.createEntries(options), qPrintable(commands.errorMessage()));
    QVERIFY(!m_getPaths.join(",").contains("listRecords"));
    QCOMPARE(m_postPaths.length(), 1);
    const QList<QJsonObject> writes = writesOf(0);
    QCOMPARE(writes.length(), 1);
    QCOMPARE(writes.at(0).value("collection").toString(), DOCUMENT_COLLECTION);
    const QJsonObject document = writes.at(0).value("value").toObject();
    QCOMPARE(document.value("site").toString(), "https://example.com");
    QVERIFY(!document.contains("textContent"));
    QVERIFY(output.contains("Created document: "));

    // 他人のpublicationを名乗る記事
    m_postJsons.clear();
    options.documentOnly = false;
    options.withoutTextContent = false;
    options.site = "at://did:plc:other/site.standard.publication/other";
    QVERIFY2(commands.createEntries(options), qPrintable(commands.errorMessage()));
    const QList<QJsonObject> writes2 = writesOf(0);
    QCOMPARE(writes2.length(), 2);
    QCOMPARE(writes2.at(0).value("value").toObject().value("publication").toString(),
             "at://did:plc:blog/site.standard.publication/pub1");
    QCOMPARE(writes2.at(1).value("value").toObject().value("site").toString(), options.site);
}

void standardsitewriter_test::test_BlogCommands_updateEntry()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    SessionStore store(dir.path());
    QVERIFY(store.save("blog", makeSession("blog")));

    QString output;
    QTextStream out(&output);
    BlogClient client(store, "blog");
    BlogCommands commands(client, out);

    EntryOptions options;
    options.title = "Updated";
    options.updatedAt = "2026-12-10T00:00:00Z";
    QVERIFY2(commands.updateEntry("e1", options), qPrintable(commands.errorMessage()));
    QCOMPARE(m_postPaths.length(), 1);
    const QList<QJsonObject> writes = writesOf(0);
    QCOMPARE(writes.length(), 2);
    QCOMPARE(writes.at(0).value("$type").toString(), "com.atproto.repo.applyWrites#update");
    QCOMPARE(writes.at(0).value("collection").toString(), ENTRY_COLLECTION);
    QCOMPARE(writes.at(1).value("$type").toString(), "com.atproto.repo.applyWrites#update");
    QCOMPARE(writes.at(1).value("collection").toString(), DOCUMENT_COLLECTION);
    const QJsonObject entry = writes.at(0).value("value").toObject();
    QCOMPARE(entry.value("title").toString(), "Updated");
    QCOMPARE(entry.value("content").toString(), "Body");
    QCOMPARE(entry.value("tags").toArray().first().toString(), "a");
    QCOMPARE(entry.value("updatedAt").toString(), "2026-12-10T00:00:00.000Z");
    QCOMPARE(entry.value("publishedAt").toString(), "2026-12-01T01:00:00.000Z");
    const QJsonObject document = writes.at(1).value("value").toObject();
    QCOMPARE(document.value("title").toString(), "Updated");
    QCOMPARE(document.value("updatedAt").toString(), "2026-12-10T00:00:00.000Z");

    // 公開済み(documentがある)ならpublishできない
    QVERIFY(!commands.publishEntry("e1", EntryOptions()));
    QVERIFY(commands.errorMessage().contains("already published"));
    QCOMPARE(m_postPaths.length(), 1);
}

void standardsitewriter_test::test_BlogCommands_deleteEntry()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    SessionStore store(dir.path());
    QVERIFY(store.save("blog", makeSession("blog")));
    QVERIFY(store.save("notfound", makeSession("notfound")));

    QString output;
    QTextStream out(&output);
    {
        BlogClient client(store, "blog");
        BlogCommands commands(client, out);
        QVERIFY2(commands.deleteEntry("e1"), qPrintable(commands.errorMessage()));
        QCOMPARE(m_postPaths.length(), 1);
        const QList<QJsonObject> writes = writesOf(0);
        QCOMPARE(writes.length(), 2);
        QCOMPARE(writes.at(0).value("$type").toString(), "com.atproto.repo.applyWrites#delete");
        QCOMPARE(writes.at(0).value("collection").toString(), ENTRY_COLLECTION);
        QCOMPARE(writes.at(0).value("rkey").toString(), "e1");
        QCOMPARE(writes.at(1).value("collection").toString(), DOCUMENT_COLLECTION);
        QCOMPARE(writes.at(1).value("rkey").toString(), "e1");
    }
    {
        // どちらもなければ書き込まない
        BlogClient client(store, "notfound");
        BlogCommands commands(client, out);
        QVERIFY(!commands.deleteEntry("e1"));
        QVERIFY(commands.errorMessage().contains("not found"));
        QCOMPARE(m_postPaths.length(), 1);
    }
}

void standardsitewriter_test::test_BlogCommands_subscribe()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    SessionStore store(dir.path());
    QVERIFY(store.save("blog", makeSession("blog")));

    QString output;
    QTextStream out(&output);
    BlogClient client(store, "blog");
    BlogCommands commands(client, out);

    QVERIFY(!commands.subscribe("https://example.com"));
    QVERIFY(!commands.subscribe("at://did:plc:other/site.standard.document/a"));

    // 購読済みなら書き込まない
    QVERIFY(commands.subscribe("at://did:plc:other/site.standard.publication/subscribed"));
    QCOMPARE(m_postPaths.length(), 0);

    QVERIFY(commands.subscribe("at://did:plc:other/site.standard.publication/new"));
    QCOMPARE(m_postPaths.length(), 1);
    QList<QJsonObject> writes = writesOf(0);
    QCOMPARE(writes.length(), 1);
    QCOMPARE(writes.at(0).value("collection").toString(), SUBSCRIPTION_COLLECTION);
    QCOMPARE(writes.at(0).value("value").toObject().value("publication").toString(),
             "at://did:plc:other/site.standard.publication/new");

    QVERIFY(!commands.unsubscribe("at://did:plc:other/site.standard.publication/new"));
    QVERIFY(commands.unsubscribe("at://did:plc:other/site.standard.publication/subscribed"));
    QCOMPARE(m_postPaths.length(), 2);
    writes = writesOf(1);
    QCOMPARE(writes.length(), 1);
    QCOMPARE(writes.at(0).value("$type").toString(), "com.atproto.repo.applyWrites#delete");
    QCOMPARE(writes.at(0).value("rkey").toString(), "s1");
}

void standardsitewriter_test::test_BlogCommands_clean()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    SessionStore store(dir.path());
    QVERIFY(store.save("blog", makeSession("blog")));

    QString output;
    QTextStream out(&output);
    BlogClient client(store, "blog");
    BlogCommands commands(client, out);

    // 全ページのentryと、テスト用ブログのdocumentを削除する
    QVERIFY2(commands.clean(false), qPrintable(commands.errorMessage()));
    QCOMPARE(m_postPaths.length(), 1);
    QStringList deleted;
    for (const auto &write : writesOf(0)) {
        QCOMPARE(write.value("$type").toString(), "com.atproto.repo.applyWrites#delete");
        deleted.append(write.value("collection").toString() + "/" + write.value("rkey").toString());
    }
    QCOMPARE(deleted,
             QStringList() << ENTRY_COLLECTION + "/e1" << ENTRY_COLLECTION + "/e2"
                           << DOCUMENT_COLLECTION + "/e1" << DOCUMENT_COLLECTION + "/x1");

    QVERIFY2(commands.clean(true), qPrintable(commands.errorMessage()));
    QCOMPARE(m_postPaths.length(), 2);
    deleted.clear();
    for (const auto &write : writesOf(1)) {
        deleted.append(write.value("collection").toString() + "/" + write.value("rkey").toString());
    }
    QCOMPARE(deleted,
             QStringList() << ENTRY_COLLECTION + "/e1" << ENTRY_COLLECTION + "/e2"
                           << DOCUMENT_COLLECTION + "/e1" << DOCUMENT_COLLECTION + "/x1"
                           << DOCUMENT_COLLECTION + "/y1");
}

void standardsitewriter_test::test_BlogCommands_export()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    SessionStore store(dir.filePath("config"));
    QVERIFY(store.save("blog", makeSession("blog")));

    QString output;
    QTextStream out(&output);
    BlogClient client(store, "blog");
    BlogCommands commands(client, out);

    const QString out_dir = dir.filePath("out");
    QVERIFY2(commands.exportFiles(out_dir, QString()), qPrintable(commands.errorMessage()));
    QCOMPARE(m_postPaths.length(), 0);

    QFile well_known(out_dir + "/.well-known/site.standard.publication/test_blog");
    QVERIFY(well_known.open(QIODevice::ReadOnly));
    QCOMPARE(well_known.readAll(), QByteArray("at://did:plc:blog/site.standard.publication/pub1"));

    QFile article(out_dir + "/test_blog/entries/e1/index.html");
    QVERIFY(article.open(QIODevice::ReadOnly));
    const QString html = QString::fromUtf8(article.readAll());
    QVERIFY(html.contains("href=\"at://did:plc:blog/site.standard.document/e1\""));
    QVERIFY(html.contains("<h1>Entry &lt;1&gt;</h1>"));
    QVERIFY(html.contains("<p>First paragraph.</p>"));
    QVERIFY(html.contains("<p>Test Blog</p>"));
    // 下書きは書き出さない
    QVERIFY(!QFile::exists(out_dir + "/test_blog/entries/e2/index.html"));

    QVERIFY(!commands.exportFiles(QString(), QString()));
}

QTEST_MAIN(standardsitewriter_test)

#include "tst_standardsitewriter_test.moc"
