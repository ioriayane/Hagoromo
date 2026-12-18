#include "anyfeedlistmodel.h"

#include "atprotocol/app/bsky/feed/appbskyfeedgetposts.h"
#include "extension/com/atproto/repo/comatprotorepolistrecordsex.h"
#include "atprotocol/lexicons_func_unknown.h"

using AtProtocolInterface::AppBskyFeedGetPosts;
using AtProtocolInterface::ComAtprotoRepoListRecordsEx;

AnyFeedListModel::AnyFeedListModel(QObject *parent) : TimelineListModel { parent }
{
    setDisplayInterval(0);
    connect(&m_serviceEndpointResolver, &ServiceEndpointResolver::errorOccurred, this,
            &AnyFeedListModel::errorOccurred);
}

bool AnyFeedListModel::getLatest()
{
    // 親クラスのm_cidListとm_viewPostHashは表示のために使う
    // listRecordで直接取得するレコード情報はこのクラスで別途保存する
    // 続きを読み込めるようにするときはこのクラスでカーソルの管理を含めて実施

    if (running())
        return false;
    setRunning(true);

    m_repostRefHash.clear();

    // 対象のアカウントのレコードは対象のPDSから取得する
    m_serviceEndpointResolver.resolve(account(), targetDid(), targetServiceEndpoint(),
                                      [=](bool success, const QString &service_endpoint) {
                                          if (success) {
                                              getLatestRecords(service_endpoint);
                                          } else {
                                              setRunning(false);
                                          }
                                      });
    return true;
}

void AnyFeedListModel::getLatestRecords(const QString &service_endpoint)
{
    updateContentFilterLabels([=]() {
        ComAtprotoRepoListRecordsEx *records = new ComAtprotoRepoListRecordsEx(this);
        connect(records, &ComAtprotoRepoListRecordsEx::finished, this, [=](bool success) {
            if (success) {
                QDateTime reference_time = QDateTime::currentDateTimeUtc();

                if (m_cidList.isEmpty() && m_cursor.isEmpty()) {
                    m_cursor = records->cursor();
                }
                for (const auto &record : records->recordsList()) {
                    m_recordHash[record.cid] = record;

                    QString cid;
                    QString indexed_at;
                    switch (feedType()) {
                    case AnyFeedListModelFeedType::LikeFeedType:
                        cid = appendGetPostCue<AtProtocolType::AppBskyFeedLike::Main>(record.value);
                        indexed_at =
                                getIndexedAt<AtProtocolType::AppBskyFeedLike::Main>(record.value);
                        break;
                    case AnyFeedListModelFeedType::RepostFeedType:
                        cid = appendGetPostCue<AtProtocolType::AppBskyFeedRepost::Main>(
                                record.value);
                        indexed_at =
                                getIndexedAt<AtProtocolType::AppBskyFeedRepost::Main>(record.value);
                        {
                            AtProtocolType::ComAtprotoRepoStrongRef::Main ref;
                            ref.cid = record.cid;
                            ref.uri = record.uri;
                            m_repostRefHash[cid] = ref;
                        }
                        break;
                    default:
                        break;
                    }
                    if (!cid.isEmpty() && !m_cidList.contains(cid)) {
                        PostCueItem post;
                        post.cid = cid;
                        post.indexed_at = indexed_at;
                        post.reference_time = reference_time;
                        m_cuePost.insert(0, post);
                    }
                }
            } else {
                emit errorOccurred(records->errorCode(), records->errorMessage());
            }
            QTimer::singleShot(100, this, &AnyFeedListModel::displayQueuedPosts);
            records->deleteLater();
        });
        records->setAccount(account());
        if (!service_endpoint.isEmpty()) {
            records->setService(service_endpoint);
        }
        switch (feedType()) {
        case AnyFeedListModelFeedType::LikeFeedType:
            records->listLikes(targetDid(), QString());
            break;
        case AnyFeedListModelFeedType::RepostFeedType:
            records->listReposts(targetDid(), QString());
            break;
        default:
            setRunning(false);
            delete records;
            break;
        }
    });
}

