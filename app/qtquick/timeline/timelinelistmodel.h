#ifndef TIMELINELISTMODEL_H
#define TIMELINELISTMODEL_H

#include "atprotocol/lexicons.h"
#include "atprotocol/app/bsky/feed/appbskyfeedgettimeline.h"
#include "atpabstractlistmodel.h"

#include <QAbstractListModel>
#include <QObject>

struct ThreadConnector
{
    bool top = false;
    bool bottom = false;
};

class TimelineListModel : public AtpAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(bool visibleReplyToUnfollowedUsers READ visibleReplyToUnfollowedUsers WRITE
                       setVisibleReplyToUnfollowedUsers NOTIFY visibleReplyToUnfollowedUsersChanged)
    Q_PROPERTY(bool visibleRepostOfOwn READ visibleRepostOfOwn WRITE setVisibleRepostOfOwn NOTIFY
                       visibleRepostOfOwnChanged)
    Q_PROPERTY(bool visibleRepostOfFollowingUsers READ visibleRepostOfFollowingUsers WRITE
                       setVisibleRepostOfFollowingUsers NOTIFY visibleRepostOfFollowingUsersChanged)
    Q_PROPERTY(bool visibleRepostOfUnfollowingUsers READ visibleRepostOfUnfollowingUsers WRITE
                       setVisibleRepostOfUnfollowingUsers NOTIFY
                               visibleRepostOfUnfollowingUsersChanged)
    Q_PROPERTY(bool visibleRepostOfMine READ visibleRepostOfMine WRITE setVisibleRepostOfMine NOTIFY
                       visibleRepostOfMineChanged)
    Q_PROPERTY(bool visibleRepostByMe READ visibleRepostByMe WRITE setVisibleRepostByMe NOTIFY
                       visibleRepostByMeChanged)

