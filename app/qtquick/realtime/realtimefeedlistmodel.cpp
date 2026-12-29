#include "realtimefeedlistmodel.h"

#include "atprotocol/app/bsky/feed/appbskyfeedgetposts.h"
#include "atprotocol/app/bsky/graph/appbskygraphgetfollows.h"
#include "atprotocol/app/bsky/graph/appbskygraphgetfollowers.h"
#include "atprotocol/app/bsky/graph/appbskygraphgetlist.h"
#include "content/postedit.h"

#include <QDateTime>

// さかのぼり受信で表示するポストの上限
#define BACKFILL_POSTS_MAX 100
// 受信したポストの編集を保持する時間(ms)
#define EDITED_POST_RETENTION_MSECS (5 * 60 * 1000)

namespace {
// 編集されたポストを取得するまでの待ち時間(ms)
// 2回目以降はAppViewに編集が反映されていなかったときの再取得
const QList<int> RELOAD_EDITED_POST_DELAYS = QList<int>() << 0 << 1000 << 2000 << 4000;
}

using namespace RealtimeFeed;
using AtProtocolInterface::AppBskyFeedGetPosts;
using AtProtocolInterface::AppBskyGraphGetFollowers;
using AtProtocolInterface::AppBskyGraphGetFollows;
using AtProtocolInterface::AppBskyGraphGetList;

RealtimeFeedListModel::RealtimeFeedListModel(QObject *parent)
    : TimelineListModel { parent }, m_runningCue(false), m_selectorGeneration(0), m_receiving(false)
{
    FirehoseReceiver *receiver = FirehoseReceiver::getInstance();
    connect(receiver, &FirehoseReceiver::receivingChanged, this,
            &RealtimeFeedListModel::setReceiving);
    connect(receiver, &FirehoseReceiver::catchingUpChanged, this,
            &RealtimeFeedListModel::onCatchingUpChanged);

    m_reactionFlushTimer.setInterval(1000);
    connect(&m_reactionFlushTimer, &QTimer::timeout, this,
            &RealtimeFeedListModel::flushReactionCounts);
    m_reactionFlushTimer.start();
}

RealtimeFeedListModel::~RealtimeFeedListModel()
{
    FirehoseReceiver *receiver = FirehoseReceiver::getInstance();
    disconnect(receiver, &FirehoseReceiver::receivingChanged, this,
               &RealtimeFeedListModel::setReceiving);
    disconnect(receiver, &FirehoseReceiver::catchingUpChanged, this,
               &RealtimeFeedListModel::onCatchingUpChanged);
    receiver->removeSelector(this);
}

bool RealtimeFeedListModel::getLatest()
{
    FirehoseReceiver *receiver = FirehoseReceiver::getInstance();
    // receivingChangedは変化したときだけ届くので、受信中に追加したカラムではここで反映する
    setReceiving(receiver->receiving());
    if (receiver->containsSelector(this)) {
        qDebug().noquote() << "FirehoseReceiver::status :" << receiver->status()
                           << ", selectorIsReady :" << receiver->selectorIsReady(this);
        if (receiver->selectorIsReady(this)) {
            if (receiver->status() != FirehoseReceiver::FirehoseReceiverStatus::Connected) {
                qDebug().noquote() << "Restart firehose(stop)";
                receiver->stop();
            }
            qDebug().noquote() << "Restart firehose(start)";
            receiver->start();
        }
        setRunning(receiver->selectorIsReady(this) && receiver->catchingUp());
        return true;
    }
    return setupSelector();
}

