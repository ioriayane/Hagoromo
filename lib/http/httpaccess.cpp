#define CPPHTTPLIB_OPENSSL_SUPPORT
#include "httplib.h"

#include "httpaccess.h"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QUrl>
#include <QUrlQuery>

#define LOG_DATETIME QDateTime::currentDateTime().toString("yyyy/MM/dd hh:mm:ss.zzz")

namespace {

const int REDIRECT_MAX_COUNT = CPPHTTPLIB_REDIRECT_MAX_COUNT;

bool isRedirectStatus(int status)
{
    return status == 301 || status == 302 || status == 303 || status == 307 || status == 308;
}

bool isHttpScheme(const QUrl &url)
{
    const QString scheme = url.scheme().toLower();
    return scheme == QStringLiteral("http") || scheme == QStringLiteral("https");
}

int portOf(const QUrl &url)
{
    return url.port(url.scheme().toLower() == QStringLiteral("https") ? 443 : 80);
}

// スキーム・ホスト・ポートがすべて同じか
bool isSameOrigin(const QUrl &a, const QUrl &b)
{
    return a.scheme().toLower() == b.scheme().toLower() && a.host().toLower() == b.host().toLower()
            && portOf(a) == portOf(b);
}

std::string originOf(const QUrl &url)
{
    return url
            .adjusted(QUrl::RemoveUserInfo | QUrl::RemovePath | QUrl::RemoveQuery
                      | QUrl::RemoveFragment)
            .toString()
            .toStdString();
}

// リダイレクト先のパスとクエリ(エンコード済み)
// クエリをhttplib::Paramsに分解すると、名前のエスケープ(%26など)が失われたり
// 順序が変わったりしてリダイレクト先と異なるURLになるため、そのまま使う
std::string pathAndQueryOf(const QUrl &url)
{
    QByteArray path_and_query =
            url.toEncoded(QUrl::RemoveScheme | QUrl::RemoveAuthority | QUrl::RemoveFragment);
    if (path_and_query.isEmpty() || path_and_query.startsWith('?')) {
        path_and_query.prepend('/');
    }
    return path_and_query.toStdString();
}

// 別のオリジンに送ってはいけない認証情報のヘッダーを取り除く
// (httplib::Headersはキーの大文字小文字を区別しない)
void removeCredentialHeaders(httplib::Headers &headers)
{
    headers.erase("Authorization");
    headers.erase("DPoP");
    headers.erase("Cookie");
    headers.erase("Proxy-Authorization");
}

}

class HttpAccess::Private
{
public:
    Private(HttpAccess *parent);
    ~Private();

    bool process(HttpReply *reply);

    HttpReply::Error errorFrom(httplib::Error error);

private:
    void setupClient(httplib::Client &cli) const;

    HttpAccess *q;

#ifdef Q_OS_UNIX
    QString m_systemCertPath;
    QString searchSystemCertPath();
    QStringList unixCertFolders() const;
#endif
};

HttpAccess::Private::Private(HttpAccess *parent) : q(parent)
{
    qDebug().noquote() << LOG_DATETIME << "HttpAccess::Private(" << this << ") Private()";
#ifdef Q_OS_UNIX
    m_systemCertPath = searchSystemCertPath();
    if (m_systemCertPath.isEmpty()) {
        qCritical().noquote()
                << "Not found system cert file. Disable server crtificate verification.";
    } else {
        qDebug() << LOG_DATETIME << "  cert file:" << m_systemCertPath;
    }
#endif
}

HttpAccess::Private::~Private()
{
    qDebug().noquote() << LOG_DATETIME << "HttpAccess::Private(" << this << ") ~Private()";
}

