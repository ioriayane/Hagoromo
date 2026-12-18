#include <QtTest>
#include <QCoreApplication>
#include <QDebug>

#include <QHttpServer>
#include <QTcpServer>

#include "webserver.h"
#include "http/httpaccessmanager.h"

class http_test : public QObject
{
    Q_OBJECT

public:
    http_test();
    ~http_test();

private slots:
    void initTestCase();
    void cleanupTestCase();
    void test_get();
    void test_get_redirect();
    void test_post();
    void test_HttpReply();

private:
    WebServer m_mockServer;
    quint16 m_listenPort;
    QString m_service;
    // 受信したPOSTのヘッダー(小文字の名前と値)
    QList<QPair<QByteArray, QByteArray>> m_postHeaders;
};

http_test::http_test()
{
    QCoreApplication::setOrganizationName(QStringLiteral("relog"));
    QCoreApplication::setApplicationName(QStringLiteral("Hagoromo_unittest"));

    m_listenPort = m_mockServer.listen(QHostAddress::LocalHost, 0);
    m_service = QString("http://127.0.0.1:%1/response").arg(m_listenPort);

    connect(&m_mockServer, &WebServer::receivedPost,
            [=](const QHttpServerRequest &request, bool &result, QString &json) {
                qDebug() << "receive POST" << request.url().path();
                m_postHeaders.clear();
                for (const auto &header : request.headers().toListOfPairs()) {
                    m_postHeaders.append(qMakePair(header.first.toLower(), header.second));
                }
                QByteArray data;
                if (request.url().path() == "/response/xrpc/com.atproto.repo.uploadBlob") {
                    for (const auto &header : request.headers().toListOfPairs()) {
                        QString value = header.second;
                        QString key = header.first;
                        qDebug().noquote() << "  header:" << key << value;
                        if (key == "PostFile") {
                            QVERIFY(QFile::exists(value));
                            QVERIFY(WebServer::readFile(value, data));
                            QCOMPARE(request.body().size(), data.size());
                            QCOMPARE(request.body(), data);
                            break;
                        }
                    }
                }
                data.clear();
                if (WebServer::readFile(WebServer::convertResoucePath(request.url()), data)) {
                    json = QString::fromUtf8(data);
                    result = true;
                } else {
                    json = "{}";
                    result = false;
                }
            });
}

http_test::~http_test() { }

void http_test::initTestCase() { }

void http_test::cleanupTestCase() { }