bool RealtimeFeedListModel::setupSelector()
{
    FirehoseReceiver *receiver = FirehoseReceiver::getInstance();
    if (selectorJson().isEmpty()) {
        setRunning(false);
        return false;
    }
    QJsonObject json = QJsonDocument::fromJson(selectorJson().toUtf8()).object();
    if (json.isEmpty()) {
        setRunning(false);
        return false;
    }
    setRunning(true);

    AbstractPostSelector *selector = AbstractPostSelector::create(json, this);
    if (selector == nullptr) {
        setRunning(false);
        return false;
    }
    // 同じカラムのセレクターがあれば置き換えられる
    receiver->appendSelector(selector);
    const int generation = m_selectorGeneration;

    selector->setDid(account().did);
    selector->setHandle(account().handle);
    selector->setDisplayName(account().displayName);
    // 通知は受信用のスレッドから届く。カラムを閉じるとセレクターは破棄されるので、
    // 受け取る側ではセレクターを参照しない
    connect(selector, &AbstractPostSelector::selected, this,
            [=](const QList<OperationInfo> &infos) {
                if (generation != m_selectorGeneration) {
                    return;
                }
                if (FirehoseReceiver::getInstance()->catchingUp()) {
                    // 追いつくまでは取得せずに新しいものだけ残しておく
                    appendBackfillPosts(infos);
                    return;
                }
                for (const auto &info : infos) {
                    if (info.action == OperationActionType::Create) {
                        m_cueGetPosts.append(info);
                    }
                }
                if (!m_cueGetPosts.isEmpty() && !m_runningCue) {
#ifdef QT_DEBUG
                    {
                        QDateTime date = QDateTime::fromString(m_cueGetPosts.first().time,
                                                               Qt::ISODateWithMs);
                        qDebug().noquote()
                                << "DIFF"
                                << QString::number(date.msecsTo(QDateTime::currentDateTimeUtc()));
                    }
#endif
                    getQueuedPosts();
                }
            });
    connect(selector, &AbstractPostSelector::backfilled, this,
            [=](const QList<OperationInfo> &infos) {
                if (generation != m_selectorGeneration) {
                    return;
                }
                // 開始前に受信して保持されていたデータのうち選択されたもの
                appendBackfillPosts(infos);
                if (!FirehoseReceiver::getInstance()->catchingUp()) {
                    flushBackfillPosts();
                }
            });
    connect(selector, &AbstractPostSelector::reacted, this, [=](const QList<OperationInfo> &infos) {
        if (generation != m_selectorGeneration) {
            return;
        }
        for (const auto &info : infos) {
#ifdef QT_DEBUG
            {
                QDateTime date = QDateTime::fromString(info.time, Qt::ISODateWithMs);
                qDebug().noquote()
                        << "DIFF" << QString::number(date.msecsTo(QDateTime::currentDateTimeUtc()));
            }
#endif
            if (info.action == OperationActionType::Update) {
                receiveEditedPost(info);
                continue;
            }
            // 編集されたポストは、受信したcidと一覧のcidが異なることがある
            const QString cid = listedCid(info);
            const QList<int> rows = indexsOf(cid);
            if (rows.isEmpty()) {
                continue;
            }
            if (info.is_repost) {
                // 自分のリポスト状態はボタン表示に直結するので即時反映
                if (info.reacted_by_did == account().did) {
                    update(rows.first(), RepostedUriRole, info.reaction_uri);
                }
                // カウントはポストデータの実態が1つなので1回だけ更新し、
                // GUIへの通知(dataChanged)はflushReactionCounts()でまとめて行う
                if (!isReactionCountIncluded(cid, info.time)) {
                    updateReactionCount(cid, TimelineListModelRoles::RepostCountRole,
                                        info.action == OperationActionType::Create);
                }
            } else if (info.is_like) {
                if (info.reacted_by_did == account().did) {
                    update(rows.first(), LikedUriRole, info.reaction_uri);
                }
                if (!isReactionCountIncluded(cid, info.time)) {
                    updateReactionCount(cid, TimelineListModelRoles::LikeCountRole,
                                        info.action == OperationActionType::Create);
                }
            } else {
                // delete post
                qDebug().noquote() << "delete" << rows << info.uri << cid;
                for (auto it = rows.crbegin(); it != rows.crend(); ++it) {
                    beginRemoveRows(QModelIndex(), *it, *it);
                    m_cidList.removeAt(*it);
                    endRemoveRows();
                }
                m_dirtyReactionCountRoles.remove(cid);
                m_postFetchedTime.remove(cid);
                m_editedPosts.remove(info.uri);
            }
        }
    });

    m_followings.clear();
    m_followers.clear();
    m_list_members.clear();
    m_get_list_cue = selector->getListUris();
    if (selector->needFollowing()) {
        m_cursor = "___start___";
        getFollowing();
    } else if (selector->needFollowers()) {
        m_cursor = "___start___";
        getFollowers();
    } else if (selector->needListMembers()) {
        m_cursor = "___start___";
        getListMembers();
    } else {
        finishGetting(selector);
    }

    return true;
}

bool RealtimeFeedListModel::getNext()
{
    return true;
}