public:
    explicit TimelineListModel(QObject *parent = nullptr);
    ~TimelineListModel();

    // モデルで提供する項目のルールID的な（QML側へ公開するために大文字で始めること）
    enum TimelineListModelRoles {
        ModelData = Qt::UserRole + 1,
        CidRole,
        UriRole,
        DidRole,
        DisplayNameRole,
        HandleRole,
        AvatarRole,
        AuthorLabelsRole,
        AuthorLabelIconsRole,
        AuthorVerificationStateRole,
        AuthorLiveIsActiveRole,
        MutedRole,
        RecordTextRole,
        RecordTextPlainRole,
        RecordTextTranslationRole,
        ReplyCountRole,
        RepostCountRole,
        QuoteCountRole,
        LikeCountRole,
        BookmarkCountRole,
        ViewCountRole,
        ReplyDisabledRole,
        QuoteDisabledRole,
        IndexedAtRole,
        IndexedAtLongRole,
        IsEditedRole,
        EmbedImagesRole,
        EmbedImagesFullRole,
        EmbedImagesAltRole,
        EmbedImagesRatioRole,

        IsRepostedRole,
        IsLikedRole,
        IsBookmarkedRole,
        PinnedRole,
        PinnedByMeRole,
        ThreadMutedRole,
        RepostedUriRole,
        LikedUriRole,

        RunningRepostRole,
        RunningLikeRole,
        RunningBookmarkRole,
        RunningdeletePostRole,
        RunningPostPinningRole,
        RunningOtherPrcessingRole,
        RunningSkyblurPostTextRole,
        RunningVoteToPollRole,

        HasQuoteRecordRole,
        QuoteRecordIsMineRole,
        QuoteRecordCidRole,
        QuoteRecordUriRole,
        QuoteRecordDisplayNameRole,
        QuoteRecordHandleRole,
        QuoteRecordAvatarRole,
        QuoteRecordRecordTextRole,
        QuoteRecordIndexedAtRole,
        QuoteRecordIsEditedRole,
        QuoteRecordEmbedImagesRole,
        QuoteRecordEmbedImagesFullRole,
        QuoteRecordEmbedImagesAltRole,
        QuoteRecordDetatchedRole,
        QuoteRecordBlockedRole,
        QuoteRecordBlockedStatusRole,
        QuoteRecordHasVideoRole,
        QuoteRecordVideoPlaylistRole,
        QuoteRecordVideoThumbRole,
        QuoteRecordVideoAltRole,

        HasVideoRole,
        VideoPlaylistRole,
        VideoThumbRole,
        VideoAltRole,

        HasExternalLinkRole,
        ExternalLinkUriRole,
        ExternalLinkTitleRole,
        ExternalLinkDescriptionRole,
        ExternalLinkThumbRole,
        ExternalLinkStandardDocumentUriRole,

        HasFeedGeneratorRole,
        FeedGeneratorUriRole,
        FeedGeneratorCreatorHandleRole,
        FeedGeneratorDisplayNameRole,
        FeedGeneratorLikeCountRole,
        FeedGeneratorAvatarRole,

        HasListLinkRole,
        ListLinkUriRole,
        ListLinkCreatorHandleRole,
        ListLinkDisplayNameRole,
        ListLinkDescriptionRole,
        ListLinkAvatarRole,

        HasReplyRole,
        ReplyRootCidRole,
        ReplyRootUriRole,
        ReplyParentDisplayNameRole,
        ReplyParentHandleRole,
        IsRepostedByRole,
        RepostedByDisplayNameRole,
        RepostedByHandleRole,

        HasPollRole,
        PollUriRole,
        PollCidRole,
        PollOptionsRole,
        PollCountOfOptionsRole,
        PollIndexOfOptionsRole,
        PollIsMineRole,
        PollMyVoteRole,
        PollTotalVotesRole,
        PollIsEndedRole,
        PollRemainTimeRole,

        UserFilterMatchedRole,
        UserFilterMessageRole,
        ContentFilterMatchedRole,
        ContentFilterMessageRole,
        ContentMediaFilterMatchedRole,
        ContentMediaFilterMessageRole,
        QuoteFilterMatchedRole,

        ThreadGateUriRole,
        ThreadGateTypeRole,
        ThreadGateRulesRole,

        ReasonRepostedCidRole,
        ReasonRepostedUriRole,

        LabelsRole,
        LabelIconsRole,
        LanguagesRole,
        TagsRole,
        ViaRole,
        CreatedAtRole,
        IsArchivedRole,

        ThreadConnectedRole,
        ThreadConnectorTopRole,
        ThreadConnectorBottomRole,

        HasSkyblurLinkRole,
        SkyblurPostTextRole,

        HasLongPostRole,
        LongPostRunningRole,
        LongPostFailedRole,
        LongPostTextRole,
        LongPostEditedRole,
        LongPostArticleUrlRole,
        LongPostImagesRole,
        LongPostImagesAltRole,
        LongPostImagesRatioRole,

        OpThreadPostIndexRole,
        OpThreadPostCountRole,
    };
    Q_ENUM(TimelineListModelRoles)

    Q_ENUM(QuoteRecordBlockedStatusType);

    int rowCount(const QModelIndex &parent = QModelIndex()) const;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const;

    Q_INVOKABLE QVariant item(int row, TimelineListModel::TimelineListModelRoles role) const;
    Q_INVOKABLE void update(int row, TimelineListModel::TimelineListModelRoles role,
                            const QVariant &value);
    virtual Q_INVOKABLE int indexOf(const QString &cid) const;
    virtual Q_INVOKABLE QString getRecordText(const QString &cid);
    virtual Q_INVOKABLE QString getOfficialUrl() const { return QString(); }
    virtual Q_INVOKABLE QString getItemOfficialUrl(int row) const;
    virtual QString getSkyblurPostUri(const QString &cid) const;
    virtual bool getLongPostSource(const QString &cid,
                                   AtProtocolType::AppBskyFeedPost::Main &record,
                                   QString &author_did) const;

    Q_INVOKABLE bool getLatest();
    Q_INVOKABLE bool getNext();
    Q_INVOKABLE bool deletePost(int row);
    Q_INVOKABLE bool repost(int row, bool do_count_up = true);
    Q_INVOKABLE bool like(int row, bool do_count_up = true);
    Q_INVOKABLE bool pin(int row);
    Q_INVOKABLE bool muteThread(int row);
    Q_INVOKABLE bool detachQuote(int row);
    Q_INVOKABLE bool bookmark(int row);
    // 投稿後の編集
    Q_INVOKABLE bool canEditPost(int row) const;
    Q_INVOKABLE QVariantMap editPostSource(int row) const;
    // 一覧にあるポストを取得し直す
    Q_INVOKABLE void reloadPost(const QString &uri);

    bool visibleReplyToUnfollowedUsers() const;
    void setVisibleReplyToUnfollowedUsers(bool newVisibleReplyToUnfollowedUser);
    bool visibleRepostOfOwn() const;
    void setVisibleRepostOfOwn(bool newVisibleRepostOfOwn);
    bool visibleRepostOfFollowingUsers() const;
    void setVisibleRepostOfFollowingUsers(bool newVisibleRepostOfFollowingUsers);
    bool visibleRepostOfUnfollowingUsers() const;
    void setVisibleRepostOfUnfollowingUsers(bool newVisibleRepostOfUnfollowingUsers);
    bool visibleRepostOfMine() const;
    void setVisibleRepostOfMine(bool newVisibleRepostOfMine);
    bool visibleRepostByMe() const;
    void setVisibleRepostByMe(bool newVisibleRepostByMe);

signals:
    void visibleReplyToUnfollowedUsersChanged();
    void visibleRepostOfOwnChanged();
    void visibleRepostOfFollowingUsersChanged();
    void visibleRepostOfUnfollowingUsersChanged();
    void visibleRepostOfMineChanged();
    void visibleRepostByMeChanged();
    void updatePin(const QString &uri);

