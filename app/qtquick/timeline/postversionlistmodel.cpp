#include "postversionlistmodel.h"
#include "atprotocol/app/bsky/feed/appbskyfeedgetpostversions.h"
#include "atprotocol/lexicons_func_unknown.h"

#include <QSet>
#include <QTimer>

using AtProtocolInterface::AppBskyFeedGetPostVersions;
using namespace AtProtocolType;

namespace {
// 編集で元の内容に戻すと同じcidの版が複数含まれる
// モデルはcidで項目を区別するので2つ目以降は連番を付けて別の項目として扱う
QList<AppBskyFeedDefs::FeedViewPost>
toUniqueFeedViewPosts(const QList<AppBskyFeedDefs::PostView> &versions)
{
    QList<AppBskyFeedDefs::FeedViewPost> posts;
    QSet<QString> cids;
    for (const auto &version : versions) {
        AppBskyFeedDefs::FeedViewPost post;
        post.post = version;
        for (int i = 2; cids.contains(post.post.cid); i++) {
            post.post.cid = QString("%1#%2").arg(version.cid).arg(i);
        }
        cids.insert(post.post.cid);
        posts.append(post);
    }
    return posts;
}
}

PostVersionListModel::PostVersionListModel(QObject *parent) : TimelineListModel { parent } { }

QVariant PostVersionListModel::data(const QModelIndex &index, int role) const
{
    // indexedAtは全ての版で元のポストの日時なので、編集された版は編集日時を返す
    if ((role == IndexedAtRole || role == IndexedAtLongRole) && index.row() >= 0
        && index.row() < m_cidList.count()) {
        const QString edited_at = m_viewPostHash.value(m_cidList.at(index.row())).post.editedAt;
        if (!edited_at.isEmpty())
            return LexiconsTypeUnknown::formatDateTime(edited_at, role == IndexedAtLongRole);
    }
    return TimelineListModel::data(index, role);
}

bool PostVersionListModel::getLatest()
{
    if (running() || postUri().isEmpty())
        return false;
    setRunning(true);

    updateContentFilterLabels([=]() {
        AppBskyFeedGetPostVersions *versions = new AppBskyFeedGetPostVersions(this);
        connect(versions, &AppBskyFeedGetPostVersions::finished, this, [=](bool success) {
            if (success) {
                copyFrom(toUniqueFeedViewPosts(versions->postsList()));
            } else {
                emit errorOccurred(versions->errorCode(), versions->errorMessage());
            }
            QTimer::singleShot(100, this, &PostVersionListModel::displayQueuedPosts);
            versions->deleteLater();
        });
        versions->setAccount(account());
        versions->setLabelers(labelerDids());
        versions->getPostVersions(postUri());
    });
    return true;
}

bool PostVersionListModel::getNext()
{
    // 全ての版が一度に取得されるので続きはない
    return false;
}

QString PostVersionListModel::postUri() const
{
    return m_postUri;
}

void PostVersionListModel::setPostUri(const QString &newPostUri)
{
    if (m_postUri == newPostUri)
        return;
    m_postUri = newPostUri;
    emit postUriChanged();
}

void PostVersionListModel::finishedDisplayingQueuedPosts()
{
    setRunning(false);
}

bool PostVersionListModel::mergesPostVersions() const
{
    return false;
}