bool RealtimeFeedListModel::repost(int row)
{
    return TimelineListModel::repost(row, false);
}

bool RealtimeFeedListModel::like(int row)
{
    return TimelineListModel::like(row, false);
}

bool RealtimeFeedListModel::bookmark(int row)
{
    return TimelineListModel::bookmark(row);
}

QString RealtimeFeedListModel::selectorJson() const
{
    return m_selectorJson;
}

void RealtimeFeedListModel::setSelectorJson(const QString &newSelectorJson)
{
    if (m_selectorJson == newSelectorJson)
        return;
    m_selectorJson = newSelectorJson;
    emit selectorJsonChanged();
    restartSelector();
}

void RealtimeFeedListModel::restartSelector()
{
    FirehoseReceiver *receiver = FirehoseReceiver::getInstance();
    if (!receiver->containsSelector(this)) {
        // 開始前(QMLで最初に設定されたとき)や、取得に失敗して取り除かれたときは、
        // 次のgetLatest()で新しい条件から始まる
        return;
    }
    qDebug().noquote() << "Restart selector :" << selectorJson();

    // 古い条件で選ばれたポストと、取得中・取得待ちのデータを捨てる
    m_selectorGeneration++;
    m_runningCue = false;
    m_cueGetPosts.clear();
    m_backfillPosts.clear();
    m_followings.clear();
    m_followers.clear();
    m_list_members.clear();
    m_get_list_cue.clear();
    m_cursor.clear();
    m_dirtyReactionCountRoles.clear();
    m_postFetchedTime.clear();
    m_editedPosts.clear();
    clear();

    // removeSelector()は最後のセレクターを外すと受信を止めるので、
    // 同じカラムのセレクターを置き換えて作り直す
    if (!setupSelector()) {
        receiver->removeSelector(this);
    }
}

void RealtimeFeedListModel::getFollowing()
{
    AbstractPostSelector *selector = FirehoseReceiver::getInstance()->getSelector(this);
    if (selector == nullptr) {
        setRunning(false);
        return;
    }
    if (m_cursor.isEmpty()) {
        if (selector->needFollowers()) {
            m_cursor = "___start___";
            getFollowers();
        } else if (selector->needListMembers()) {
            m_cursor = "___start___";
            getListMembers();
        } else {
            finishGetting(selector);
        }
        return;
    } else if (m_cursor == "___start___") {
        m_cursor.clear();
    }

    const int generation = m_selectorGeneration;
    AppBskyGraphGetFollows *profiles = new AppBskyGraphGetFollows(this);
    connect(profiles, &AppBskyGraphGetFollows::finished, this, [=](bool success) {
        if (generation != m_selectorGeneration) {
            // 条件が変わってセレクターが作り直された
            profiles->deleteLater();
            return;
        }
        m_cursor.clear();
        if (success) {
            if (!profiles->followsList().isEmpty()) {
                // copy DID and rkey
                copyFollows(profiles->followsList(), true);
                // next
                m_cursor = profiles->cursor();
            }
            QTimer::singleShot(0, this, [=]() {
                if (generation == m_selectorGeneration) {
                    getFollowing();
                }
            });
        } else {
            emit errorOccurred(profiles->errorCode(), profiles->errorMessage());
            abortGetting();
        }
        profiles->deleteLater();
    });
    profiles->setAccount(account());
    profiles->getFollows(account().did, 100, m_cursor, "latest");
}

void RealtimeFeedListModel::getFollowers()
{
    AbstractPostSelector *selector = FirehoseReceiver::getInstance()->getSelector(this);
    if (selector == nullptr) {
        setRunning(false);
        return;
    }
    if (m_cursor.isEmpty()) {
        if (selector->needListMembers()) {
            m_cursor = "___start___";
            getListMembers();
        } else {
            finishGetting(selector);
        }
        return;
    } else if (m_cursor == "___start___") {
        m_cursor.clear();
    }

    const int generation = m_selectorGeneration;
    AppBskyGraphGetFollowers *profiles = new AppBskyGraphGetFollowers(this);
    connect(profiles, &AppBskyGraphGetFollowers::finished, this, [=](bool success) {
        if (generation != m_selectorGeneration) {
            // 条件が変わってセレクターが作り直された
            profiles->deleteLater();
            return;
        }
        m_cursor.clear();
        if (success) {
            if (!profiles->followsList().isEmpty()) {
                // copy DID and rkey
                copyFollows(profiles->followsList(), false);
                // next
                m_cursor = profiles->cursor();
            }
            QTimer::singleShot(0, this, [=]() {
                if (generation == m_selectorGeneration) {
                    getFollowers();
                }
            });
        } else {
            emit errorOccurred(profiles->errorCode(), profiles->errorMessage());
            abortGetting();
        }
        profiles->deleteLater();
    });
    profiles->setAccount(account());
    profiles->getFollowers(account().did, 100, m_cursor, "latest");
}

