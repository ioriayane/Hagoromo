#ifndef SCHEDULEDPOSTOPERATOR_H
#define SCHEDULEDPOSTOPERATOR_H

#include "atprotocol/accessatprotocol.h"
#include "atprotocol/lexicons.h"
#include "extension/app/chronosky/appchronoskyschedulecreatepost.h"
#include "operation/recordoperator.h"

#include <QDateTime>
#include <QObject>

// Chronoskyで投稿を予約する
class ScheduledPostOperator : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool running READ running WRITE setRunning NOTIFY runningChanged)
    Q_PROPERTY(QString progressMessage READ progressMessage WRITE setProgressMessage NOTIFY
                       progressMessageChanged)

    // app.chronosky.plan.getUsageの結果
    Q_PROPERTY(bool usageLoaded READ usageLoaded NOTIFY usageChanged)
    Q_PROPERTY(QString planName READ planName NOTIFY usageChanged)
    Q_PROPERTY(int pendingPostsCount READ pendingPostsCount NOTIFY usageChanged)
    Q_PROPERTY(int pendingPostsLimit READ pendingPostsLimit NOTIFY usageChanged)
    Q_PROPERTY(int monthlyPostsCount READ monthlyPostsCount NOTIFY usageChanged)
    Q_PROPERTY(int monthlyPostsLimit READ monthlyPostsLimit NOTIFY usageChanged)
    Q_PROPERTY(int maxScheduleDays READ maxScheduleDays NOTIFY usageChanged)
    Q_PROPERTY(int maxImagesPerPost READ maxImagesPerPost NOTIFY usageChanged)
    Q_PROPERTY(bool threadPosts READ threadPosts NOTIFY usageChanged)
    Q_PROPERTY(int threadPostsLimit READ threadPostsLimit NOTIFY usageChanged)

    // スケジューラの認可の状態(getUsageとcreatePostの応答のschedulerAuthorization)
    Q_PROPERTY(bool schedulerAuthorizationKnown READ schedulerAuthorizationKnown NOTIFY
                       schedulerAuthorizationChanged)
    Q_PROPERTY(
            bool schedulerAuthorized READ schedulerAuthorized NOTIFY schedulerAuthorizationChanged)
    Q_PROPERTY(QDateTime schedulerAuthorizationExpiresAt READ schedulerAuthorizationExpiresAt NOTIFY
                       schedulerAuthorizationChanged)
    Q_PROPERTY(QString schedulerAuthorizationUrl READ schedulerAuthorizationUrl NOTIFY
                       schedulerAuthorizationChanged)