bool HttpAccess::Private::process(HttpReply *reply)
{
    qDebug().noquote() << LOG_DATETIME << "HttpAccess::Private(" << this << ") process()";
    if (reply == nullptr)
        return false;

    QUrl uri = reply->request().url();
    httplib::Client cli(uri.toString(QUrl::RemovePath | QUrl::RemoveQuery).toStdString());
    setupClient(cli);

    qDebug().noquote() << LOG_DATETIME << "  uri"
                       << uri.toString(QUrl::RemovePath | QUrl::RemoveQuery);
    qDebug().noquote() << LOG_DATETIME << "  uri.path()" << uri.path();
    qDebug().noquote() << LOG_DATETIME << "  ContentType"
                       << reply->request().header(QNetworkRequest::ContentTypeHeader).toString();
    qDebug().noquote() << LOG_DATETIME << "  size()" << reply->sendData().size();

    httplib::Headers headers;
    for (const auto &header : reply->request().rawHeaderList()) {
        const QByteArray header_key = header.toLower();
        if (header_key == "authorization" || header_key == "dpop") {
            // トークンやDPoPのproofは出力しない(方式と長さだけ)
            const QByteArray value = reply->request().rawHeader(header);
            qDebug().noquote() << LOG_DATETIME << "  header:" << header
                               << (header_key == "authorization" ? value.split(' ').first()
                                                                 : QByteArray())
                               << "(" << value.size() << "bytes)";
        } else {
            qDebug().noquote() << LOG_DATETIME << "  header:" << header
                               << reply->request().rawHeader(header);
        }
        if (reply->operation() == HttpReply::PostOperation && header_key == "content-type") {
            // POSTではcli.Post()の引数で渡すので、重複して送らない
            // (PDSは重複した値を連結して判定し、InvalidRequestを返す)
            continue;
        }
        headers.emplace(header.toStdString(), reply->request().rawHeader(header).toStdString());
    }
    QUrlQuery url_query(reply->request().url());
    httplib::Params params;
    for (const auto &query : url_query.queryItems()) {
        qDebug().noquote() << LOG_DATETIME << "  query:" << query.first << query.second;
        params.emplace(query.first.toStdString(), query.second.toStdString());
    }
    httplib::Progress progress = [=](uint64_t len, uint64_t total) {
        qDebug().noquote() << LOG_DATETIME
                           << QString("%1 / %2 (%3%)")
                                      .arg(len)
                                      .arg(total)
                                      .arg(total > 0 ? (int)(len * 100 / total) : 0);
        emit reply->downloadProgress(len, total);
        return true;
    };

    bool result = false;
    httplib::Result res;

    if (reply->operation() == HttpReply::GetOperation) {
        // リダイレクトはhttplibに任せない
        // httplibは別のオリジンへのリダイレクトでも認証情報のヘッダーをそのまま送ってしまうため
        cli.set_follow_location(false);
        res = cli.Get(uri.path().toStdString(), params, headers, progress);

        QUrl current = uri;
        httplib::Headers current_headers = headers;
        int redirect_count = 0;
        while (res && isRedirectStatus(res->status) && res->has_header("Location")) {
            const QUrl next = current.resolved(QUrl::fromEncoded(
                    QByteArray::fromStdString(res->get_header_value("Location"))));
            if (!next.isValid() || !isHttpScheme(next) || next.host().isEmpty()) {
                // 追えないリダイレクトは応答をそのまま返す
                qDebug().noquote() << LOG_DATETIME << "  unsupported redirect location";
                break;
            }
            if (redirect_count >= REDIRECT_MAX_COUNT) {
                res = httplib::Result { nullptr, httplib::Error::ExceedRedirectCount };
                break;
            }
            redirect_count++;
            if (!isSameOrigin(current, next)) {
                // 別のオリジンには認証情報を送らない(一度外したら元のオリジンに戻っても送らない)
                removeCredentialHeaders(current_headers);
            }
            qDebug().noquote() << LOG_DATETIME << "  redirect(" << res->status << ") to"
                               << next.toString(QUrl::RemoveQuery | QUrl::RemoveUserInfo);
            current = next;

            httplib::Client redirect_cli(originOf(current));
            setupClient(redirect_cli);
            redirect_cli.set_follow_location(false);
            // エンコード済みのパスとクエリを再エンコードしない
            redirect_cli.set_url_encode(false);
            res = redirect_cli.Get(pathAndQueryOf(current), current_headers, progress);
        }
    } else if (reply->operation() == HttpReply::PostOperation) {
        res = cli.Post(
                uri.path().toStdString(), headers, reply->sendData().size(),
                [=](size_t offset, size_t length, httplib::DataSink &sink) {
                    length = 8192;
                    if (reply->sendData().length() < static_cast<int>(offset + length)) {
                        length = reply->sendData().length() - offset;
                    }
                    qDebug().noquote() << LOG_DATETIME << "  posting..." << offset << length << "="
                                       << (offset + length);
                    emit reply->uploadProgress(offset, reply->sendData().size());
                    if (length > 0) {
                        sink.write(reply->sendData().mid(offset, length).data(), length);
                    } else {
                        qDebug().noquote() << LOG_DATETIME << "  posting... done";
                        sink.done();
                    }
                    return true;
                },
                reply->request()
                        .header(QNetworkRequest::ContentTypeHeader)
                        .toString()
                        .toStdString());
    } else {
        res = httplib::Result { nullptr, httplib::Error::Unknown, std::move(headers) };
    }

    qDebug().noquote() << LOG_DATETIME << "response";
    if (res) {
        qDebug().noquote() << LOG_DATETIME << "  status" << res->status;
        for (const auto &header : res->headers) {
            qDebug().noquote() << LOG_DATETIME
                               << "  header:" << QString::fromStdString(header.first)
                               << QString::fromStdString(header.second);
            reply->setRawHeader(QByteArray::fromStdString(header.first),
                                QByteArray::fromStdString(header.second));
        }
        reply->setRecvData(QByteArray::fromStdString(res->body));
        reply->setStatusCode(res->status);
        if (res->status >= 200 && res->status <= 299) {
            reply->setError(HttpReply::Success);
            result = true;
        } else {
            reply->setError(HttpReply::Unknown);
        }
    } else {
        auto err = res.error();
        qDebug().noquote() << LOG_DATETIME
                           << "HTTP error: " << QString::fromStdString(httplib::to_string(err));
        reply->setError(errorFrom(err));
    }

    return result;
}