void RealtimeFeedListModel::getListMembers()
{
    // リストはキャッシュを使いたいが、キャッシュにはハンドルなどがないので普通に取得した方が早い
    // ルールの中にリストが複数ある場合があるので、各リストのセレクターごとに取得しないといけない

    AbstractPostSelector *selector = FirehoseReceiver::getInstance()->getSelector(this);
    if (selector == nullptr) {
        setRunning(false);
        return;
    }
    QString list_uri = m_get_list_cue.isEmpty() ? QString() : m_get_list_cue.first();
    if (m_cursor.isEmpty() || list_uri.isEmpty()) {
        if (!m_get_list_cue.isEmpty()) {
            m_get_list_cue.pop_front();
        }
        if (m_get_list_cue.isEmpty()) {
            finishGetting(selector);
            return;
        } else {
            // Next list
            list_uri = m_get_list_cue.first();
            m_cursor.clear();
        }
    } else if (m_cursor == "___start___") {
        m_cursor.clear();
    }
    const int generation = m_selectorGeneration;
    AppBskyGraphGetList *list = new AppBskyGraphGetList(this);
    connect(list, &AppBskyGraphGetList::finished, this, [=](bool success) {
        if (generation != m_selectorGeneration) {
            // 条件が変わってセレクターが作り直された
            list->deleteLater();
            return;
        }
        m_cursor.clear();
        if (success) {
            if (!list->itemsList().isEmpty()) {
                // list members
                copyListMembers(list_uri, list->itemsList());
                // next
                m_cursor = list->cursor();
            }
            QTimer::singleShot(0, this, [=]() {
                if (generation == m_selectorGeneration) {
                    getListMembers();
                }
            });
        } else {
            emit errorOccurred(list->errorCode(), list->errorMessage());
            abortGetting();
        }
        list->deleteLater();
    });
    list->setAccount(account());
    list->getList(list_uri, 100, m_cursor);
}

void RealtimeFeedListModel::finishGetting(RealtimeFeed::AbstractPostSelector *selector)
{
    setRunning(false);
    if (selector != nullptr) {
        // QStringList users;
        // for (const auto &item : m_followings) {
        //     users.append(item.did);
        // }
        // qDebug().noquote() << "Followings" << users;
        // users.clear();
        // for (const auto &item : m_followers) {
        //     users.append(item.did);
        // }
        // qDebug().noquote() << "Followers" << users;
        qDebug().noquote() << "Following count : " << m_followings.count();
        qDebug().noquote() << "Followers count : " << m_followers.count();
        for (const auto &list_uri : m_list_members.keys()) {
            qDebug().noquote() << "Members count : " << m_list_members.value(list_uri).count()
                               << list_uri;
        }
        // 一覧は受信データの判定中に更新されるので、設定も受信用のスレッドで行う
        const QList<UserInfo> followings = m_followings;
        const QList<UserInfo> followers = m_followers;
        const QMap<QString, QList<UserInfo>> list_members = m_list_members;
        QMetaObject::invokeMethod(
                selector,
                [selector, followings, followers, list_members]() {
                    selector->setFollowing(followings);
                    selector->setFollowers(followers);
                    for (const auto &list_uri : list_members.keys()) {
                        selector->setListMembers(list_uri, list_members.value(list_uri));
                    }
                },
                Qt::QueuedConnection);
        // 保持している受信データを流してから受信を始める
        FirehoseReceiver::getInstance()->activateSelector(this, BACKFILL_POSTS_MAX);
#ifdef HAGOROMO_UNIT_TEST
        qDebug().noquote()
                << "FirehoseReceiver::getInstance()->start() --- No start on unit test mode";
#else
        FirehoseReceiver::getInstance()->start();
#endif
        // さかのぼり受信中は追いつくまで取得中の扱いにする
        setRunning(FirehoseReceiver::getInstance()->catchingUp());
    }
}

