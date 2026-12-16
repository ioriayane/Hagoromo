#include "blogcommands.h"
#include "encoding/tid.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QMap>
#include <QSet>

using namespace BlogRecords;

const int BlogCommands::MAX_WRITES = 100;

namespace {

QString defaultContent(const QString &title, const QDateTime &now)
{
    return QString("# %1\n\n"
                   "This is a test entry created by standardsitewriter at %2.\n\n"
                   "Standard.site test data. Please ignore it.")
            .arg(title, formatDateTime(now));
}

bool isSafePath(const QString &path)
{
    for (const auto &item : path.split("/")) {
        if (item == QStringLiteral(".."))
            return false;
    }
    return !path.contains("\\");
}

}

BlogCommands::BlogCommands(BlogClient &client, QTextStream &out) : m_client(client), m_out(out) { }

bool BlogCommands::createBlog(const QString &name, const QString &url, const QString &description,
                              const QString &icon_path)
{
    if (name.isEmpty() || url.isEmpty())
        return fail(QStringLiteral("--name and --url are required."));
    if (!url.startsWith("https://"))
        return fail(QStringLiteral("--url must start with https://."));
    if (!m_client.ensureSession())
        return failClient();

    BlobRef icon;
    if (!icon_path.isEmpty() && !uploadImage(icon_path, icon))
        return false;

    const QString rkey = Tid::next();
    QJsonArray writes;
    writes.append(BlogClient::writeCreate(PUBLICATION_COLLECTION, rkey,
                                          makePublicationRecord(name, url, description, icon)));
    if (!m_client.applyWrites(writes))
        return failClient();

    const QString uri = makeAtUri(m_client.session().did, PUBLICATION_COLLECTION, rkey);
    m_out << "Created publication: " << uri << Qt::endl;
    m_out << "Place the following file to verify it: " << url << " -> /" << wellKnownPath(url)
          << Qt::endl;
    return true;
}

bool BlogCommands::deleteBlog(const QString &rkey)
{
    if (rkey.isEmpty())
        return fail(QStringLiteral("Specify the rkey of the publication."));
    if (!m_client.ensureSession())
        return failClient();
    bool exists = false;
    if (!recordExists(PUBLICATION_COLLECTION, rkey, exists))
        return false;
    if (!exists)
        return fail(QStringLiteral("The publication is not found: ") + rkey);
    QJsonArray writes;
    writes.append(BlogClient::writeDelete(PUBLICATION_COLLECTION, rkey));
    if (!m_client.applyWrites(writes))
        return failClient();
    m_out << "Deleted publication: "
          << makeAtUri(m_client.session().did, PUBLICATION_COLLECTION, rkey) << Qt::endl;
    return true;
}

bool BlogCommands::listBlogs()
{
    if (!m_client.ensureSession())
        return failClient();
    QList<RecordItem> records;
    if (!m_client.listRecords(m_client.session().did, PUBLICATION_COLLECTION, records))
        return failClient();
    for (const auto &record : records) {
        m_out << record.rkey << "\t" << record.value.value("name").toString() << "\t"
              << record.value.value("url").toString() << "\t" << record.uri << Qt::endl;
    }
    m_out << records.length() << " publication(s)" << Qt::endl;
    return true;
}