void http_test::test_get()
{
    HttpAccessManager *manager = new HttpAccessManager(QCoreApplication::instance());
    QUrl url;
    QUrlQuery url_query;
    QNetworkRequest request(m_service);
    QByteArray expect_data;

    {
        url.setUrl(m_service + "/xrpc/app.bsky.feed.getTimeline");
        url_query.clear();
        url_query.addQueryItem("actor", "ioriayane.relog.tech");
        url_query.addQueryItem("hoge", "AcDe Fg");
        url.setQuery(url_query);
        request.setUrl(url);
        request.setRawHeader(QByteArray("Authorization"),
                             QByteArray("Bearer ACCOUNT_ioriayane.relog.tech_TOKEN"));

        QSignalSpy spy(manager, SIGNAL(finished(HttpReply *)));
        HttpReply *reply = manager->get(request);
        spy.wait();
        QCOMPARE(spy.count(), 1);
        QList<QVariant> arguments = spy.takeFirst();
        QVERIFY(arguments.at(0).canConvert<HttpReply *>());
        QCOMPARE(arguments.at(0).value<HttpReply *>()->error(), HttpReply::Success);

        QCOMPARE(reply->error(), HttpReply::Success);
        QVERIFY(WebServer::readFile(":/response/xrpc/app.bsky.feed.getTimeline", expect_data));
        QCOMPARE(reply->readAll().size(), expect_data.size());
        QCOMPARE(reply->readAll(), expect_data);
        QCOMPARE(reply->rawHeader("Content-Length").toInt(), expect_data.size());
        QCOMPARE(reply->rawHeader("Content-Type"), "application/json");

        reply->deleteLater();
    }

    {
        url.setUrl(m_service + "/xrpc/app.bsky.actor.getPreferences");
        url_query.clear();
        url_query.addQueryItem("actor", "ioriayane2.bsky.social");
        url.setQuery(url_query);
        request.setUrl(url);
        request.setRawHeader(QByteArray("Authorization"),
                             QByteArray("Bearer ACCOUNT_ioriayane2.bsky.socialh_TOKEN"));

        HttpReply *reply = manager->get(request);
        QSignalSpy spy(reply, SIGNAL(finished()));
        spy.wait();
        QCOMPARE(spy.count(), 1);

        QCOMPARE(reply->error(), HttpReply::Success);
        QVERIFY(WebServer::readFile(":/response/xrpc/app.bsky.actor.getPreferences", expect_data));
        QCOMPARE(reply->readAll().size(), expect_data.size());
        QCOMPARE(reply->readAll(), expect_data);
        QCOMPARE(reply->rawHeader("Content-Length").toInt(), expect_data.size());
        QCOMPARE(reply->rawHeader("Content-Type"), "application/json");
    }

    {
        url.setUrl(m_service + "/xrpc/app.bsky.unknown");
        url_query.clear();
        url_query.addQueryItem("actor", "ioriayane2.bsky.social");
        url.setQuery(url_query);
        request.setUrl(url);
        request.setRawHeader(QByteArray("Authorization"),
                             QByteArray("Bearer ACCOUNT_ioriayane2.bsky.socialh_TOKEN"));

        HttpReply *reply = manager->get(request);
        QSignalSpy spy(reply, SIGNAL(finished()));
        spy.wait();
        QCOMPARE(spy.count(), 1);

        QCOMPARE_NE(reply->error(), HttpReply::Success);
        QCOMPARE(reply->readAll().size(), 0);
        QCOMPARE(reply->rawHeader("Content-Length").toInt(), 0);
        QCOMPARE(reply->rawHeader("Content-Type"), "application/x-empty");
    }

    {
        url.setUrl(m_service + "/xrpc/app.bsky.unknown");
        url_query.clear();
        url_query.addQueryItem("actor", "ioriayane2.bsky.social");
        url.setQuery(url_query);
        request.setUrl(url);
        request.setRawHeader(QByteArray("Authorization"),
                             QByteArray("Bearer ACCOUNT_ioriayane2.bsky.socialh_TOKEN"));

        HttpReply *reply = manager->get(request);
        QSignalSpy spy(reply, SIGNAL(finished()));
        spy.wait();
        QCOMPARE(spy.count(), 1);

        QCOMPARE_NE(reply->error(), HttpReply::Success);
        QCOMPARE(reply->readAll().size(), 0);
        QCOMPARE(reply->rawHeader("Content-Length").toInt(), 0);
        QCOMPARE(reply->rawHeader("Content-Type"), "application/x-empty");
    }

    {
        url.setUrl(m_service + "/xrpc/app.bsky.unknown");
        url_query.clear();
        url_query.addQueryItem("actor", "ioriayane2.bsky.social");
        url.setQuery(url_query);
        request.setUrl(url);
        request.setRawHeader(QByteArray("Authorization"),
                             QByteArray("Bearer ACCOUNT_ioriayane2.bsky.socialh_TOKEN"));

        HttpReply *reply = manager->get(request);
        QSignalSpy spy(reply, SIGNAL(finished()));
        spy.wait();
        QCOMPARE(spy.count(), 1);

        QCOMPARE_NE(reply->error(), HttpReply::Success);
        QCOMPARE(reply->readAll().size(), 0);
        QCOMPARE(reply->rawHeader("Content-Length").toInt(), 0);
        QCOMPARE(reply->rawHeader("Content-Type"), "application/x-empty");
    }

    {
        url.setUrl(m_service + "/xrpc/app.bsky.unknown");
        url_query.clear();
        url_query.addQueryItem("actor", "ioriayane2.bsky.social");
        url.setQuery(url_query);
        request.setUrl(url);
        request.setRawHeader(QByteArray("Authorization"),
                             QByteArray("Bearer ACCOUNT_ioriayane2.bsky.socialh_TOKEN"));

        HttpReply *reply = manager->get(request);
        QSignalSpy spy(reply, SIGNAL(finished()));
        spy.wait();
        QCOMPARE(spy.count(), 1);

        QCOMPARE_NE(reply->error(), HttpReply::Success);
        QCOMPARE(reply->readAll().size(), 0);
        QCOMPARE(reply->rawHeader("Content-Length").toInt(), 0);
        QCOMPARE(reply->rawHeader("Content-Type"), "application/x-empty");
    }

    {
        url.setUrl(m_service + "/xrpc/app.bsky.unknown");
        url_query.clear();
        url_query.addQueryItem("actor", "ioriayane2.bsky.social");
        url.setQuery(url_query);
        request.setUrl(url);
        request.setRawHeader(QByteArray("Authorization"),
                             QByteArray("Bearer ACCOUNT_ioriayane2.bsky.socialh_TOKEN"));

        HttpReply *reply = manager->get(request);
        QSignalSpy spy(reply, SIGNAL(finished()));
        spy.wait();
        QCOMPARE(spy.count(), 1);

        QCOMPARE_NE(reply->error(), HttpReply::Success);
        QCOMPARE(reply->readAll().size(), 0);
        QCOMPARE(reply->rawHeader("Content-Length").toInt(), 0);
        QCOMPARE(reply->rawHeader("Content-Type"), "application/x-empty");
    }

    {
        url.setUrl(m_service + "/xrpc/app.bsky.unknown");
        url_query.clear();
        url_query.addQueryItem("actor", "ioriayane2.bsky.social");
        url.setQuery(url_query);
        request.setUrl(url);
        request.setRawHeader(QByteArray("Authorization"),
                             QByteArray("Bearer ACCOUNT_ioriayane2.bsky.socialh_TOKEN"));

        HttpReply *reply = manager->get(request);
        QSignalSpy spy(reply, SIGNAL(finished()));
        spy.wait();
        QCOMPARE(spy.count(), 1);

        QCOMPARE_NE(reply->error(), HttpReply::Success);
        QCOMPARE(reply->readAll().size(), 0);
        QCOMPARE(reply->rawHeader("Content-Length").toInt(), 0);
        QCOMPARE(reply->rawHeader("Content-Type"), "application/x-empty");
    }

    delete manager;
}