void RealtimeFeedListModel::abortGetting()
{
    // finishGetting() に到達する前にエラーが発生した場合、
    // selector を未完成のまま残さず取り除く。
    // これにより次回の getLatest() は containsSelector() が false になり、最初からやり直せる。
    FirehoseReceiver::getInstance()->removeSelector(this);
    setRunning(false);
}

void RealtimeFeedListModel::copyFollows(
        const QList<AtProtocolType::AppBskyActorDefs::ProfileView> &follows, bool is_following)
{
    for (const auto &follow : follows) {
        RealtimeFeed::UserInfo user;
        user.did = follow.did;
        user.handle = follow.handle;
        user.display_name = follow.displayName;
        QString uri;
        if (is_following) {
            uri = follow.viewer.following;
        } else {
            uri = follow.viewer.followedBy;
        }
        if (uri.startsWith("at://")) {
            user.rkey = uri.split("/").last();
            if (is_following) {
                m_followings.append(user);
            } else {
                m_followers.append(user);
            }
        }
    }
}

void RealtimeFeedListModel::copyListMembers(
        const QString &list_uri, const QList<AtProtocolType::AppBskyGraphDefs::ListItemView> &items)
{
    for (const auto &item : items) {
        if (item.subject) {
            RealtimeFeed::UserInfo user;
            user.did = item.subject->did;
            user.handle = item.subject->handle;
            user.display_name = item.subject->displayName;
            user.rkey = item.uri.split("/").last();
            m_list_members[list_uri].append(user);
        }
    }
}

void RealtimeFeedListModel::getQueuedPosts()
{
    if (m_cueGetPosts.isEmpty()) {
        // Tokimekiの投票を取得
        QTimer::singleShot(50, this, &RealtimeFeedListModel::getTokimekiPoll);
        m_runningCue = false;
        return;
    }

    // 1回のgetPostsで取得できる上限(25件)までキューからまとめて取り出す
    // リプライ先のポストも同じリクエストで取得する
    const int max_uris = 25;
    QList<RealtimeFeed::OperationInfo> ope_infos;
    QStringList uris;
    while (!m_cueGetPosts.isEmpty()) {
        const RealtimeFeed::OperationInfo &info = m_cueGetPosts.first();
        QStringList adding;
        if (!uris.contains(info.uri)) {
            adding.append(info.uri);
        }
        if (!info.reply_parent_uri.isEmpty() && !uris.contains(info.reply_parent_uri)
            && !adding.contains(info.reply_parent_uri)) {
            adding.append(info.reply_parent_uri);
        }
        if (!uris.isEmpty() && (uris.count() + adding.count()) > max_uris) {
            break;
        }
        uris.append(adding);
        ope_infos.append(m_cueGetPosts.takeFirst());
    }

    m_runningCue = true;

    const int generation = m_selectorGeneration;
    AppBskyFeedGetPosts *posts = new AppBskyFeedGetPosts(this);
    connect(posts, &AppBskyFeedGetPosts::finished, this, [=](bool success) {
        if (generation != m_selectorGeneration) {
            // 条件が変わる前に選ばれたポストなので表示しない
            posts->deleteLater();
            return;
        }
        if (success) {
            const qint64 fetched_time = QDateTime::currentMSecsSinceEpoch();
            QHash<QString, AtProtocolType::AppBskyFeedDefs::PostView> post_hash; // <uri, post>
            for (const auto &post : posts->postsList()) {
                post_hash[post.uri] = post;
            }
            for (const auto &ope_info : ope_infos) {
                if (!post_hash.contains(ope_info.uri)) {
                    // 削除済みなどで取得できなかった
                    qDebug().noquote() << "Not found:" << ope_info.uri;
                    continue;
                }
                AtProtocolType::AppBskyFeedDefs::FeedViewPost view_post;
                view_post.post = post_hash.value(ope_info.uri);
                if (ope_info.is_repost) {
                    view_post.reason_type = AtProtocolType::AppBskyFeedDefs::
                            FeedViewPostReasonType::reason_ReasonRepost;
                    view_post.reason_ReasonRepost.by.did = ope_info.reacted_by_did;
                    view_post.reason_ReasonRepost.by.handle = ope_info.reacted_by_handle;
                    view_post.reason_ReasonRepost.by.displayName = ope_info.reacted_by_display_name;
                    view_post.reason_ReasonRepost.cid = ope_info.reaction_cid;
                    view_post.reason_ReasonRepost.uri = ope_info.reaction_uri;
                }
                if (!ope_info.reply_parent_uri.isEmpty()
                    && post_hash.contains(ope_info.reply_parent_uri)) {
                    view_post.reply.parent_type =
                            AtProtocolType::AppBskyFeedDefs::ReplyRefParentType::parent_PostView;
                    view_post.reply.parent_PostView = post_hash.value(ope_info.reply_parent_uri);
                }
                if (!acceptPostVersion(view_post.post)) {
                    // 編集後の版が一覧にある
                    continue;
                }
                const QString cid = view_post.post.cid;
                if (m_originalCidList.contains(cid)) {
                    // 既に受信済みのポスト(別のユーザーによるリポストなど)
                    updateReceivedPost(view_post, fetched_time);
                    if (needsReloadEditedPost(ope_info.uri)) {
                        scheduleReloadEditedPost(ope_info.uri, 1);
                    }
                    continue;
                }
                m_viewPostHash[cid] = view_post;
                m_postFetchedTime[cid] = fetched_time;
                bool visible = checkVisibility(cid);
                if (visible) {
                    beginInsertRows(QModelIndex(), 0, 0);
                    m_cidList.insert(0, cid);
                    endInsertRows();

                    // Tokimekiの投票の取得のキューに入れる
                    appendTokimekiPollToCue(cid, view_post.post.embed_AppBskyEmbedExternal_View);
                }
                m_originalCidList.insert(0, cid);
                if (needsReloadEditedPost(ope_info.uri)) {
                    // 取得を待っている間に編集されたが、編集前の内容が返ってきた
                    scheduleReloadEditedPost(ope_info.uri, 1);
                }
            }
        } else {
            emit errorOccurred(posts->errorCode(), posts->errorMessage());
        }
        // 残ってたらもう1回
        QTimer::singleShot(0, this, &RealtimeFeedListModel::getQueuedPosts);
        posts->deleteLater();
    });
    posts->setAccount(account());
    posts->setLabelers(labelerDids());
    posts->getPosts(uris);
}

