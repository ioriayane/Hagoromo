#ifndef BLOGRECORDS_H
#define BLOGRECORDS_H

#include <QDateTime>
#include <QJsonObject>
#include <QString>
#include <QStringList>

// テスト用ブログのレコードの組み立て(通信しない処理)
namespace BlogRecords {

// テスト用ブログの記事本体のコレクション
extern const QString ENTRY_COLLECTION;
extern const QString DOCUMENT_COLLECTION;
extern const QString PUBLICATION_COLLECTION;
extern const QString SUBSCRIPTION_COLLECTION;

// site.standard.documentのdescriptionに使う本文の文字数
extern const int DESCRIPTION_LENGTH;

struct BlobRef
{
    QString cid;
    QString mimeType;
    int size = 0;
    bool isValid() const { return !cid.isEmpty(); }
};

// 記事本体(tech.relog.test.blog.entry)の内容
struct Entry
{
    QString publication; // 記事が属するpublicationのat-uri
    QString title;
    QString path; // 記事ページのパス(publicationのurlからの相対。例: /entries/<rkey>)
    QString content; // 本文
    QString contentFormat = QStringLiteral("markdown");
    bool draft = false;
    QStringList tags;
    BlobRef coverImage;
    QDateTime createdAt;
    QDateTime updatedAt; // 無効なら未設定
    QDateTime publishedAt; // 無効なら未設定(下書き)
};

// site.standard.documentを作るときの指定(異常系のテストデータ用)
struct DocumentOptions
{
    QString site; // 空でなければentry.publicationの代わりにsiteに使う
    bool withoutTextContent = false; // textContentを付けない
};

QString formatDateTime(const QDateTime &date_time);
QDateTime parseDateTime(const QString &text);
// now / +1h / -30m / +2d / ISO 8601 を解釈する(解釈できなければ無効な値)
QDateTime parseRelativeDateTime(const QString &text, const QDateTime &now);

QString defaultEntryPath(const QString &rkey);

QJsonObject makeEntryRecord(const Entry &entry);
Entry parseEntryRecord(const QJsonObject &record);
QJsonObject makeDocumentRecord(const Entry &entry, const DocumentOptions &options);
QJsonObject makePublicationRecord(const QString &name, const QString &url,
                                  const QString &description, const BlobRef &icon);
QJsonObject makeSubscriptionRecord(const QString &publication_uri, const QDateTime &created_at);

// 本文(markdown)を平文にする(簡易的な変換)
QString toPlainText(const QString &markdown);
// descriptionに使う本文の先頭
QString makeDescription(const QString &plain_text);

// at://did/collection/rkey の分解(合わなければ空)
QString makeAtUri(const QString &did, const QString &collection, const QString &rkey);
bool splitAtUri(const QString &uri, QString &did, QString &collection, QString &rkey);

// publicationのurlの検証用ファイルの配置場所(ドメインのルートからの相対パス)
// 例: https://example.com/blog -> .well-known/site.standard.publication/blog
QString wellKnownPath(const QString &publication_url);
// 記事ページの配置場所(ドメインのルートからの相対パス)
// 例: https://example.com/blog + /entries/abc -> blog/entries/abc/index.html
QString articleFilePath(const QString &publication_url, const QString &entry_path);
// 記事ページのHTML(最低限の内容)
QString makeArticleHtml(const Entry &entry, const QString &document_uri,
                        const QString &publication_uri, const QString &publication_name);
}

#endif // BLOGRECORDS_H
