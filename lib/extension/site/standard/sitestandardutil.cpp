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

}
