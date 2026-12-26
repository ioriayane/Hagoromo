#ifndef REALTIMEFEEDLISTMODEL_H
#define REALTIMEFEEDLISTMODEL_H

#include "timeline/timelinelistmodel.h"
#include "realtime/firehosereceiver.h"

#include <QSet>
#include <QTimer>

class RealtimeFeedListModel : public TimelineListModel
{
    Q_OBJECT

    Q_PROPERTY(QString selectorJson READ selectorJson WRITE setSelectorJson NOTIFY
                       selectorJsonChanged FINAL)
    Q_PROPERTY(bool receiving READ receiving WRITE setReceiving NOTIFY receivingChanged FINAL)
public:
    explicit RealtimeFeedListModel(QObject *parent = nullptr);
    ~RealtimeFeedListModel();

    Q_INVOKABLE bool getLatest();
    Q_INVOKABLE bool getNext();
    Q_INVOKABLE bool repost(int row);
    Q_INVOKABLE bool like(int row);
    Q_INVOKABLE bool bookmark(int row);

    QString selectorJson() const;
    void setSelectorJson(const QString &newSelectorJson);
    bool receiving() const;
    void setReceiving(bool newReceiving);

signals:
    void selectorJsonChanged();
    void receivingChanged();

protected:
    void replaceCid(const QString &old_cid, const QString &new_cid) override;
    void applyReloadedPost(const AtProtocolType::AppBskyFeedDefs::PostView &post) override;

private:
    bool setupSelector();
    void restartSelector();
    void getFollowing();
    void getFollowers();
    void getListMembers();
    void finishGetting(RealtimeFeed::AbstractPostSelector *selector);
    void abortGetting();
    void copyFollows(const QList<AtProtocolType::AppBskyActorDefs::ProfileView> &follows,
                     bool is_following);
    void copyListMembers(const QString &list_uri,
                         const QList<AtProtocolType::AppBskyGraphDefs::ListItemView> &items);
    void getQueuedPosts();
    void updateReceivedPost(const AtProtocolType::AppBskyFeedDefs::FeedViewPost &view_post,
                            const qint64 fetched_time);
    void updateReactionCount(const QString &cid, TimelineListModel::TimelineListModelRoles role,
                             bool increment);
    void flushReactionCounts();
    bool isReactionCountIncluded(const QString &cid, const QString &time) const;
    QString listedCid(const RealtimeFeed::OperationInfo &info) const;
    void receiveEditedPost(const RealtimeFeed::OperationInfo &info);
    bool needsReloadEditedPost(const QString &uri) const;
    void scheduleReloadEditedPost(const QString &uri, int attempt);
    void reloadEditedPost(const QString &uri, int attempt);
    void onCatchingUpChanged(bool catching_up);
    void appendBackfillPosts(const QList<RealtimeFeed::OperationInfo> &infos);
    void flushBackfillPosts();

    bool m_runningCue;
    QList<RealtimeFeed::OperationInfo> m_cueGetPosts;
    // さかのぼり受信で追いつくまでの間に選択されたポスト(新しいものから上限件数まで)
    QList<RealtimeFeed::OperationInfo> m_backfillPosts;
    QList<RealtimeFeed::UserInfo> m_followings;
    QList<RealtimeFeed::UserInfo> m_followers;
    QMap<QString, QList<RealtimeFeed::UserInfo>> m_list_members; // QMap<list_uri, List<UserInfo>>
    QStringList m_get_list_cue;

    QString m_cursor;
    QString m_selectorJson;
    // 条件を変えてセレクターを作り直すたびに増やし、古いセレクターの通知や取得結果を捨てる
    int m_selectorGeneration;
    bool m_receiving;

    // like/repostカウントの更新頻度が高い場合にdataChangedの発行回数を間引くための仕組み
    // (件数はイベント受信時に即時反映し、GUIへの通知のみタイマーでまとめて行う)
    QTimer m_reactionFlushTimer;
    QHash<QString, QSet<int>> m_dirtyReactionCountRoles; // QHash<cid, roles>
    // ポストを取得した時刻。これより前のリアクションは取得したカウントに含まれている
    // (さかのぼり受信で過去のリアクションを二重にカウントしないようにする)
    QHash<QString, qint64> m_postFetchedTime; // QHash<cid, msecs since epoch>

    // 受信したポストの編集
    // (AppViewへの反映が遅れたときの再取得と、取得待ちの間に編集されたポストの確認に使う)
    struct EditedPost
    {
        QString cid; // 編集後のcid
        qint64 edited_time = 0; // 編集された時刻(msecs since epoch)
        qint64 received_time = 0; // 受信した時刻(msecs since epoch)
    };
    QHash<QString, EditedPost> m_editedPosts; // QHash<uri, EditedPost>
};

#endif // REALTIMEFEEDLISTMODEL_H