bool AnyFeedListModel::getNext()
{
    if (running() || m_cursor.isEmpty())
        return false;
    setRunning(true);

    m_repostRefHash.clear();

    // 対象のアカウントのレコードは対象のPDSから取得する
    m_serviceEndpointResolver.resolve(account(), targetDid(), targetServiceEndpoint(),
                                      [=](bool success, const QString &service_endpoint) {
                                          if (success) {
                                              getNextRecords(service_endpoint);
                                          } else {
                                              setRunning(false);
                                          }
                                      });
    return true;
}

void AnyFeedListModel::getNextRecords(const QString &service_endpoint)
{
    updateContentFilterLabels([=]() {
        ComAtprotoRepoListRecordsEx *records = new ComAtprotoRepoListRecordsEx(this);
        connect(records, &ComAtprotoRepoListRecordsEx::finished, this, [=](bool success) {
            if (success) {
                QDateTime reference_time = QDateTime::currentDateTimeUtc();

                m_cursor = records->cursor();

                for (const auto &record : records->recordsList()) {
                    m_recordHash[record.cid] = record;

                    QString cid;
                    QString indexed_at;
                    switch (feedType()) {
                    case AnyFeedListModelFeedType::LikeFeedType:
                        cid = appendGetPostCue<AtProtocolType::AppBskyFeedLike::Main>(record.value);
                        indexed_at =
                                getIndexedAt<AtProtocolType::AppBskyFeedLike::Main>(record.value);
                        break;
                    case AnyFeedListModelFeedType::RepostFeedType:
                        cid = appendGetPostCue<AtProtocolType::AppBskyFeedRepost::Main>(
                                record.value);
                        indexed_at =
                                getIndexedAt<AtProtocolType::AppBskyFeedRepost::Main>(record.value);
                        break;
                    default:
                        break;
                    }
                    if (!cid.isEmpty() && !m_cidList.contains(cid)) {
                        PostCueItem post;
                        post.cid = cid;
                        post.indexed_at = indexed_at;
                        post.reference_time = reference_time;
                        m_cuePost.insert(0, post);
                    }
                }
            } else {
                emit errorOccurred(records->errorCode(), records->errorMessage());
            }
            QTimer::singleShot(100, this, &AnyFeedListModel::displayQueuedPostsNext);
            records->deleteLater();
        });
        records->setAccount(account());
        if (!service_endpoint.isEmpty()) {
            records->setService(service_endpoint);
        }
        switch (feedType()) {
        case AnyFeedListModelFeedType::LikeFeedType:
            records->listLikes(targetDid(), m_cursor);
            break;
        case AnyFeedListModelFeedType::RepostFeedType:
            records->listReposts(targetDid(), m_cursor);
            break;
        default:
            setRunning(false);
            delete records;
            break;
        }
    });
}

void AnyFeedListModel::setPlcDirectory(const QString &newPlcDirectory)
{
    m_serviceEndpointResolver.setPlcDirectory(newPlcDirectory);
}

QString AnyFeedListModel::targetDid() const
{
    return m_targetDid;
}

void AnyFeedListModel::setTargetDid(const QString &newTargetDid)
{
    if (m_targetDid == newTargetDid)
        return;
    m_targetDid = newTargetDid;
    emit targetDidChanged();
}

QString AnyFeedListModel::targetHandle() const
{
    return m_targetHandle;
}

void AnyFeedListModel::setTargetHandle(const QString &newTargetHandle)
{
    if (m_targetHandle == newTargetHandle)
        return;
    m_targetHandle = newTargetHandle;
    emit targetHandleChanged();
}

QString AnyFeedListModel::targetDisplayName() const
{
    return m_targetDisplayName;
}

void AnyFeedListModel::setTargetDisplayName(const QString &newTargetDisplayName)
{
    if (m_targetDisplayName == newTargetDisplayName)
        return;
    m_targetDisplayName = newTargetDisplayName;
    emit targetDisplayNameChanged();
}

AnyFeedListModel::AnyFeedListModelFeedType AnyFeedListModel::feedType() const
{
    return m_feedType;
}

void AnyFeedListModel::setFeedType(AnyFeedListModelFeedType newFeedType)
{
    if (m_feedType == newFeedType)
        return;
    m_feedType = newFeedType;
    emit feedTypeChanged();
}

void AnyFeedListModel::finishedDisplayingQueuedPosts()
{
    QTimer::singleShot(0, this, &AnyFeedListModel::getPosts);
}

