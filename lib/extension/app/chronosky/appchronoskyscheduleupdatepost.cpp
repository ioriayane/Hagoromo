#include "appchronoskyscheduleupdatepost.h"
#include "appchronoskyschedulecreatepost.h"
#include "atprotocol/lexicons_func.h"

#include <QJsonDocument>
#include <QJsonObject>

namespace AtProtocolInterface {

AppChronoskyScheduleUpdatePost::AppChronoskyScheduleUpdatePost(QObject *parent)
    : AccessAtProtocol { parent }
{
}

void AppChronoskyScheduleUpdatePost::updatePost(const QString &id, const QString &text,
                                                const QDateTime &scheduled_at)
{
    appendRawHeader(QStringLiteral("atproto-proxy"),
                    QStringLiteral("did:web:api.chronosky.app#scheduler_api"));

    QJsonObject json_obj;
    json_obj.insert(QStringLiteral("id"), id);
    if (!text.isEmpty()) {
        json_obj.insert(QStringLiteral("text"), text);
    }
    if (scheduled_at.isValid()) {
        json_obj.insert(QStringLiteral("scheduledAt"),
                        AppChronoskyScheduleCreatePost::toScheduledAtString(scheduled_at));
    }

    post(QStringLiteral("xrpc/app.chronosky.schedule.updatePost"),
         QJsonDocument(json_obj).toJson(QJsonDocument::Compact));
}

const AtProtocolType::AppChronoskyScheduleListPosts::ScheduledPost &
AppChronoskyScheduleUpdatePost::scheduledPost() const
{
    return m_post;
}

bool AppChronoskyScheduleUpdatePost::parseJson(bool success, const QString reply_json)
{
    const QJsonObject json = QJsonDocument::fromJson(reply_json.toUtf8()).object();
    if (!json.value(QStringLiteral("post")).isObject()) {
        return false;
    }
    AtProtocolType::AppChronoskyScheduleListPosts::copyScheduledPost(
            json.value(QStringLiteral("post")).toObject(), m_post);
    return success;
}

}
