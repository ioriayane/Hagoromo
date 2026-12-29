#ifndef APPCHRONOSKYSCHEDULEUPDATEPOST_H
#define APPCHRONOSKYSCHEDULEUPDATEPOST_H

#include "atprotocol/accessatprotocol.h"

#include <QDateTime>

namespace AtProtocolInterface {

// 予約中(PENDING)の投稿の本文と予約日時を変更する(PDS経由でChronoskyへ送る)
class AppChronoskyScheduleUpdatePost : public AccessAtProtocol
{
public:
    explicit AppChronoskyScheduleUpdatePost(QObject *parent = nullptr);

    // textが空、またはscheduled_atが無効な値のときは、その項目を変更しない
    void updatePost(const QString &id, const QString &text, const QDateTime &scheduled_at);

    const AtProtocolType::AppChronoskyScheduleListPosts::ScheduledPost &scheduledPost() const;

private:
    virtual bool parseJson(bool success, const QString reply_json);

    AtProtocolType::AppChronoskyScheduleListPosts::ScheduledPost m_post;
};

}

#endif // APPCHRONOSKYSCHEDULEUPDATEPOST_H