bool BlogCommands::createEntries(const EntryOptions &options)
{
    if (options.title.isEmpty())
        return fail(QStringLiteral("--title is required."));
    if (options.count < 1)
        return fail(QStringLiteral("--count must be 1 or more."));
    if (options.draft && options.documentOnly)
        return fail(QStringLiteral("--draft and --document-only cannot be used together."));
    if (!options.path.isEmpty() && !isSafePath(options.path))
        return fail(QStringLiteral("Invalid --path: ") + options.path);

    const QDateTime now = QDateTime::currentDateTimeUtc();
    QDateTime published_at;
    if (!options.draft) {
        published_at = parseRelativeDateTime(options.publishedAt, now);
        if (!published_at.isValid())
            return fail(QStringLiteral("Invalid --published-at: ") + options.publishedAt);
    }
    QDateTime updated_at;
    if (!options.updatedAt.isEmpty()) {
        updated_at = parseRelativeDateTime(options.updatedAt, now);
        if (!updated_at.isValid())
            return fail(QStringLiteral("Invalid --updated-at: ") + options.updatedAt);
    }

    if (!m_client.ensureSession())
        return failClient();

    // siteを置き換えて記事だけを書くときは自分のpublicationがなくてもよい
    QString publication_uri;
    if (!(options.documentOnly && !options.site.isEmpty())) {
        if (!resolvePublication(options.blog, publication_uri))
            return false;
    }

    BlobRef cover;
    if (!options.coverPath.isEmpty() && !uploadImage(options.coverPath, cover))
        return false;

    const QString did = m_client.session().did;
    for (int i = 0; i < options.count; i++) {
        const QString rkey = Tid::next();
        Entry entry;
        entry.publication = publication_uri;
        entry.title = (options.count > 1)
                ? QString("%1 (%2/%3)").arg(options.title).arg(i + 1).arg(options.count)
                : options.title;
        if (options.path.isEmpty()) {
            entry.path = defaultEntryPath(rkey);
        } else if (options.count > 1) {
            entry.path = QString("%1-%2").arg(options.path).arg(i + 1);
        } else {
            entry.path = options.path;
        }
        entry.content = options.hasContent ? options.content : defaultContent(entry.title, now);
        entry.draft = options.draft;
        entry.tags = options.tags;
        entry.coverImage = cover;
        entry.createdAt = now;
        entry.updatedAt = updated_at;
        if (published_at.isValid()) {
            // 一括作成では最後の記事が指定した日時になるように1秒ずつずらす
            entry.publishedAt = published_at.addSecs(i - (options.count - 1));
        }

        QJsonArray writes;
        if (!options.documentOnly) {
            writes.append(BlogClient::writeCreate(ENTRY_COLLECTION, rkey, makeEntryRecord(entry)));
        }
        if (!entry.draft) {
            writes.append(
                    BlogClient::writeCreate(DOCUMENT_COLLECTION, rkey,
                                            makeDocumentRecord(entry, documentOptions(options))));
        }
        if (!m_client.applyWrites(writes))
            return failClient();

        m_out << (options.documentOnly ? "Created document: "
                                       : (entry.draft ? "Created draft: " : "Created entry: "))
              << rkey << "\t" << entry.title << Qt::endl;
        if (!entry.draft) {
            m_out << "  " << makeAtUri(did, DOCUMENT_COLLECTION, rkey) << Qt::endl;
        }
    }
    return true;
}

bool BlogCommands::publishEntry(const QString &rkey, const EntryOptions &options)
{
    if (rkey.isEmpty())
        return fail(QStringLiteral("Specify the rkey of the entry."));
    if (!m_client.ensureSession())
        return failClient();
    RecordItem record;
    if (!m_client.getRecord(m_client.session().did, ENTRY_COLLECTION, rkey, record))
        return failClient();
    bool exists = false;
    if (!recordExists(DOCUMENT_COLLECTION, rkey, exists))
        return false;
    if (exists)
        return fail(QStringLiteral("The entry is already published: ") + rkey);

    const QDateTime now = QDateTime::currentDateTimeUtc();
    Entry entry = parseEntryRecord(record.value);
    entry.draft = false;
    entry.publishedAt = parseRelativeDateTime(options.publishedAt, now);
    if (!entry.publishedAt.isValid())
        return fail(QStringLiteral("Invalid --published-at: ") + options.publishedAt);

    QJsonArray writes;
    writes.append(BlogClient::writeUpdate(ENTRY_COLLECTION, rkey, makeEntryRecord(entry)));
    writes.append(BlogClient::writeCreate(DOCUMENT_COLLECTION, rkey,
                                          makeDocumentRecord(entry, documentOptions(options))));
    if (!m_client.applyWrites(writes))
        return failClient();
    m_out << "Published entry: " << rkey << "\t" << entry.title << Qt::endl;
    m_out << "  " << makeAtUri(m_client.session().did, DOCUMENT_COLLECTION, rkey) << Qt::endl;
    return true;
}

