#include "blogrecords.h"

#include <QJsonArray>
#include <QRegularExpression>
#include <QUrl>

namespace BlogRecords {

const QString ENTRY_COLLECTION = QStringLiteral("tech.relog.test.blog.entry");
const QString DOCUMENT_COLLECTION = QStringLiteral("site.standard.document");
const QString PUBLICATION_COLLECTION = QStringLiteral("site.standard.publication");
const QString SUBSCRIPTION_COLLECTION = QStringLiteral("site.standard.graph.subscription");

const int DESCRIPTION_LENGTH = 140;

namespace {

QJsonObject makeBlob(const BlobRef &blob)
{
    QJsonObject json_link;
    json_link.insert("$link", blob.cid);
    QJsonObject json_blob;
    json_blob.insert("$type", "blob");
    json_blob.insert("ref", json_link);
    json_blob.insert("mimeType", blob.mimeType);
    json_blob.insert("size", blob.size);
    return json_blob;
}

BlobRef parseBlob(const QJsonObject &json_blob)
{
    BlobRef blob;
    blob.cid = json_blob.value("ref").toObject().value("$link").toString();
    blob.mimeType = json_blob.value("mimeType").toString();
    blob.size = json_blob.value("size").toInt();
    return blob;
}

QString urlPath(const QString &publication_url)
{
    QString path = QUrl(publication_url).path();
    while (path.startsWith("/")) {
        path.remove(0, 1);
    }
    while (path.endsWith("/")) {
        path.chop(1);
    }
    return path;
}

QString escapeHtml(const QString &text)
{
    return text.toHtmlEscaped();
}

}

QString formatDateTime(const QDateTime &date_time)
{
    return date_time.toUTC().toString(Qt::ISODateWithMs);
}

QDateTime parseDateTime(const QString &text)
{
    return QDateTime::fromString(text, Qt::ISODateWithMs);
}

QDateTime parseRelativeDateTime(const QString &text, const QDateTime &now)
{
    const QString value = text.trimmed();
    if (value.isEmpty() || value == QStringLiteral("now")) {
        return now;
    }
    static const QRegularExpression relative(QStringLiteral("^([+-])(\\d+)([smhd])$"));
    const QRegularExpressionMatch match = relative.match(value);
    if (match.hasMatch()) {
        qint64 seconds = match.captured(2).toLongLong();
        const QString unit = match.captured(3);
        if (unit == "m") {
            seconds *= 60;
        } else if (unit == "h") {
            seconds *= 60 * 60;
        } else if (unit == "d") {
            seconds *= 24 * 60 * 60;
        }
        if (match.captured(1) == "-") {
            seconds = -seconds;
        }
        return now.addSecs(seconds);
    }
    // タイムゾーンの指定がないときはローカル時刻として扱う
    return parseDateTime(value);
}

QString defaultEntryPath(const QString &rkey)
{
    return QStringLiteral("/entries/") + rkey;
}

QJsonObject makeEntryRecord(const Entry &entry)
{
    QJsonObject record;
    record.insert("$type", ENTRY_COLLECTION);
    record.insert("publication", entry.publication);
    record.insert("title", entry.title);
    record.insert("path", entry.path);
    record.insert("content", entry.content);
    record.insert("contentFormat", entry.contentFormat);
    record.insert("status", entry.draft ? QStringLiteral("draft") : QStringLiteral("published"));
    if (!entry.tags.isEmpty()) {
        record.insert("tags", QJsonArray::fromStringList(entry.tags));
    }
    if (entry.coverImage.isValid()) {
        record.insert("coverImage", makeBlob(entry.coverImage));
    }
    record.insert("createdAt", formatDateTime(entry.createdAt));
    if (entry.updatedAt.isValid()) {
        record.insert("updatedAt", formatDateTime(entry.updatedAt));
    }
    if (entry.publishedAt.isValid()) {
        record.insert("publishedAt", formatDateTime(entry.publishedAt));
    }
    return record;
}

Entry parseEntryRecord(const QJsonObject &record)
{
    Entry entry;
    entry.publication = record.value("publication").toString();
    entry.title = record.value("title").toString();
    entry.path = record.value("path").toString();
    entry.content = record.value("content").toString();
    entry.contentFormat = record.value("contentFormat").toString();
    entry.draft = (record.value("status").toString() == QStringLiteral("draft"));
    for (const auto &tag : record.value("tags").toArray()) {
        entry.tags.append(tag.toString());
    }
    if (record.contains("coverImage")) {
        entry.coverImage = parseBlob(record.value("coverImage").toObject());
    }
    entry.createdAt = parseDateTime(record.value("createdAt").toString());
    entry.updatedAt = parseDateTime(record.value("updatedAt").toString());
    entry.publishedAt = parseDateTime(record.value("publishedAt").toString());
    return entry;
}

QJsonObject makeDocumentRecord(const Entry &entry, const DocumentOptions &options)
{
    const QString plain_text = toPlainText(entry.content);
    QJsonObject record;
    record.insert("$type", DOCUMENT_COLLECTION);
    record.insert("site", options.site.isEmpty() ? entry.publication : options.site);
    if (!entry.path.isEmpty()) {
        record.insert("path", entry.path);
    }
    record.insert("title", entry.title);
    const QString description = makeDescription(plain_text);
    if (!description.isEmpty()) {
        record.insert("description", description);
    }
    if (!options.withoutTextContent && !plain_text.isEmpty()) {
        record.insert("textContent", plain_text);
    }
    record.insert(
            "publishedAt",
            formatDateTime(entry.publishedAt.isValid() ? entry.publishedAt : entry.createdAt));
    if (entry.updatedAt.isValid()) {
        record.insert("updatedAt", formatDateTime(entry.updatedAt));
    }
    if (!entry.tags.isEmpty()) {
        record.insert("tags", QJsonArray::fromStringList(entry.tags));
    }
    if (entry.coverImage.isValid()) {
        record.insert("coverImage", makeBlob(entry.coverImage));
    }
    return record;
}

QJsonObject makePublicationRecord(const QString &name, const QString &url,
                                  const QString &description, const BlobRef &icon)
{
    QJsonObject record;
    record.insert("$type", PUBLICATION_COLLECTION);
    record.insert("name", name);
    record.insert("url", url);
    if (!description.isEmpty()) {
        record.insert("description", description);
    }
    if (icon.isValid()) {
        record.insert("icon", makeBlob(icon));
    }
    return record;
}

QJsonObject makeSubscriptionRecord(const QString &publication_uri, const QDateTime &created_at)
{
    QJsonObject record;
    record.insert("$type", SUBSCRIPTION_COLLECTION);
    record.insert("publication", publication_uri);
    record.insert("createdAt", formatDateTime(created_at));
    return record;
}

QString toPlainText(const QString &markdown)
{
    QStringList lines;
    bool in_code_block = false;
    for (QString line : markdown.split('\n')) {
        if (line.endsWith('\r')) {
            line.chop(1);
        }
        if (line.trimmed().startsWith("```")) {
            in_code_block = !in_code_block;
            continue;
        }
        if (!in_code_block) {
            // 見出し、引用、リストの記号
            line.remove(QRegularExpression(QStringLiteral("^\\s{0,3}#{1,6}\\s+")));
            line.remove(QRegularExpression(QStringLiteral("^\\s{0,3}>\\s?")));
            line.replace(QRegularExpression(QStringLiteral("^(\\s*)[-*+]\\s+")),
                         QStringLiteral("\\1"));
            // 画像とリンクは表示する文字だけ残す
            line.replace(QRegularExpression(QStringLiteral("!\\[([^\\]]*)\\]\\([^)]*\\)")),
                         QStringLiteral("\\1"));
            line.replace(QRegularExpression(QStringLiteral("\\[([^\\]]*)\\]\\([^)]*\\)")),
                         QStringLiteral("\\1"));
            // 強調とインラインコード
            line.replace(QRegularExpression(QStringLiteral("(\\*\\*|__)(.+?)\\1")),
                         QStringLiteral("\\2"));
            line.replace(QRegularExpression(QStringLiteral("(\\*|_)(.+?)\\1")),
                         QStringLiteral("\\2"));
            line.replace(QRegularExpression(QStringLiteral("`([^`]*)`")), QStringLiteral("\\1"));
        }
        lines.append(line);
    }
    return lines.join('\n').trimmed();
}

QString makeDescription(const QString &plain_text)
{
    QString text = plain_text.simplified();
    if (text.length() <= DESCRIPTION_LENGTH)
        return text;
    int length = DESCRIPTION_LENGTH;
    if (text.at(length - 1).isHighSurrogate()) {
        // サロゲートペアの途中で切らない
        length--;
    }
    return text.left(length) + QStringLiteral("…");
}

QString makeAtUri(const QString &did, const QString &collection, const QString &rkey)
{
    return QString("at://%1/%2/%3").arg(did, collection, rkey);
}

bool splitAtUri(const QString &uri, QString &did, QString &collection, QString &rkey)
{
    const QStringList items = uri.split("/");
    if (!uri.startsWith("at://") || items.length() != 5 || items.at(2).isEmpty()
        || items.at(3).isEmpty() || items.at(4).isEmpty()) {
        return false;
    }
    did = items.at(2);
    collection = items.at(3);
    rkey = items.at(4);
    return true;
}

QString wellKnownPath(const QString &publication_url)
{
    const QString path = urlPath(publication_url);
    QString well_known = QStringLiteral(".well-known/site.standard.publication");
    if (!path.isEmpty()) {
        well_known += "/" + path;
    }
    return well_known;
}

QString articleFilePath(const QString &publication_url, const QString &entry_path)
{
    QStringList items;
    const QString base = urlPath(publication_url);
    if (!base.isEmpty()) {
        items.append(base);
    }
    QString path = entry_path;
    while (path.startsWith("/")) {
        path.remove(0, 1);
    }
    while (path.endsWith("/")) {
        path.chop(1);
    }
    if (!path.isEmpty()) {
        items.append(path);
    }
    items.append(QStringLiteral("index.html"));
    return items.join("/");
}

QString makeArticleHtml(const Entry &entry, const QString &document_uri,
                        const QString &publication_uri, const QString &publication_name)
{
    QStringList paragraphs;
    for (const auto &paragraph :
         toPlainText(entry.content).split(QRegularExpression(QStringLiteral("\\n\\s*\\n")))) {
        if (paragraph.trimmed().isEmpty())
            continue;
        paragraphs.append(QStringLiteral("<p>")
                          + escapeHtml(paragraph.trimmed()).replace("\n", "<br>\n")
                          + QStringLiteral("</p>"));
    }
    const QDateTime published_at =
            entry.publishedAt.isValid() ? entry.publishedAt : entry.createdAt;

    QStringList html;
    html << QStringLiteral("<!DOCTYPE html>") << QStringLiteral("<html>")
         << QStringLiteral("<head>") << QStringLiteral("<meta charset=\"utf-8\">")
         << QStringLiteral("<title>%1</title>").arg(escapeHtml(entry.title))
         << QStringLiteral("<link rel=\"site.standard.document\" href=\"%1\">")
                    .arg(escapeHtml(document_uri))
         << QStringLiteral("<link rel=\"site.standard.publication\" href=\"%1\">")
                    .arg(escapeHtml(publication_uri))
         << QStringLiteral("</head>") << QStringLiteral("<body>")
         << QStringLiteral("<p>%1</p>").arg(escapeHtml(publication_name))
         << QStringLiteral("<h1>%1</h1>").arg(escapeHtml(entry.title))
         << QStringLiteral("<p><time datetime=\"%1\">%1</time></p>")
                    .arg(escapeHtml(formatDateTime(published_at)));
    html << paragraphs;
    html << QStringLiteral("</body>") << QStringLiteral("</html>");
    return html.join("\n") + "\n";
}
}