public:
    explicit ScheduledPostOperator(QObject *parent = nullptr);

    // 予約時刻は現在から5分以上先である必要がある(Chronoskyの仕様)
    static const int SCHEDULE_MIN_SECONDS = 5 * 60;
    // 通常の投稿と同じく1ポストあたりの画像は10枚まで
    static const int EMBED_IMAGES_MAX = 10;
    // app.chronosky.schedule.createPostのpostsの上限
    static const int THREAD_POSTS_MAX = 25;

    AtProtocolInterface::AccountData account() const;
    Q_INVOKABLE void setAccount(const QString &uuid);
    Q_INVOKABLE void setText(const QString &text);
    Q_INVOKABLE void setReply(const QString &parent_cid, const QString &parent_uri,
                              const QString &root_cid, const QString &root_uri);
    Q_INVOKABLE void setQuote(const QString &cid, const QString &uri);
    Q_INVOKABLE void setImages(const QStringList &images, const QStringList &alts);
    Q_INVOKABLE void setPostLanguages(const QStringList &langs);
    // サムネイルはChronoskyが公開時に取得するので画像のURLを渡す
    Q_INVOKABLE void setExternalLink(const QString &uri, const QString &title,
                                     const QString &description, const QString &thumb_url);
    // フィードやリストのリンクは引用として予約する
    Q_INVOKABLE void setFeedGeneratorLink(const QString &uri, const QString &cid);
    Q_INVOKABLE void setSelfLabels(const QStringList &labels);
    Q_INVOKABLE void setThreadGate(const QString &type, const QStringList &rules);
    Q_INVOKABLE void setPostGate(const bool quote_enabled, const QStringList &uris);
    Q_INVOKABLE void setScheduledAt(const QDateTime &scheduled_at);
    Q_INVOKABLE void clear();

    Q_INVOKABLE void loadUsage();
    Q_INVOKABLE void schedule();

    // 予約できるか確認する。問題がなければ空文字を返す
    Q_INVOKABLE QString checkSchedule(const QDateTime &scheduled_at, int image_count) const;
    QString checkScheduleAt(const QDateTime &scheduled_at, int image_count,
                            const QDateTime &now) const;
    // 予約日時だけを確認する(予約済みの投稿の編集用)
    Q_INVOKABLE QString checkScheduledTime(const QDateTime &scheduled_at) const;
    QString checkScheduledTimeAt(const QDateTime &scheduled_at, const QDateTime &now) const;
    // スケジューラの認可を確認する。警告がなければ空文字を返す(送信は止めない)
    // scheduled_atが無効なときは未認可かどうかだけを確認する
    Q_INVOKABLE QString checkSchedulerAuthorization(const QDateTime &scheduled_at) const;
    Q_INVOKABLE QString checkMessage(const QString &code) const;

    int imagesPerPost() const;
    int threadPostCount(int image_count) const;
    // 画像の枚数に合わせて1件または複数件(スレッド)のポストに分ける
    QList<AtProtocolInterface::ChronoskyThreadPostData>
    makeThreadPosts(const QList<AtProtocolType::Blob> &blobs) const;
    // Chronoskyのエラーに上限と現在の値を加えたメッセージを作る
    static QString makeErrorMessage(const QString &message, const QString &reply_json);

    void setUsage(const AtProtocolType::AppChronoskyPlanGetUsage::CurrentPlan &plan,
                  const AtProtocolType::AppChronoskyPlanGetUsage::PlanLimits &limits,
                  const AtProtocolType::AppChronoskyPlanGetUsage::UsageStats &usage);
    // known: 応答にschedulerAuthorizationがあったか
    void setSchedulerAuthorization(
            bool known,
            const AtProtocolType::AppChronoskyPlanGetUsage::SchedulerAuthorization &authorization);

    bool running() const;
    void setRunning(bool newRunning);
    QString progressMessage() const;
    void setProgressMessage(const QString &newProgressMessage);
    bool usageLoaded() const;
    QString planName() const;
    int pendingPostsCount() const;
    int pendingPostsLimit() const;
    int monthlyPostsCount() const;
    int monthlyPostsLimit() const;
    int maxScheduleDays() const;
    int maxImagesPerPost() const;
    bool threadPosts() const;
    int threadPostsLimit() const;
    bool schedulerAuthorizationKnown() const;
    bool schedulerAuthorized() const;
    QDateTime schedulerAuthorizationExpiresAt() const;
    QString schedulerAuthorizationUrl() const;

signals:
    void errorOccurred(const QString &code, const QString &message);
    void finished(bool success, const QString &id, const QDateTime &scheduled_at);
    void finishedLoadUsage(bool success);
    void runningChanged();
    void progressMessageChanged();
    void usageChanged();
    void schedulerAuthorizationChanged();

private:
    void uploadBlob(std::function<void(bool)> callback);
    void createPost();
    void failSchedule(const QString &code, const QString &message);
    // 応答のJSONからスケジューラの認可の状態を読む
    void updateSchedulerAuthorization(const QString &reply_json);
    bool makeThreadGateRules(AtProtocolType::ThreadGateType &type,
                             QList<AtProtocolType::ThreadGateAllow> &rules) const;

    AtProtocolInterface::AccountData m_account;
    QString m_text;
    AtProtocolType::ComAtprotoRepoStrongRef::Main m_replyParent;
    AtProtocolType::ComAtprotoRepoStrongRef::Main m_replyRoot;
    AtProtocolType::ComAtprotoRepoStrongRef::Main m_embedQuote;
    QList<EmbedImage> m_embedImages;
    QList<AtProtocolType::Blob> m_embedImageBlobs;
    int m_embedImagesTotal;
    QStringList m_postLanguages;
    QString m_externalLinkUri;
    QString m_externalLinkTitle;
    QString m_externalLinkDescription;
    QString m_externalLinkThumbUrl;
    QStringList m_selfLabels;
    QString m_threadGateType;
    QStringList m_threadGateRules;
    bool m_disableQuotePosts;
    QDateTime m_scheduledAt;

    bool m_usageLoaded;
    AtProtocolType::AppChronoskyPlanGetUsage::CurrentPlan m_plan;
    AtProtocolType::AppChronoskyPlanGetUsage::PlanLimits m_limits;
    AtProtocolType::AppChronoskyPlanGetUsage::UsageStats m_usage;

    bool m_schedulerAuthorizationKnown;
    AtProtocolType::AppChronoskyPlanGetUsage::SchedulerAuthorization m_schedulerAuthorization;

    bool m_running;
    QString m_progressMessage;
};

#endif // SCHEDULEDPOSTOPERATOR_H