public slots:
    void updatedPin(const QString &did, const QString &new_uri, const QString &old_uri);

protected:
    QHash<int, QByteArray> roleNames() const;
    virtual bool aggregateQueuedPosts(const QString &cid, const bool next = false);
    virtual bool aggregated(const QString &cid) const;
    virtual void finishedDisplayingQueuedPosts();
    virtual bool checkVisibility(const QString &cid);
    void copyFrom(const QList<AtProtocolType::AppBskyFeedDefs::FeedViewPost> &feed_view_post_list);
    void
    copyFromNext(const QList<AtProtocolType::AppBskyFeedDefs::FeedViewPost> &feed_view_post_list);
    QString getReferenceTime(const AtProtocolType::AppBskyFeedDefs::FeedViewPost &view_post);

    // ポストを編集するとuriは同じままcidが変わる
    // 一覧に同じポストの古い版があれば新しい版の行にする
    // 受け取ったポストが一覧にある版より古いときはfalseを返す(一覧に反映しないこと)
    bool acceptPostVersion(const AtProtocolType::AppBskyFeedDefs::PostView &post);
    // 一覧、または表示待ちのキューにあるか
    bool isListedCid(const QString &cid) const;
    // 同じuriの版を1行にまとめるか
    virtual bool mergesPostVersions() const;
    // cidで管理している情報を新しいcidに移す
    virtual void replaceCid(const QString &old_cid, const QString &new_cid);
    // 取得し直したポストの内容を、行の位置を変えずに一覧へ反映する
    // (acceptPostVersion()がtrueを返したポストに使うこと)
    virtual void applyReloadedPost(const AtProtocolType::AppBskyFeedDefs::PostView &post);

    virtual void updateExtendMediaFile(const QString &parent_cid);
    virtual bool hasPinnedPost() const;
    void getPinnedPost();
    virtual void removePinnedPost();

    void updateMuteThread(const QStringList &cids, bool new_value);

    QHash<QString, AtProtocolType::AppBskyFeedDefs::FeedViewPost> m_viewPostHash;
    QHash<QString, ThreadConnector> m_threadConnectorHash;
    QHash<QString, QString> m_uriCidHash; // QHash<uri, 一覧で使っているcid>

private:
    bool runningRepost(int row) const;
    void setRunningRepost(int row, bool running);
    bool runningLike(int row) const;
    void setRunningLike(int row, bool running);
    bool runningBookmark(int row) const;
    void setRunningBookmark(int row, bool running);
    bool runningdeletePost(int row) const;
    void setRunningdeletePost(int row, bool running);
    bool runningPostPinning(int row) const;
    void setRunningPostPinning(int row, bool running);
    bool runningOtherPrcessing(int row) const;
    void setRunningOtherPrcessing(int row, bool running);
    virtual bool runningSkyblurPostText(int row) const;
    virtual void setRunningSkyblurPostText(int row, bool running);
    virtual bool runningVoteToPoll(int row) const;
    virtual void setRunningVoteToPoll(int row, bool running);

    QHash<TimelineListModel::TimelineListModelRoles, AtpAbstractListModel::QuoteRecordRoles>
            m_toQuoteRecordRoles;
    QHash<TimelineListModel::TimelineListModelRoles, AtpAbstractListModel::LongPostRoles>
            m_toLongPostRoles;
    QHash<TimelineListModel::TimelineListModelRoles, AtpAbstractListModel::EmbedVideoRoles>
            m_toEmbedVideoRoles;
    QHash<TimelineListModel::TimelineListModelRoles, AtpAbstractListModel::ExternalLinkRoles>
            m_toExternalLinkRoles;
    QHash<TimelineListModel::TimelineListModelRoles, AtpAbstractListModel::FeedGeneratorRoles>
            m_toFeedGeneratorRoles;
    QHash<TimelineListModel::TimelineListModelRoles, AtpAbstractListModel::ListLinkRoles>
            m_toListLinkRoles;
    QHash<TimelineListModel::TimelineListModelRoles, AtpAbstractListModel::ThreadGateRoles>
            m_toThreadGateRoles;
    QHash<TimelineListModel::TimelineListModelRoles, AtpAbstractListModel::TokimekiPollRoles>
            m_toTokimekiPollRoles;

    bool m_visibleReplyToUnfollowedUsers;
    bool m_visibleRepostOfOwn;
    bool m_visibleRepostOfFollowingUsers;
    bool m_visibleRepostOfUnfollowingUsers;
    bool m_visibleRepostOfMine;
    bool m_visibleRepostByMe;
    QString m_runningRepostCid;
    QString m_runningLikeCid;
    QString m_runningBookmarkCid;
    QString m_runningDeletePostCid;
    QString m_runningPostPinningCid;
    QString m_runningOtherProcessingCid;
    QString m_runningSkyblurPostTextCid;
    QString m_runningVoteToPollCid;
};

#endif // TIMELINELISTMODEL_H
