#ifndef SITESTANDARDUTIL_H
#define SITESTANDARDUTIL_H

#include "atprotocol/lexicons.h"

#include <QDateTime>
#include <QString>

namespace SiteStandardUtil {

// siteがpublicationレコードを指すat-uriかどうか
bool isPublicationUri(const QString &site);

// ドキュメントの正規URLを組み立てる
// siteがat://の場合はpublicationレコードのurlをpublication_urlで渡す
// siteがhttps://の場合(publicationに属さないドキュメント)はpublication_urlは使用しない
// URLを組み立てられない場合は空文字を返す
// (ベースURLがhttp/https以外、ホストなし、クエリやフラグメントを含む場合など)
QString makeDocumentUrl(const AtProtocolType::SiteStandardDocument::Main &document,
                        const QString &publication_url);
QString makeDocumentUrl(const QString &base_url, const QString &path);

// 公開済みのドキュメントか(publishedAtが現在時刻以前)
bool isPublished(const AtProtocolType::SiteStandardDocument::Main &document,
                 const QDateTime &now = QDateTime::currentDateTimeUtc());

// 並び替えに使用する日時(updatedAtが無効な場合はpublishedAt)
QDateTime sortDateTime(const AtProtocolType::SiteStandardDocument::Main &document);

// ドキュメントのレコードを指すat-uri(at://did/site.standard.document/rkey)かどうか
bool isDocumentUri(const QString &uri);

// strongRefの一覧から最初のドキュメントのat-uriを探す(なければ空文字)
QString findDocumentUri(const QList<AtProtocolType::ComAtprotoRepoStrongRef::Main> &refs);

// 2つのURLが同じページを指しているか
// スキーム(http/https)、ホストの大文字小文字、末尾のスラッシュ、クエリ、フラグメントの違いは無視する
bool isSameDocumentUrl(const QString &url1, const QString &url2);

}

#endif // SITESTANDARDUTIL_H