void RealtimeFeedListModel::replaceCid(const QString &old_cid, const QString &new_cid)
{
    TimelineListModel::replaceCid(old_cid, new_cid);
    if (m_postFetchedTime.contains(old_cid)) {
        const qint64 fetched_time = m_postFetchedTime.take(old_cid);
        m_postFetchedTime[new_cid] = fetched_time;
    }
    if (m_dirtyReactionCountRoles.contains(old_cid)) {
        const QSet<int> roles = m_dirtyReactionCountRoles.take(old_cid);
        m_dirtyReactionCountRoles[new_cid] = roles;
    }
}

void RealtimeFeedListModel::updateReceivedPost(
        const AtProtocolType::AppBskyFeedDefs::FeedViewPost &view_post, const qint64 fetched_time)
{
    // TimelineListModelと同様に同じポストは1行だけ表示する
    // 新しく受信した方が表示対象なら内容を入れ替えて先頭へ移動し、
    // 対象外なら表示中の内容(リポストしたユーザーなど)を維持してポストの情報だけ更新する
    const QString cid = view_post.post.cid;
    const AtProtocolType::AppBskyFeedDefs::FeedViewPost prev = m_viewPostHash.value(cid);

    m_viewPostHash[cid] = view_post;
    m_postFetchedTime[cid] = fetched_time;
    const bool visible = checkVisibility(cid);
    if (!visible) {
        AtProtocolType::AppBskyFeedDefs::FeedViewPost keep = prev;
        keep.post = view_post.post;
        m_viewPostHash[cid] = keep;
        if (!checkVisibility(cid)) {
            // 表示中のものが無い、もしくは更新したポストの情報で対象外になった
            const int r = m_cidList.indexOf(cid);
            if (r >= 0) {
                beginRemoveRows(QModelIndex(), r, r);
                m_cidList.removeAt(r);
                endRemoveRows();
            }
            return;
        }
        const int r = m_cidList.indexOf(cid);
        if (r >= 0) {
            emit dataChanged(index(r), index(r));
        }
        return;
    }

    const int r = m_cidList.indexOf(cid);
    if (r > 0) {
        beginMoveRows(QModelIndex(), r, r, QModelIndex(), 0);
        m_cidList.move(r, 0);
        endMoveRows();
        emit dataChanged(index(0), index(0));
    } else if (r == 0) {
        emit dataChanged(index(0), index(0));
    } else {
        // 非表示だったものが表示対象になった
        beginInsertRows(QModelIndex(), 0, 0);
        m_cidList.insert(0, cid);
        endInsertRows();
    }
    const int original_r = m_originalCidList.indexOf(cid);
    if (original_r > 0) {
        m_originalCidList.move(original_r, 0);
    }
}