bool BlogCommands::updateEntry(const QString &rkey, const EntryOptions &options)
{
    if (rkey.isEmpty())
        return fail(QStringLiteral("Specify the rkey of the entry."));
    if (!options.path.isEmpty() && !isSafePath(options.path))
        return fail(QStringLiteral("Invalid --path: ") + options.path);
    if (!m_client.ensureSession())
        return failClient();
    RecordItem record;
    if (!m_client.getRecord(m_client.session().did, ENTRY_COLLECTION, rkey, record))
        return failClient();

    const QDateTime now = QDateTime::currentDateTimeUtc();
    Entry entry = parseEntryRecord(record.value);
    if (!options.title.isEmpty())
        entry.title = options.title;
    if (options.hasContent)
        entry.content = options.content;
    if (!options.path.isEmpty())
        entry.path = options.path;
    if (options.hasTags)
        entry.tags = options.tags;
    if (!options.publishedAt.isEmpty()) {
        if (entry.draft)
            return fail(QStringLiteral("--published-at cannot be used for a draft. Use publish."));
        entry.publishedAt = parseRelativeDateTime(options.publishedAt, now);
        if (!entry.publishedAt.isValid())
            return fail(QStringLiteral("Invalid --published-at: ") + options.publishedAt);
    }
    entry.updatedAt = parseRelativeDateTime(options.updatedAt, now);
    if (!entry.updatedAt.isValid())
        return fail(QStringLiteral("Invalid --updated-at: ") + options.updatedAt);
    if (!options.coverPath.isEmpty() && !uploadImage(options.coverPath, entry.coverImage))
        return false;

    QJsonArray writes;
    writes.append(BlogClient::writeUpdate(ENTRY_COLLECTION, rkey, makeEntryRecord(entry)));
    if (!entry.draft) {
        bool exists = false;
        if (!recordExists(DOCUMENT_COLLECTION, rkey, exists))
            return false;
        const QJsonObject document = makeDocumentRecord(entry, documentOptions(options));
        writes.append(exists ? BlogClient::writeUpdate(DOCUMENT_COLLECTION, rkey, document)
                             : BlogClient::writeCreate(DOCUMENT_COLLECTION, rkey, document));
    }
    if (!m_client.applyWrites(writes))
        return failClient();
    m_out << "Updated entry: " << rkey << "\t" << entry.title << Qt::endl;
    return true;
}

bool BlogCommands::deleteEntry(const QString &rkey)
{
    if (rkey.isEmpty())
        return fail(QStringLiteral("Specify the rkey of the entry."));
    if (!m_client.ensureSession())
        return failClient();
    bool entry_exists = false;
    bool document_exists = false;
    if (!recordExists(ENTRY_COLLECTION, rkey, entry_exists)
        || !recordExists(DOCUMENT_COLLECTION, rkey, document_exists))
        return false;
    if (!entry_exists && !document_exists)
        return fail(QStringLiteral("The entry is not found: ") + rkey);

    QJsonArray writes;
    if (entry_exists)
        writes.append(BlogClient::writeDelete(ENTRY_COLLECTION, rkey));
    if (document_exists)
        writes.append(BlogClient::writeDelete(DOCUMENT_COLLECTION, rkey));
    if (!m_client.applyWrites(writes))
        return failClient();
    m_out << "Deleted entry: " << rkey << Qt::endl;
    return true;
}

bool BlogCommands::listEntries()
{
    if (!m_client.ensureSession())
        return failClient();
    const QString did = m_client.session().did;
    QList<RecordItem> entries;
    QList<RecordItem> documents;
    if (!m_client.listRecords(did, ENTRY_COLLECTION, entries)
        || !m_client.listRecords(did, DOCUMENT_COLLECTION, documents))
        return failClient();

    QHash<QString, QJsonObject> document_map;
    for (const auto &document : documents) {
        document_map.insert(document.rkey, document.value);
    }
    // rkey(TID)の順は作成順になる
    QMap<QString, QString> lines;
    for (const auto &item : entries) {
        const Entry entry = parseEntryRecord(item.value);
        QString status;
        if (entry.draft) {
            status = QStringLiteral("draft");
        } else if (document_map.contains(item.rkey)) {
            status = (entry.publishedAt > QDateTime::currentDateTimeUtc())
                    ? QStringLiteral("scheduled")
                    : QStringLiteral("published");
        } else {
            status = QStringLiteral("no-document");
        }
        lines.insert(item.rkey,
                     QString("%1\t%2\t%3\t%4")
                             .arg(item.rkey, status,
                                  entry.publishedAt.isValid() ? formatDateTime(entry.publishedAt)
                                                              : QStringLiteral("-"),
                                  entry.title));
        document_map.remove(item.rkey);
    }
    // entryのないsite.standard.document(異常系のテストデータや他のサービスの記事)
    for (auto it = document_map.cbegin(); it != document_map.cend(); ++it) {
        lines.insert(it.key(),
                     QString("%1\tdocument-only\t%2\t%3 (site: %4)")
                             .arg(it.key(), it.value().value("publishedAt").toString(),
                                  it.value().value("title").toString(),
                                  it.value().value("site").toString()));
    }
    for (const auto &line : lines) {
        m_out << line << Qt::endl;
    }
    m_out << entries.length() << " entry(s), " << documents.length() << " document(s)" << Qt::endl;
    return true;
}