void http_test::test_get_redirect()
{
    // 2つのサーバーはポートが異なるので別のオリジン
    QHttpServer server_a;
    QHttpServer server_b;
    QTcpServer *tcp_a = new QTcpServer(&server_a);
    QTcpServer *tcp_b = new QTcpServer(&server_b);
    QVERIFY(tcp_a->listen(QHostAddress::LocalHost, 0));
    QVERIFY(tcp_b->listen(QHostAddress::LocalHost, 0));
    QVERIFY(server_a.bind(tcp_a));
    QVERIFY(server_b.bind(tcp_b));
    const QString origin_a = QString("http://127.0.0.1:%1").arg(tcp_a->serverPort());
    const QString origin_b = QString("http://127.0.0.1:%1").arg(tcp_b->serverPort());

    // 最終的な応答を返したサーバーが受け取った認証情報のヘッダー
    QStringList received;
    auto record = [&](const QString &name, const QHttpServerRequest &request) {
        QStringList credentials;
        for (const auto &header : request.headers().toListOfPairs()) {
            const QByteArray key = header.first.toLower();
            if (key == "authorization" || key == "dpop" || key == "cookie") {
                credentials.append(QString::fromLatin1(key));
            }
        }
        credentials.sort();
        received.append(name + ":" + credentials.join(","));
    };
    auto redirect = [](const QString &location) {
        QHttpServerResponse response(QHttpServerResponse::StatusCode::Found);
        QHttpHeaders headers;
        headers.append(QHttpHeaders::WellKnownHeader::Location, location);
        response.setHeaders(std::move(headers));
        return response;
    };

    server_a.route("/final", [&](const QHttpServerRequest &request) {
        record("a" + request.url().path() + "?" + request.url().query(QUrl::FullyEncoded), request);
        return QHttpServerResponse("application/json", QByteArray("{\"server\":\"a\"}"));
    });
    server_a.route("/same", [&]() { return redirect("/final?x=1&y=a%20b"); });
    server_a.route("/encoded", [&]() { return redirect("/final?z=1&a%26b=2&c=d%2Be+f%3Dg&flag"); });
    server_a.route("/cross", [&]() { return redirect(origin_b + "/final"); });
    server_a.route("/cross_back", [&]() { return redirect(origin_b + "/back"); });
    server_a.route("/loop", [&]() { return redirect("/loop"); });
    server_a.route("/scheme", [&]() { return redirect("ftp://127.0.0.1/file"); });
    server_b.route("/final", [&](const QHttpServerRequest &request) {
        record("b" + request.url().path(), request);
        return QHttpServerResponse("application/json", QByteArray("{\"server\":\"b\"}"));
    });
    server_b.route("/back", [&]() { return redirect(origin_a + "/final"); });

    HttpAccessManager *manager = new HttpAccessManager(QCoreApplication::instance());
    auto get = [&](const QString &path) {
        QNetworkRequest request(QUrl(origin_a + path));
        request.setRawHeader(QByteArray("Authorization"), QByteArray("DPoP ACCESS_TOKEN"));
        request.setRawHeader(QByteArray("DPoP"), QByteArray("DPOP_PROOF"));
        request.setRawHeader(QByteArray("Cookie"), QByteArray("session=SESSION"));
        HttpReply *reply = manager->get(request);
        QSignalSpy spy(reply, SIGNAL(finished()));
        spy.wait();
        return reply;
    };

    // 同じオリジンへのリダイレクトは認証情報を送る(クエリも引き継ぐ)
    {
        received.clear();
        HttpReply *reply = get("/same");
        QCOMPARE(reply->error(), HttpReply::Success);
        QCOMPARE(reply->readAll(), QByteArray("{\"server\":\"a\"}"));
        QCOMPARE(received, QStringList() << "a/final?x=1&y=a%20b:authorization,cookie,dpop");
        reply->deleteLater();
    }
    // リダイレクト先のクエリは名前のエスケープや順序、値のない項目も含めてそのまま使う
    {
        received.clear();
        HttpReply *reply = get("/encoded");
        QCOMPARE(reply->error(), HttpReply::Success);
        QCOMPARE(received,
                 QStringList()
                         << "a/final?z=1&a%26b=2&c=d%2Be+f%3Dg&flag:authorization,cookie,dpop");
        reply->deleteLater();
    }
    // 別のオリジンへのリダイレクトは認証情報を送らない
    {
        received.clear();
        HttpReply *reply = get("/cross");
        QCOMPARE(reply->error(), HttpReply::Success);
        QCOMPARE(reply->readAll(), QByteArray("{\"server\":\"b\"}"));
        QCOMPARE(received, QStringList() << "b/final:");
        reply->deleteLater();
    }
    // 一度別のオリジンを経由したら、元のオリジンに戻っても認証情報を送らない
    {
        received.clear();
        HttpReply *reply = get("/cross_back");
        QCOMPARE(reply->error(), HttpReply::Success);
        QCOMPARE(reply->readAll(), QByteArray("{\"server\":\"a\"}"));
        QCOMPARE(received, QStringList() << "a/final?:");
        reply->deleteLater();
    }
    // リダイレクトの回数に上限がある
    {
        HttpReply *reply = get("/loop");
        QCOMPARE(reply->error(), HttpReply::ExceedRedirectCount);
        reply->deleteLater();
    }
    // http/https以外へのリダイレクトは追わない
    {
        HttpReply *reply = get("/scheme");
        QCOMPARE(reply->error(), HttpReply::Unknown);
        QCOMPARE(reply->statusCode(), 302);
        reply->deleteLater();
    }
}