void HttpAccess::Private::setupClient(httplib::Client &cli) const
{
#ifdef Q_OS_UNIX
    if (m_systemCertPath.isEmpty()) {
        cli.enable_server_certificate_verification(false);
    } else {
        cli.set_ca_cert_path(m_systemCertPath.toStdString());
    }
#else
    Q_UNUSED(cli)
#endif
}

HttpReply::Error HttpAccess::Private::errorFrom(httplib::Error error)
{
    switch (error) {
    case httplib::Error::Success:
        return HttpReply::Error::Success;
    case httplib::Error::Connection:
        return HttpReply::Error::Connection;
    case httplib::Error::BindIPAddress:
        return HttpReply::Error::BindIPAddress;
    case httplib::Error::Read:
        return HttpReply::Error::Read;
    case httplib::Error::Write:
        return HttpReply::Error::Write;
    case httplib::Error::ExceedRedirectCount:
        return HttpReply::Error::ExceedRedirectCount;
    case httplib::Error::Canceled:
        return HttpReply::Error::Canceled;
    case httplib::Error::SSLConnection:
        return HttpReply::Error::SSLConnection;
    case httplib::Error::SSLLoadingCerts:
        return HttpReply::Error::SSLLoadingCerts;
    case httplib::Error::SSLServerVerification:
        return HttpReply::Error::SSLServerVerification;
    case httplib::Error::UnsupportedMultipartBoundaryChars:
        return HttpReply::Error::UnsupportedMultipartBoundaryChars;
    case httplib::Error::Compression:
        return HttpReply::Error::Compression;
    case httplib::Error::ConnectionTimeout:
        return HttpReply::Error::ConnectionTimeout;
    case httplib::Error::ProxyConnection:
        return HttpReply::Error::ProxyConnection;
    default:
        return HttpReply::Error::Unknown;
    }
}

#ifdef Q_OS_UNIX
QString HttpAccess::Private::searchSystemCertPath()
{
    QStringList folders = unixCertFolders();
    QStringList name_filters = QStringList() << "*.crt";
    QDir::Filters filters = QDir::Files;
    QDirIterator::IteratorFlags flags = QDirIterator::NoIteratorFlags;
    for (const auto &folder : folders) {
        QDirIterator it(folder, name_filters, filters, flags);
        while (it.hasNext()) {
            m_systemCertPath = it.next();
            return m_systemCertPath;
        }
    }
    return m_systemCertPath;
}

QStringList HttpAccess::Private::unixCertFolders() const
{
    return QStringList() << "/etc/ssl/certs/" // (K)ubuntu, OpenSUSE, Mandriva ...
                         << "/usr/lib/ssl/certs/" // Gentoo, Mandrake
                         << "/usr/share/ssl/" // Centos, Redhat, SuSE
                         << "/usr/local/ssl/" // Normal OpenSSL Tarball
                         << "/var/ssl/certs/" // AIX
                         << "/usr/local/ssl/certs/" // Solaris
                         << "/etc/openssl/certs/" // BlackBerry
                         << "/opt/openssl/certs/" // HP-UX
                         << "/etc/pki/tls/certs/" // Fedora, Mandriva
                         << "/usr/local/share/certs/" // FreeBSD's ca_root_nss
                         << "/etc/ssl/"; // OpenBSD
}
#endif

HttpAccess::HttpAccess(QObject *parent) : QObject { parent }, d(new Private(this))
{
    qDebug().noquote() << LOG_DATETIME << this << "HttpAccess()";
    connect(this, &QObject::destroyed, this, [this]() { delete d; });
}

HttpAccess::~HttpAccess()
{
    qDebug().noquote() << LOG_DATETIME << this << "~HttpAccess()";
}

void HttpAccess::process(HttpReply *reply)
{
    qDebug().noquote() << LOG_DATETIME << this << "process() in " << this->thread();

    if (reply == nullptr) {
        emit finished(nullptr);
        return;
    }
    qDebug().noquote() << LOG_DATETIME << "  reply" << reply;
    qDebug().noquote() << LOG_DATETIME << "  reply->operation()" << reply->operation();
    qDebug().noquote() << LOG_DATETIME << "  reply->request()->url().toString()"
                       << reply->request().url().toString();

    bool result = d->process(reply);

    emit finished(reply);
    qDebug().noquote() << LOG_DATETIME << this << "process() emit finished" << result;
}