bool BlogCommands::subscribe(const QString &publication_uri)
{
    QString did, collection, rkey;
    if (!splitAtUri(publication_uri, did, collection, rkey) || collection != PUBLICATION_COLLECTION)
        return fail(QStringLiteral("Specify the at-uri of the publication: ") + publication_uri);
    if (!m_client.ensureSession())
        return failClient();
    QList<RecordItem> records;
    if (!m_client.listRecords(m_client.session().did, SUBSCRIPTION_COLLECTION, records))
        return failClient();
    for (const auto &record : records) {
        if (record.value.value("publication").toString() == publication_uri) {
            m_out << "Already subscribed: " << record.uri << Qt::endl;
            return true;
        }
    }
    const QString subscription_rkey = Tid::next();
    QJsonArray writes;
    writes.append(BlogClient::writeCreate(
            SUBSCRIPTION_COLLECTION, subscription_rkey,
            makeSubscriptionRecord(publication_uri, QDateTime::currentDateTimeUtc())));
    if (!m_client.applyWrites(writes))
        return failClient();
    m_out << "Subscribed: "
          << makeAtUri(m_client.session().did, SUBSCRIPTION_COLLECTION, subscription_rkey)
          << Qt::endl;
    return true;
}

bool BlogCommands::unsubscribe(const QString &publication_uri)
{
    if (publication_uri.isEmpty())
        return fail(QStringLiteral("Specify the at-uri of the publication."));
    if (!m_client.ensureSession())
        return failClient();
    QList<RecordItem> records;
    if (!m_client.listRecords(m_client.session().did, SUBSCRIPTION_COLLECTION, records))
        return failClient();
    QJsonArray writes;
    for (const auto &record : records) {
        if (record.value.value("publication").toString() == publication_uri) {
            writes.append(BlogClient::writeDelete(SUBSCRIPTION_COLLECTION, record.rkey));
        }
    }
    if (writes.isEmpty())
        return fail(QStringLiteral("Not subscribed: ") + publication_uri);
    if (!applyWritesInChunks(writes))
        return false;
    m_out << "Unsubscribed: " << publication_uri << Qt::endl;
    return true;
}

bool BlogCommands::clean(bool all_documents)
{
    if (!m_client.ensureSession())
        return failClient();
    const QString did = m_client.session().did;
    QList<RecordItem> entries;
    QList<RecordItem> documents;
    QList<RecordItem> publications;
    if (!m_client.listRecords(did, ENTRY_COLLECTION, entries)
        || !m_client.listRecords(did, DOCUMENT_COLLECTION, documents)
        || !m_client.listRecords(did, PUBLICATION_COLLECTION, publications))
        return failClient();

    QSet<QString> publication_uris;
    for (const auto &publication : publications) {
        publication_uris.insert(publication.uri);
    }
    QSet<QString> entry_rkeys;
    QJsonArray writes;
    for (const auto &entry : entries) {
        entry_rkeys.insert(entry.rkey);
        writes.append(BlogClient::writeDelete(ENTRY_COLLECTION, entry.rkey));
    }
    int document_count = 0;
    for (const auto &document : documents) {
        // テスト用ブログの記事と、テスト用ブログのpublicationに属する記事
        if (all_documents || entry_rkeys.contains(document.rkey)
            || publication_uris.contains(document.value.value("site").toString())) {
            writes.append(BlogClient::writeDelete(DOCUMENT_COLLECTION, document.rkey));
            document_count++;
        }
    }
    if (!applyWritesInChunks(writes))
        return false;
    m_out << "Deleted " << entries.length() << " entry(s) and " << document_count << " document(s)"
          << Qt::endl;
    return true;
}