void RealtimeFeedListModel::updateReactionCount(const QString &cid,
                                                TimelineListModel::TimelineListModelRoles role,
                                                bool increment)
{
    if (!m_viewPostHash.contains(cid)) {
        return;
    }
    AtProtocolType::AppBskyFeedDefs::FeedViewPost &current = m_viewPostHash[cid];
    if (role == RepostCountRole) {
        current.post.repostCount += increment ? 1 : -1;
        if (current.post.repostCount < 0) {
            current.post.repostCount = 0;
        }
    } else if (role == LikeCountRole) {
        current.post.likeCount += increment ? 1 : -1;
        if (current.post.likeCount < 0) {
            current.post.likeCount = 0;
        }
    } else {
        return;
    }
    m_dirtyReactionCountRoles[cid].insert(role);
}

void RealtimeFeedListModel::flushReactionCounts()
{
    if (m_dirtyReactionCountRoles.isEmpty()) {
        return;
    }
    const QHash<QString, QSet<int>> dirty = m_dirtyReactionCountRoles;
    m_dirtyReactionCountRoles.clear();

    for (auto it = dirty.constBegin(); it != dirty.constEnd(); ++it) {
        const QList<int> rows = indexsOf(it.key());
        if (rows.isEmpty()) {
            continue;
        }
        QVector<int> roles;
        for (int role : it.value()) {
            roles.append(role);
        }
        for (const auto row : rows) {
            emit dataChanged(index(row), index(row), roles);
        }
    }
}

bool RealtimeFeedListModel::isReactionCountIncluded(const QString &cid, const QString &time) const
{
    if (!m_postFetchedTime.contains(cid)) {
        return false;
    }
    const QDateTime reacted_time = QDateTime::fromString(time, Qt::ISODateWithMs);
    if (!reacted_time.isValid()) {
        return false;
    }
    return reacted_time.toMSecsSinceEpoch() <= m_postFetchedTime.value(cid);
}

QString RealtimeFeedListModel::listedCid(const RealtimeFeed::OperationInfo &info) const
{
    const QString cid = m_uriCidHash.value(info.uri);
    return isListedCid(cid) ? cid : info.cid;
}

void RealtimeFeedListModel::receiveEditedPost(const RealtimeFeed::OperationInfo &info)
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (auto it = m_editedPosts.begin(); it != m_editedPosts.end();) {
        if (now - it.value().received_time > EDITED_POST_RETENTION_MSECS) {
            it = m_editedPosts.erase(it);
        } else {
            ++it;
        }
    }

    const QDateTime edited_time = QDateTime::fromString(info.time, Qt::ISODateWithMs);
    if (info.uri.isEmpty() || info.cid.isEmpty() || !edited_time.isValid()) {
        return;
    }
    // 取得を待っているポストかもしれないので、一覧になくても保持する
    EditedPost edited;
    edited.cid = info.cid;
    edited.edited_time = edited_time.toMSecsSinceEpoch();
    edited.received_time = now;
    m_editedPosts[info.uri] = edited;

    if (needsReloadEditedPost(info.uri)) {
        scheduleReloadEditedPost(info.uri, 0);
    }
}

bool RealtimeFeedListModel::needsReloadEditedPost(const QString &uri) const
{
    if (!m_editedPosts.contains(uri)) {
        return false;
    }
    const QString cid = m_uriCidHash.value(uri);
    if (!isListedCid(cid) || !m_viewPostHash.contains(cid)) {
        return false;
    }
    const EditedPost edited = m_editedPosts.value(uri);
    const AtProtocolType::AppBskyFeedDefs::PostView &post = m_viewPostHash[cid].post;
    if (cid == edited.cid || !post.editedAt.isEmpty()) {
        // 反映済み、もしくは2回目以降の編集(AppViewは1回しか受け付けない)
        return false;
    }
    const QDateTime indexed_at = QDateTime::fromString(post.indexedAt, Qt::ISODateWithMs);
    // 期限を過ぎた編集はAppViewに反映されない
    return indexed_at.isValid()
            && edited.edited_time - indexed_at.toMSecsSinceEpoch() <= PostEdit::EDIT_WINDOW_MSEC;
}

