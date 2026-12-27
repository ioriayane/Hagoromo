#include "appchronoskyschedulecreatepost.h"
#include "atprotocol/lexicons_func_unknown.h"

#include <QJsonDocument>
#include <QJsonObject>

namespace AtProtocolInterface {

AppChronoskyScheduleCreatePost::AppChronoskyScheduleCreatePost(QObject *parent)
    : AccessAtProtocol { parent }, m_postCount(0)
{
}

void AppChronoskyScheduleCreatePost::createPost(
        const QList<ChronoskyThreadPostData> &posts, const QDateTime &scheduled_at,
        const AtProtocolType::ComAtprotoRepoStrongRef::Main &reply_parent,
        const AtProtocolType::ComAtprotoRepoStrongRef::Main &reply_root,
        const AtProtocolType::ThreadGateType thread_gate_type,
        const QList<AtProtocolType::ThreadGateAllow> &thread_gate_rules,
        const bool disable_quote_posts)
{
    appendRawHeader(QStringLiteral("atproto-proxy"),
                    QStringLiteral("did:web:api.chronosky.app#scheduler_api"));

    QJsonArray json_posts;
    for (const auto &post : posts) {
        json_posts.append(makeThreadPostJsonObject(post));
    }

    QJsonObject json_obj;
    json_obj.insert(QStringLiteral("posts"), json_posts);
    json_obj.insert(QStringLiteral("scheduledAt"), toScheduledAtString(scheduled_at));
    if (!reply_parent.uri.isEmpty() && !reply_parent.cid.isEmpty() && !reply_root.uri.isEmpty()
        && !reply_root.cid.isEmpty()) {
        QJsonObject json_root;
        json_root.insert(QStringLiteral("uri"), reply_root.uri);
        json_root.insert(QStringLiteral("cid"), reply_root.cid);
        QJsonObject json_parent;
        json_parent.insert(QStringLiteral("uri"), reply_parent.uri);
        json_parent.insert(QStringLiteral("cid"), reply_parent.cid);
        QJsonObject json_reply;
        json_reply.insert(QStringLiteral("root"), json_root);
        json_reply.insert(QStringLiteral("parent"), json_parent);
        json_obj.insert(QStringLiteral("replyTo"), json_reply);
    }
    if (thread_gate_type != AtProtocolType::ThreadGateType::Everybody) {
        // 誰もリプライできない場合は空の配列になる
        json_obj.insert(QStringLiteral("threadgateRules"),
                        makeThreadGateRulesJsonArray(thread_gate_type, thread_gate_rules));
    }
    if (disable_quote_posts) {
        json_obj.insert(QStringLiteral("disableQuotePosts"), true);
    }

    post(QStringLiteral("xrpc/app.chronosky.schedule.createPost"),
         QJsonDocument(json_obj).toJson(QJsonDocument::Compact));
}

const QString &AppChronoskyScheduleCreatePost::id() const
{
    return m_id;
}

const QString &AppChronoskyScheduleCreatePost::scheduledAt() const
{
    return m_scheduledAt;
}

int AppChronoskyScheduleCreatePost::postCount() const
{
    return m_postCount;
}

QString AppChronoskyScheduleCreatePost::toScheduledAtString(const QDateTime &scheduled_at)
{
    return scheduled_at.toUTC().toString(Qt::ISODateWithMs);
}

QJsonObject
AppChronoskyScheduleCreatePost::makeThreadPostJsonObject(const ChronoskyThreadPostData &data)
{
    QJsonObject json_post;
    json_post.insert(QStringLiteral("text"), data.text);

    if (!data.langs.isEmpty()) {
        json_post.insert(QStringLiteral("langs"), QJsonArray::fromStringList(data.langs));
    }

    QJsonObject json_media;
    if (!data.external_uri.isEmpty()) {
        // リンクカードと画像添付は排他(通常の投稿と同じ)
        QJsonObject json_external;
        json_external.insert(QStringLiteral("uri"), data.external_uri);
        json_external.insert(QStringLiteral("title"), data.external_title.left(300));
        json_external.insert(QStringLiteral("description"), data.external_description.left(1000));
        if (!data.external_thumb_url.isEmpty()) {
            json_external.insert(QStringLiteral("thumbUrl"), data.external_thumb_url);
        }
        json_media.insert(QStringLiteral("$type"), QStringLiteral("app.chronosky.embed.external"));
        json_media.insert(QStringLiteral("external"), json_external);
    } else if (!data.images.isEmpty()) {
        const bool gallery = (data.images.length() > 4);
        QJsonArray json_images;
        for (const auto &blob : data.images) {
            QJsonObject json_image;
            QJsonObject json_blob;
            setJsonBlob(blob, json_blob);
            json_image.insert(QStringLiteral("image"), json_blob);
            json_image.insert(QStringLiteral("alt"), blob.alt);
            QJsonObject json_aspect_ratio;
            setJsonAspectRatio(blob.aspect_ratio, json_aspect_ratio);
            if (!json_aspect_ratio.isEmpty()) {
                json_image.insert(QStringLiteral("aspectRatio"), json_aspect_ratio);
            }
            if (gallery) {
                json_image.insert(QStringLiteral("$type"),
                                  QStringLiteral("app.bsky.embed.gallery#image"));
            }
            json_images.append(json_image);
        }
        if (gallery) {
            json_media.insert(QStringLiteral("$type"), QStringLiteral("app.bsky.embed.gallery"));
            json_media.insert(QStringLiteral("items"), json_images);
        } else {
            json_media.insert(QStringLiteral("$type"), QStringLiteral("app.bsky.embed.images"));
            json_media.insert(QStringLiteral("images"), json_images);
        }
    }

    if (!data.quote.uri.isEmpty() && !data.quote.cid.isEmpty()) {
        QJsonObject json_quote;
        json_quote.insert(QStringLiteral("uri"), data.quote.uri);
        json_quote.insert(QStringLiteral("cid"), data.quote.cid);
        QJsonObject json_record;
        json_record.insert(QStringLiteral("$type"), QStringLiteral("app.bsky.embed.record"));
        json_record.insert(QStringLiteral("record"), json_quote);

        if (json_media.isEmpty()) {
            json_post.insert(QStringLiteral("embed"), json_record);
        } else {
            // app.bsky.embed.recordWithMediaのmediaはChronosky独自のリンクカードを受け付けない
            const bool chronosky_media = json_media.value(QStringLiteral("$type"))
                                                 .toString()
                                                 .startsWith(QStringLiteral("app.chronosky."));
            QJsonObject json_embed;
            json_embed.insert(QStringLiteral("$type"),
                              chronosky_media
                                      ? QStringLiteral("app.chronosky.embed.recordWithMedia")
                                      : QStringLiteral("app.bsky.embed.recordWithMedia"));
            json_embed.insert(QStringLiteral("record"), json_record);
            json_embed.insert(QStringLiteral("media"), json_media);
            json_post.insert(QStringLiteral("embed"), json_embed);
        }
    } else if (!json_media.isEmpty()) {
        json_post.insert(QStringLiteral("embed"), json_media);
    }

    if (!data.self_labels.isEmpty()) {
        QJsonArray json_values;
        for (const auto &label : data.self_labels) {
            QJsonObject json_value;
            json_value.insert(QStringLiteral("val"), label);
            json_values.append(json_value);
        }
        QJsonObject json_labels;
        json_labels.insert(QStringLiteral("$type"),
                           QStringLiteral("com.atproto.label.defs#selfLabels"));
        json_labels.insert(QStringLiteral("values"), json_values);
        json_post.insert(QStringLiteral("labels"), json_labels);
    }

    return json_post;
}

QJsonArray AppChronoskyScheduleCreatePost::makeThreadGateRulesJsonArray(
        const AtProtocolType::ThreadGateType type,
        const QList<AtProtocolType::ThreadGateAllow> &allow_rules)
{
    // threadgateレコードのallowと同じ形式
    return makeThreadGateJsonObject(QString(), type, allow_rules)
            .value(QStringLiteral("allow"))
            .toArray();
}

bool AppChronoskyScheduleCreatePost::parseJson(bool success, const QString reply_json)
{
    const QJsonObject json = QJsonDocument::fromJson(reply_json.toUtf8()).object();
    if (!json.value(QStringLiteral("id")).isString()) {
        return false;
    }
    AtProtocolType::LexiconsTypeUnknown::copyString(json.value(QStringLiteral("id")), m_id);
    AtProtocolType::LexiconsTypeUnknown::copyString(json.value(QStringLiteral("scheduledAt")),
                                                    m_scheduledAt);
    AtProtocolType::LexiconsTypeUnknown::copyInt(json.value(QStringLiteral("postCount")),
                                                 m_postCount);
    return success;
}

}
