#include "postedit.h"
#include "atprotocol/lexicons_func_unknown.h"
#include "util/qstringex.h"

#include <QList>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>

namespace PostEdit {

namespace {

const QString TYPE_IMAGES = QStringLiteral("app.bsky.embed.images");
const QString TYPE_GALLERY = QStringLiteral("app.bsky.embed.gallery");
const QString TYPE_RECORD_WITH_MEDIA = QStringLiteral("app.bsky.embed.recordWithMedia");

// 本文での範囲(QStringの位置)
struct Range
{
    int start;
    int length;
};

// ファセットが指している文字列
struct Target
{
    bool valid;
    bool is_tag;
    Range range;
    QString text;
};

QSet<QString> &unconfirmedUris()
{
    static QSet<QString> uris;
    return uris;
}

bool isAsciiWord(const QChar &c)
{
    return c.unicode() < 0x80 && (c.isLetterOrNumber() || c == '_');
}

QChar charAt(const QString &text, int pos)
{
    return (pos >= 0 && pos < text.length()) ? text.at(pos) : QChar();
}

int toBytePosition(const QString &text, int pos)
{
    return static_cast<int>(text.left(pos).toUtf8().size());
}

Target toTarget(const QString &text, const QJsonObject &facet)
{
    Target target = { false, false, { 0, 0 }, QString() };
    const QByteArray bytes = text.toUtf8();
    const QJsonObject index = facet.value("index").toObject();
    const int start = index.value("byteStart").toInt(-1);
    const int end = index.value("byteEnd").toInt(-1);
    const auto isCharBoundary = [&bytes](int pos) {
        return pos == bytes.size() || (static_cast<uchar>(bytes.at(pos)) & 0xC0) != 0x80;
    };
    if (start < 0 || end <= start || end > bytes.size() || !isCharBoundary(start)
        || !isCharBoundary(end)) {
        return target;
    }
    target.valid = true;
    target.text = QString::fromUtf8(bytes.mid(start, end - start));
    target.range.start = static_cast<int>(QString::fromUtf8(bytes.left(start)).length());
    target.range.length = static_cast<int>(target.text.length());
    const QJsonArray features = facet.value("features").toArray();
    target.is_tag =
            std::any_of(features.constBegin(), features.constEnd(), [](const QJsonValue &v) {
                return v.toObject().value("$type").toString()
                        == QStringLiteral("app.bsky.richtext.facet#tag");
            });
    return target;
}

// 直前の文字とつながって、より長い語の一部になっているか
bool continuesBefore(const QString &text, const Range &range, bool is_tag)
{
    const QChar c = charAt(text, range.start - 1);
    if (c.isNull())
        return false;
    return isAsciiWord(c) || c == '/' || (!is_tag && (c == '.' || c == '@' || c == '-'));
}

// 直後の文字とつながって、より長い語の一部になっているか
bool continuesAfter(const QString &text, const Range &range, bool is_tag)
{
    const int end = range.start + range.length;
    const QChar c = charAt(text, end);
    if (c.isNull())
        return false;
    if (is_tag)
        return c.isLetterOrNumber() || c.isSurrogate() || c.isMark() || c == '_';
    return isAsciiWord(c)
            || (QStringLiteral("/?&=#%-~@:.").contains(c) && isAsciiWord(charAt(text, end + 1)));
}

// 元の本文でも同じ文字とつながっていた場合は、同じ語とみなす
bool isSameWord(const Target &target, const QString &old_text, const QString &text,
                const Range &range)
{
    const int old_end = target.range.start + target.range.length;
    const bool same_before =
            charAt(old_text, target.range.start - 1) == charAt(text, range.start - 1);
    const bool same_after = charAt(old_text, old_end) == charAt(text, range.start + range.length);
    return (same_before || !continuesBefore(text, range, target.is_tag))
            && (same_after || !continuesAfter(text, range, target.is_tag));
}

QList<int> findPositions(const Target &target, const QString &old_text, const QString &text)
{
    QList<int> positions;
    int pos = static_cast<int>(text.indexOf(target.text));
    while (pos >= 0) {
        const Range range = { pos, target.range.length };
        const bool found = isSameWord(target, old_text, text, range);
        if (found) {
            positions.append(pos);
        }
        pos = static_cast<int>(text.indexOf(target.text, pos + (found ? target.range.length : 1)));
    }
    return positions;
}

// 編集後の本文での位置。見つからないときは-1
int findNewPosition(const Target &target, const QList<Target> &targets, const QString &old_text,
                    const QString &new_text)
{
    const QList<int> old_positions = findPositions(target, old_text, old_text);
    const QList<int> new_positions = findPositions(target, old_text, new_text);
    const int old_order = static_cast<int>(old_positions.indexOf(target.range.start));
    if (old_order >= 0 && old_positions.count() == new_positions.count()) {
        return new_positions.at(old_order);
    }
    // 同じ文字列が増減したときは、ファセットの出現順に対応させる
    const int order = static_cast<int>(
            std::count_if(targets.constBegin(), targets.constEnd(), [&target](const Target &t) {
                return t.valid && t.text == target.text && t.range.start < target.range.start;
            }));
    return new_positions.value(order, -1);
}

QList<Target> toTargets(const QString &text, const QJsonArray &facets)
{
    QList<Target> targets;
    for (const auto &facet : facets) {
        targets.append(toTarget(text, facet.toObject()));
    }
    return targets;
}

// 投稿時にリンクなどになる文字列のうち、ファセットがないもの
// 文字列の検出はLexiconsTypeUnknown::makeFacets()に合わせる
QStringList textsWithoutFacet(const QString &text, const QJsonArray &facets)
{
    const QRegularExpression rx(
            QString("(?:%1)|(?:%2)|(?:%3)|(?:%4)")
                    .arg(REG_EXP_URL, REG_EXP_MENTION, REG_EXP_HASH_TAG, REG_EXP_STOCK_TICKER));
    const QList<Target> targets = toTargets(text, facets);

    QStringList texts;
    QRegularExpressionMatch match = rx.match(text);
    while (match.hasMatch() && match.capturedLength() > 0) {
        const QString captured = match.captured();
        const QString trimmed = captured.trimmed();
        const int offset = static_cast<int>(captured.indexOf(trimmed));
        const int start = static_cast<int>(match.capturedStart()) + offset;
        const int end = start + static_cast<int>(trimmed.length());
        const bool linked =
                std::any_of(targets.constBegin(), targets.constEnd(), [=](const Target &t) {
                    return t.valid && t.range.start < end && start < t.range.start + t.range.length;
                });
        if (!linked && !trimmed.isEmpty()) {
            texts.append(trimmed);
        }
        // 後ろの空白は次のタグの区切りになる
        match = rx.match(text, qMax(end, static_cast<int>(match.capturedStart()) + 1));
    }
    return texts;
}

// 画像の配列のキー。画像がなければ空
QString imagesKey(const QJsonObject &embed)
{
    const QString type = embed.value("$type").toString();
    if (type == TYPE_IMAGES)
        return QStringLiteral("images");
    if (type == TYPE_GALLERY)
        return QStringLiteral("items");
    return QString();
}

QJsonObject mediaEmbed(const QJsonObject &record)
{
    const QJsonObject embed = record.value("embed").toObject();
    return embed.value("$type").toString() == TYPE_RECORD_WITH_MEDIA
            ? embed.value("media").toObject()
            : embed;
}

QJsonObject replaceAlts(const QJsonObject &record, const QStringList &alts)
{
    QJsonObject media = mediaEmbed(record);
    const QString key = imagesKey(media);
    if (key.isEmpty())
        return record;

    const QJsonArray images = media.value(key).toArray();
    QJsonArray new_images;
    for (int i = 0; i < images.count(); i++) {
        QJsonObject image = images.at(i).toObject();
        if (i < alts.count() && image.value("alt").toString() != alts.at(i)) {
            image.insert("alt", alts.at(i));
        }
        new_images.append(image);
    }
    media.insert(key, new_images);

    QJsonObject embed = record.value("embed").toObject();
    if (embed.value("$type").toString() == TYPE_RECORD_WITH_MEDIA) {
        embed.insert("media", media);
    } else {
        embed = media;
    }
    QJsonObject new_record = record;
    new_record.insert("embed", embed);
    return new_record;
}

}

qint64 remainingTime(const QString &indexed_at, const QDateTime &now)
{
    const QDateTime indexed_time = QDateTime::fromString(indexed_at, Qt::ISODateWithMs);
    if (!indexed_time.isValid())
        return 0;
    return qMax(static_cast<qint64>(0),
                now.msecsTo(indexed_time.addMSecs(EDIT_WINDOW_MSEC - DEADLINE_MARGIN_MSEC)));
}

FacetUpdate updateFacets(const QString &old_text, const QJsonArray &facets, const QString &new_text)
{
    FacetUpdate update;
    const QList<Target> targets = toTargets(old_text, facets);
    for (int i = 0; i < facets.count(); i++) {
        const Target &target = targets.at(i);
        if (!target.valid) {
            update.valid = false;
            continue;
        }
        const int pos = findNewPosition(target, targets, old_text, new_text);
        if (pos < 0) {
            update.missing.append(target.text);
            continue;
        }
        QJsonObject facet = facets.at(i).toObject();
        QJsonObject index = facet.value("index").toObject();
        index.insert("byteStart", toBytePosition(new_text, pos));
        index.insert("byteEnd", toBytePosition(new_text, pos + target.range.length));
        facet.insert("index", index);
        update.facets.append(facet);
    }
    return update;
}

QStringList unlinkedTexts(const QString &old_text, const QJsonArray &facets,
                          const QString &new_text)
{
    QStringList texts =
            textsWithoutFacet(new_text, updateFacets(old_text, facets, new_text).facets);
    // 元からリンクになっていないものは除く
    for (const auto &text : textsWithoutFacet(old_text, facets)) {
        texts.removeOne(text);
    }
    texts.removeDuplicates();
    return texts;
}

QStringList languages(const QJsonObject &record)
{
    QStringList langs;
    for (const auto &lang : record.value("langs").toArray()) {
        langs.append(lang.toString());
    }
    return langs;
}

QStringList imageAlts(const QJsonObject &record)
{
    const QJsonObject media = mediaEmbed(record);
    const QString key = imagesKey(media);
    QStringList alts;
    if (!key.isEmpty()) {
        for (const auto &image : media.value(key).toArray()) {
            alts.append(image.toObject().value("alt").toString());
        }
    }
    return alts;
}

EditedRecord makeRecord(const QJsonObject &original, const QString &text, const QStringList &langs,
                        const QStringList &alts)
{
    EditedRecord result;
    QJsonObject record = original;
    const QString old_text = original.value("text").toString();

    if (text != old_text) {
        if (QStringEx(text).length() > MAX_TEXT_LENGTH || text.toUtf8().size() > MAX_TEXT_BYTES
            || (text.trimmed().isEmpty() && !original.contains("embed"))) {
            result.error_code = ERROR_INVALID;
            return result;
        }
        record.insert("text", text);
        if (original.contains("facets")) {
            const FacetUpdate update =
                    updateFacets(old_text, original.value("facets").toArray(), text);
            if (!update.valid || !update.missing.isEmpty()) {
                result.error_code = ERROR_FACET_CHANGED;
                return result;
            }
            record.insert("facets", update.facets);
        }
    }
    if (langs != languages(original)) {
        if (langs.isEmpty()) {
            record.remove("langs");
        } else {
            record.insert("langs", QJsonArray::fromStringList(langs));
        }
    }
    record = replaceAlts(record, alts);

    if (record == original) {
        result.error_code = ERROR_INVALID;
        return result;
    }
    result.record = record;
    return result;
}

void addUnconfirmed(const QString &uri)
{
    unconfirmedUris().insert(uri);
}

bool isUnconfirmed(const QString &uri)
{
    return unconfirmedUris().contains(uri);
}

}