void RealtimeFeedListModel::scheduleReloadEditedPost(const QString &uri, int attempt)
{
    if (attempt >= RELOAD_EDITED_POST_DELAYS.count()) {
        qDebug().noquote() << "The edited post is not reflected:" << uri;
        return;
    }
    const QString edited_cid = m_editedPosts.value(uri).cid;
    QTimer::singleShot(RELOAD_EDITED_POST_DELAYS.at(attempt), this, [=]() {
        // 待っている間に反映されたり、別の編集を受信したときは何もしない
        if (m_editedPosts.value(uri).cid == edited_cid && needsReloadEditedPost(uri)) {
            reloadEditedPost(uri, attempt);
        }
    });
}

void RealtimeFeedListModel::reloadEditedPost(const QString &uri, int attempt)
{
    const QString edited_cid = m_editedPosts.value(uri).cid;
    AppBskyFeedGetPosts *posts = new AppBskyFeedGetPosts(this);
    connect(posts, &AppBskyFeedGetPosts::finished, this, [=](bool success) {
        bool retry = true;
        if (!success) {
            if (attempt + 1 >= RELOAD_EDITED_POST_DELAYS.count()) {
                emit errorOccurred(posts->errorCode(), posts->errorMessage());
            }
        } else if (posts->postsList().isEmpty()) {
            // 削除された
            retry = false;
        } else {
            const AtProtocolType::AppBskyFeedDefs::PostView &post = posts->postsList().first();
            // 編集前の内容が返ってきたときは反映しない
            if (!post.editedAt.isEmpty() && acceptPostVersion(post)) {
                applyReloadedPost(post);
            }
        }
        if (retry && m_editedPosts.value(uri).cid == edited_cid && needsReloadEditedPost(uri)) {
            scheduleReloadEditedPost(uri, attempt + 1);
        }
        posts->deleteLater();
    });
    posts->setAccount(account());
    posts->setLabelers(labelerDids());
    posts->getPosts(QStringList() << uri);
}

void RealtimeFeedListModel::applyReloadedPost(const AtProtocolType::AppBskyFeedDefs::PostView &post)
{
    TimelineListModel::applyReloadedPost(post);
    // 取得したカウントに含まれているリアクションを二重にカウントしないようにする
    m_postFetchedTime[post.cid] = QDateTime::currentMSecsSinceEpoch();
}

void RealtimeFeedListModel::onCatchingUpChanged(bool catching_up)
{
    FirehoseReceiver *receiver = FirehoseReceiver::getInstance();
    if (!receiver->selectorIsReady(this)) {
        // フォローなどの取得中はfinishGetting()で設定する
        return;
    }
    setRunning(catching_up);
    if (!catching_up) {
        flushBackfillPosts();
    }
}

void RealtimeFeedListModel::appendBackfillPosts(const QList<OperationInfo> &infos)
{
    for (const auto &info : infos) {
        if (info.action == OperationActionType::Create) {
            m_backfillPosts.append(info);
        }
    }
    // 新しいものから上限件数まで残す
    while (m_backfillPosts.count() > BACKFILL_POSTS_MAX) {
        m_backfillPosts.removeFirst();
    }
}

void RealtimeFeedListModel::flushBackfillPosts()
{
    if (m_backfillPosts.isEmpty()) {
        return;
    }
    qDebug().noquote() << "Backfill posts :" << m_backfillPosts.count();
    // リアルタイムに受信したものより古いので先に取得する
    m_cueGetPosts = m_backfillPosts + m_cueGetPosts;
    m_backfillPosts.clear();
    if (!m_runningCue) {
        getQueuedPosts();
    }
}

bool RealtimeFeedListModel::receiving() const
{
    return m_receiving;
}

void RealtimeFeedListModel::setReceiving(bool newReceiving)
{
    if (m_receiving == newReceiving)
        return;
    m_receiving = newReceiving;
    emit receivingChanged();
}
