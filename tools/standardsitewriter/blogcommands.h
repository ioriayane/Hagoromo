#ifndef BLOGCOMMANDS_H
#define BLOGCOMMANDS_H

#include "blogclient.h"
#include "blogrecords.h"

#include <QString>
#include <QStringList>
#include <QTextStream>

// entry create / publish / update で指定できる内容
struct EntryOptions
{
    QString blog; // 記事を書くpublication(rkeyかat-uri。空ならアカウントに1つだけあるもの)
    QString title;
    QString content;
    bool hasContent = false;
    QString path;
    bool draft = false;
    QString publishedAt; // now / +1h / ISO 8601 など
    QString updatedAt;
    QStringList tags;
    bool hasTags = false;
    QString coverPath;
    int count = 1;
    // 異常系のテストデータ用
    QString site; // site.standard.documentのsiteを置き換える
    bool withoutTextContent = false;
    bool documentOnly = false; // entryを作らずにsite.standard.documentだけを作る
};

// コマンドごとの処理(結果はoutに出力する)
class BlogCommands
{
public:
    BlogCommands(BlogClient &client, QTextStream &out);

    bool createBlog(const QString &name, const QString &url, const QString &description,
                    const QString &icon_path);
    bool deleteBlog(const QString &rkey);
    bool listBlogs();

    bool createEntries(const EntryOptions &options);
    bool publishEntry(const QString &rkey, const EntryOptions &options);
    bool updateEntry(const QString &rkey, const EntryOptions &options);
    bool deleteEntry(const QString &rkey);
    bool listEntries();

    bool subscribe(const QString &publication_uri);
    bool unsubscribe(const QString &publication_uri);

    // テスト用ブログの記事を削除する
    // all_documentsならテスト用ブログ以外のsite.standard.documentも削除する
    bool clean(bool all_documents);
    // .well-knownと記事ページのHTMLを書き出す
    bool exportFiles(const QString &out_dir, const QString &blog);

    QString errorMessage() const;

    // applyWritesの1回あたりの書き込み数
    static const int MAX_WRITES;

private:
    bool resolvePublication(const QString &blog, QString &uri);
    bool recordExists(const QString &collection, const QString &rkey, bool &exists);
    bool uploadImage(const QString &path, BlogRecords::BlobRef &blob);
    bool applyWritesInChunks(const QJsonArray &writes);
    bool fail(const QString &message);
    bool failClient();
    BlogRecords::DocumentOptions documentOptions(const EntryOptions &options) const;

    BlogClient &m_client;
    QTextStream &m_out;
    QString m_errorMessage;
};

#endif // BLOGCOMMANDS_H