void http_test::test_post()
{
    HttpAccessManager manager;
    // 同じ名前のヘッダーを重複して送らない(PDSは値を連結して判定する)
    const auto headerValues = [&](const QByteArray &name) {
        QList<QByteArray> values;
        for (const auto &header : std::as_const(m_postHeaders)) {
            if (header.first == name)
                values.append(header.second);
        }
        return values;
    };
    QNetworkRequest request(m_service + "/xrpc/com.atproto.repo.createRecord");
    QByteArray expect_data;

    {
        QByteArray actual_data = QString("{\"create\": \"record\"}").toUtf8();
        request.setUrl(m_service + "/xrpc/com.atproto.repo.createRecord");
        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        request.setHeader(QNetworkRequest::ContentLengthHeader, actual_data.size());
        HttpReply *reply = manager.post(request, actual_data);
        QSignalSpy spy(reply, SIGNAL(finished()));
        spy.wait();
        QCOMPARE(spy.count(), 1);

        QCOMPARE(reply->error(), HttpReply::Success);
        QVERIFY(WebServer::readFile(":/response/xrpc/com.atproto.repo.createRecord", expect_data));
        QCOMPARE(reply->readAll().size(), expect_data.size());
        QCOMPARE(reply->readAll(), expect_data);
        QCOMPARE(reply->rawHeader("Content-Length").toInt(), expect_data.size());
        QCOMPARE(reply->rawHeader("Content-Type"), "application/json");
        QCOMPARE(headerValues("content-type"), QList<QByteArray>() << "application/json");
        QCOMPARE(headerValues("content-length"),
                 QList<QByteArray>() << QByteArray::number(actual_data.size()));
    }

    {
        QString data_path = ":/data/images/file01.png";
        QByteArray data;
        QMimeDatabase mime;

        QVERIFY(WebServer::readFile(data_path, data));
        request.setUrl(m_service + "/xrpc/com.atproto.repo.uploadBlob");
        request.setHeader(QNetworkRequest::ContentTypeHeader,
                          mime.mimeTypeForFile(data_path).name());
        request.setHeader(QNetworkRequest::ContentLengthHeader, data.size());
        request.setRawHeader("PostFile", data_path.toLocal8Bit());
        HttpReply *reply = manager.post(request, data);
        QSignalSpy spy(reply, SIGNAL(finished()));
        spy.wait(10 * 1000);
        QCOMPARE(spy.count(), 1);

        QCOMPARE(reply->error(), HttpReply::Success);
        QVERIFY(WebServer::readFile(":/response/xrpc/com.atproto.repo.uploadBlob", expect_data));
        QCOMPARE(reply->readAll().size(), expect_data.size());
        QCOMPARE(reply->readAll(), expect_data);
        QCOMPARE(reply->rawHeader("Content-Length").toInt(), expect_data.size());
        QCOMPARE(reply->rawHeader("Content-Type"), "application/json");
        QCOMPARE(headerValues("content-type"), QList<QByteArray>() << "image/png");
        QCOMPARE(headerValues("content-length"),
                 QList<QByteArray>() << QByteArray::number(data.size()));
    }
}