void AnyFeedListModel::replaceCid(const QString &old_cid, const QString &new_cid)
{
    TimelineListModel::replaceCid(old_cid, new_cid);
    if (m_repostRefHash.contains(old_cid)) {
        const AtProtocolType::ComAtprotoRepoStrongRef::Main ref = m_repostRefHash.take(old_cid);
        m_repostRefHash[new_cid] = ref;
    }
}

void AnyFeedListModel::getPosts()
{
    if (m_cueGetPost.isEmpty()) {
        setRunning(false);
        return;
    }

    // getPostsは最大25個までいっきに取得できる
    QStringList uris;
    for (int i = 0; i < 25; i++) {
        if (m_cueGetPost.isEmpty())
            break;
        if (m_cueGetPost.first().contains("/app.bsky.feed.post/")) {
            uris.append(m_cueGetPost.first());
        }
        m_cueGetPost.removeFirst();
    }

    AppBskyFeedGetPosts *posts = new AppBskyFeedGetPosts(this);
    connect(posts, &AppBskyFeedGetPosts::finished, this, [=](bool success) {
        if (success) {
            QStringList new_cid;

            for (auto item = posts->postsList().crbegin(); item != posts->postsList().crend();
                 item++) {
                AtProtocolType::AppBskyFeedDefs::FeedViewPost view_post;
                view_post.post = *item;
                // レコードのsubjectは編集前のcidを参照している場合がある
                if (!acceptPostVersion(view_post.post))
                    continue;
                if (feedType() == AnyFeedListModelFeedType::RepostFeedType
                    && m_repostRefHash.contains(view_post.post.cid)) {
                    const auto ref = m_repostRefHash.value(view_post.post.cid);
                    view_post.reason_type = AtProtocolType::AppBskyFeedDefs::
                            FeedViewPostReasonType::reason_ReasonRepost;
                    view_post.reason_ReasonRepost.by.did = targetDid();
                    view_post.reason_ReasonRepost.by.handle = targetHandle();
                    view_post.reason_ReasonRepost.by.displayName = targetDisplayName();
                    view_post.reason_ReasonRepost.cid = ref.cid;
                    view_post.reason_ReasonRepost.uri = ref.uri;
                }
                m_viewPostHash[item->cid] = view_post;

                if (m_cidList.contains(item->cid)) {
                    int r = m_cidList.indexOf(item->cid);
                    if (r >= 0) {
                        emit dataChanged(index(r), index(r));
                    }
                }
            }
        } else {
            emit errorOccurred(posts->errorCode(), posts->errorMessage());
        }
        // 残ってたらもう1回
        QTimer::singleShot(100, this, &AnyFeedListModel::getPosts);
        posts->deleteLater();
    });
    posts->setAccount(account());
    posts->setLabelers(labelerDids());
    posts->getPosts(uris);
}

template<typename T>
QString AnyFeedListModel::appendGetPostCue(const QVariant &record)
{
    QString cid;
    T data = AtProtocolType::LexiconsTypeUnknown::fromQVariant<T>(record);
    if (!data.subject.cid.isEmpty() && !m_cueGetPost.contains(data.subject.uri)) {
        if (!data.subject.uri.contains("/app.bsky.feed.generator/")) {
            m_cueGetPost.append(data.subject.uri);
            // 編集されたポストが既に一覧にあれば、一覧で使っているcidにする
            const QString current_cid = m_uriCidHash.value(data.subject.uri);
            if (isListedCid(current_cid)) {
                cid = current_cid;
            } else {
                cid = data.subject.cid;
                m_uriCidHash[data.subject.uri] = cid;
            }
        }
    }
    return cid;
}

template<typename T>
QString AnyFeedListModel::getIndexedAt(const QVariant &record)
{
    T data = AtProtocolType::LexiconsTypeUnknown::fromQVariant<T>(record);
    return data.createdAt;
}

QString AnyFeedListModel::targetServiceEndpoint() const
{
    return m_targetServiceEndpoint;
}

void AnyFeedListModel::setTargetServiceEndpoint(const QString &newTargetServiceEndpoint)
{
    if (m_targetServiceEndpoint == newTargetServiceEndpoint)
        return;
    m_targetServiceEndpoint = newTargetServiceEndpoint;
    emit targetServiceEndpointChanged();
}