bool BlogCommands::exportFiles(const QString &out_dir, const QString &blog)
{
    if (out_dir.isEmpty())
        return fail(QStringLiteral("--out is required."));
    if (!m_client.ensureSession())
        return failClient();
    const QString did = m_client.session().did;
    QList<RecordItem> publications;
    QList<RecordItem> entries;
    if (!m_client.listRecords(did, PUBLICATION_COLLECTION, publications)
        || !m_client.listRecords(did, ENTRY_COLLECTION, entries))
        return failClient();

    QString target_uri;
    if (!blog.isEmpty() && !resolvePublication(blog, target_uri))
        return false;

    const QDir dir(out_dir);
    auto write_file = [&](const QString &relative_path, const QString &text) -> bool {
        const QString path = dir.filePath(relative_path);
        if (!QDir().mkpath(QFileInfo(path).absolutePath()))
            return fail(QStringLiteral("Failed to create the folder for: ") + path);
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return fail(QStringLiteral("Failed to write: ") + path);
        file.write(text.toUtf8());
        m_out << "Wrote: " << path << Qt::endl;
        return true;
    };

    int count = 0;
    for (const auto &publication : publications) {
        if (!target_uri.isEmpty() && publication.uri != target_uri)
            continue;
        const QString url = publication.value.value("url").toString();
        const QString name = publication.value.value("name").toString();
        if (!url.startsWith("https://")) {
            m_out << "Skipped the publication without https url: " << publication.uri << Qt::endl;
            continue;
        }
        // 内容はat-uriだけ(改行なし)
        if (!write_file(wellKnownPath(url), publication.uri))
            return false;
        for (const auto &item : entries) {
            const Entry entry = parseEntryRecord(item.value);
            if (entry.draft || entry.publication != publication.uri)
                continue;
            if (!isSafePath(entry.path)) {
                m_out << "Skipped the entry with invalid path: " << item.rkey << Qt::endl;
                continue;
            }
            if (!write_file(articleFilePath(url, entry.path),
                            makeArticleHtml(entry, makeAtUri(did, DOCUMENT_COLLECTION, item.rkey),
                                            publication.uri, name)))
                return false;
        }
        count++;
    }
    if (count == 0)
        return fail(QStringLiteral("No publication to export."));
    return true;
}

QString BlogCommands::errorMessage() const
{
    return m_errorMessage;
}

bool BlogCommands::resolvePublication(const QString &blog, QString &uri)
{
    const QString did = m_client.session().did;
    if (blog.startsWith("at://")) {
        uri = blog;
        return true;
    } else if (!blog.isEmpty()) {
        uri = makeAtUri(did, PUBLICATION_COLLECTION, blog);
        return true;
    }
    QList<RecordItem> records;
    if (!m_client.listRecords(did, PUBLICATION_COLLECTION, records))
        return failClient();
    if (records.isEmpty())
        return fail(QStringLiteral("No publication. Create one with 'blog create'."));
    if (records.length() > 1) {
        QStringList rkeys;
        for (const auto &record : records) {
            rkeys.append(record.rkey);
        }
        return fail(QStringLiteral("Specify --blog from: ") + rkeys.join(", "));
    }
    uri = records.first().uri;
    return true;
}

bool BlogCommands::recordExists(const QString &collection, const QString &rkey, bool &exists)
{
    RecordItem record;
    if (m_client.getRecord(m_client.session().did, collection, rkey, record)) {
        exists = true;
        return true;
    }
    if (m_client.errorCode() == QStringLiteral("RecordNotFound")) {
        exists = false;
        return true;
    }
    return failClient();
}

bool BlogCommands::uploadImage(const QString &path, BlobRef &blob)
{
    if (!QFileInfo::exists(path))
        return fail(QStringLiteral("The image is not found: ") + path);
    if (!m_client.uploadBlob(path, blob))
        return failClient();
    return true;
}

bool BlogCommands::applyWritesInChunks(const QJsonArray &writes)
{
    for (int i = 0; i < writes.size(); i += MAX_WRITES) {
        QJsonArray chunk;
        for (int j = i; j < writes.size() && j < i + MAX_WRITES; j++) {
            chunk.append(writes.at(j));
        }
        if (!m_client.applyWrites(chunk))
            return failClient();
    }
    return true;
}

bool BlogCommands::fail(const QString &message)
{
    m_errorMessage = message;
    return false;
}

bool BlogCommands::failClient()
{
    return fail(m_client.errorMessage());
}

DocumentOptions BlogCommands::documentOptions(const EntryOptions &options) const
{
    DocumentOptions document_options;
    document_options.site = options.site;
    document_options.withoutTextContent = options.withoutTextContent;
    return document_options;
}