void http_test::test_HttpReply()
{
    HttpReply reply;

    reply.setRawHeader("Accept", "*/*");
    reply.setRawHeader("Connection", "close");
    reply.setRawHeader("Content-Type", "image/png");
    reply.setRawHeader("Content-Length", "1234");

    QCOMPARE(reply.rawHeader("Accept"), "*/*");
    QCOMPARE(reply.rawHeader("Connection"), "close");
    QCOMPARE(reply.rawHeader("Content-Type"), "image/png");
    QCOMPARE(reply.rawHeader("Content-Length"), "1234");

    QCOMPARE(reply.rawHeader("accept"), "*/*");
    QCOMPARE(reply.rawHeader("connection"), "close");
    QCOMPARE(reply.rawHeader("content-type"), "image/png");
    QCOMPARE(reply.rawHeader("content-length"), "1234");

    reply.setRawHeader("accept", "application/json");
    reply.setRawHeader("connection", "open");
    reply.setRawHeader("content-type", "application/json");
    reply.setRawHeader("content-length", "4321");

    QCOMPARE(reply.rawHeaderPairs().at(0).first, "accept");
    QCOMPARE(reply.rawHeaderPairs().at(0).second, "application/json");
    QCOMPARE(reply.rawHeaderPairs().at(1).first, "connection");
    QCOMPARE(reply.rawHeaderPairs().at(1).second, "open");
    QCOMPARE(reply.rawHeaderPairs().at(2).first, "content-type");
    QCOMPARE(reply.rawHeaderPairs().at(2).second, "application/json");
    QCOMPARE(reply.rawHeaderPairs().at(3).first, "content-length");
    QCOMPARE(reply.rawHeaderPairs().at(3).second, "4321");
}

QTEST_MAIN(http_test)

#include "tst_http_test.moc"
