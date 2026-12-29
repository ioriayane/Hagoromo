#ifndef APPCHRONOSKYSCHEDULECREATEPOST_H
#define APPCHRONOSKYSCHEDULECREATEPOST_H

#include "atprotocol/accessatprotocol.h"

#include <QDateTime>
#include <QJsonArray>

namespace AtProtocolInterface {

// app.chronosky.schedule.createPost#threadPostInputを作るための情報
struct ChronoskyThreadPostData
{
    QString text;
    QStringList langs;
    QStringList self_labels;
    // uploadBlobはAppChronoskyMediaUploadBlobで行ったもの
    QList<AtProtocolType::Blob> images;
    QString external_uri;
    QString external_title;
    QString external_description;
    // サムネイルはChronoskyが公開時に取得するのでURLで渡す
    QString external_thumb_url;
    AtProtocolType::ComAtprotoRepoStrongRef::Main quote;
};

// 投稿を予約する(PDS経由でChronoskyへ送る)
// facetsはChronoskyが公開時に本文から検出するので送らない
class AppChronoskyScheduleCreatePost : public AccessAtProtocol
{
public:
    explicit AppChronoskyScheduleCreatePost(QObject *parent = nullptr);

    // postsが2件以上のときはスレッドとして予約される
    void createPost(const QList<ChronoskyThreadPostData> &posts, const QDateTime &scheduled_at,
                    const AtProtocolType::ComAtprotoRepoStrongRef::Main &reply_parent,
                    const AtProtocolType::ComAtprotoRepoStrongRef::Main &reply_root,
                    const AtProtocolType::ThreadGateType thread_gate_type,
                    const QList<AtProtocolType::ThreadGateAllow> &thread_gate_rules,
                    const bool disable_quote_posts);

    const QString &id() const;
    const QString &scheduledAt() const;
    int postCount() const;

    static QString toScheduledAtString(const QDateTime &scheduled_at);
    QJsonObject makeThreadPostJsonObject(const ChronoskyThreadPostData &data);
    QJsonArray
    makeThreadGateRulesJsonArray(const AtProtocolType::ThreadGateType type,
                                 const QList<AtProtocolType::ThreadGateAllow> &allow_rules);

private:
    virtual bool parseJson(bool success, const QString reply_json);

    QString m_id;
    QString m_scheduledAt;
    int m_postCount;
};

}

#endif // APPCHRONOSKYSCHEDULECREATEPOST_H
