#include "sitestandardutil.h"

#include <QUrl>

using AtProtocolType::SiteStandardDocument::Main;

namespace SiteStandardUtil {

bool isPublicationUri(const QString &site)
{
    return site.startsWith(QStringLiteral("at://"));
}

QString makeDocumentUrl(const Main &document, const QString &publication_url)
{
    const QString site = document.site.trimmed();
    if (isPublicationUri(site)) {
        return makeDocumentUrl(publication_url, document.path);
    } else {
        return makeDocumentUrl(site, document.path);
    }
}

QString makeDocumentUrl(const QString &base_url, const QString &path)
{
    QString base = base_url.trimmed();
    const QUrl url(base);
    if (!url.isValid()
        || (url.scheme() != QStringLiteral("https") && url.scheme() != QStringLiteral("http"))
        || url.host().isEmpty()) {
        return QString();
    }
    if (url.hasQuery() || url.hasFragment()) {
        // pathを文字列連結するとクエリやフラグメントの中に入ってしまい正しいURLにならないため
        return QString();
    }
    while (base.endsWith('/')) {
        base.chop(1);
    }

    const QString p = path.trimmed();
    if (p.isEmpty()) {
        return base;
    } else if (p.startsWith('/')) {
        return base + p;
    } else {
        return base + '/' + p;
    }
}

bool isPublished(const Main &document, const QDateTime &now)
{
    const QDateTime published_at = QDateTime::fromString(document.publishedAt, Qt::ISODateWithMs);
    if (!published_at.isValid()) {
        return false;
    }
    return published_at <= now;
}

QDateTime sortDateTime(const Main &document)
{
    const QDateTime updated_at = QDateTime::fromString(document.updatedAt, Qt::ISODateWithMs);
    if (updated_at.isValid()) {
        return updated_at;
    }
    return QDateTime::fromString(document.publishedAt, Qt::ISODateWithMs);
}

bool isDocumentUri(const QString &uri)
{
    // at://did/site.standard.document/rkey
    const QStringList items = uri.split(QStringLiteral("/"));
    return uri.startsWith(QStringLiteral("at://")) && items.length() == 5 && !items.at(2).isEmpty()
            && items.at(3) == QStringLiteral("site.standard.document") && !items.at(4).isEmpty();
}

QString findDocumentUri(const QList<AtProtocolType::ComAtprotoRepoStrongRef::Main> &refs)
{
    for (const auto &ref : refs) {
        if (isDocumentUri(ref.uri)) {
            return ref.uri;
        }
    }
    return QString();
}

bool isSameDocumentUrl(const QString &url1, const QString &url2)
{
    const QUrl u1(url1.trimmed());
    const QUrl u2(url2.trimmed());
    const auto is_web = [](const QUrl &u) {
        const QString scheme = u.scheme().toLower();
        return u.isValid() && !u.host().isEmpty()
                && (scheme == QStringLiteral("http") || scheme == QStringLiteral("https"));
    };
    if (!is_web(u1) || !is_web(u2))
        return false;
    if (u1.host().toLower() != u2.host().toLower())
        return false;
    // スキームの既定のポートは指定なしとして扱う(httpとhttpsの違いは無視するため)
    const auto port_of = [](const QUrl &u) {
        const int default_port = u.scheme().toLower() == QStringLiteral("https") ? 443 : 80;
        const int port = u.port(-1);
        return port == default_port ? -1 : port;
    };
    if (port_of(u1) != port_of(u2))
        return false;
    // 復号すると%2Fと/のような異なるパスが同じになるため符号化したまま比べる
    // (16進数の大文字小文字や非ASCII文字の表記の違いはQUrlが正規化する)
    const auto path_of = [](const QUrl &u) {
        QString path = u.path(QUrl::FullyEncoded);
        while (path.endsWith('/')) {
            path.chop(1);
        }
        return path;
    };
    return path_of(u1) == path_of(u2);
}

}
