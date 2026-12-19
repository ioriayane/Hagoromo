#include "followerspostselector.h"

#include <QMutexLocker>

namespace RealtimeFeed {

FollowersPostSelector::FollowersPostSelector(QObject *parent) : AbstractPostSelector { parent }
{
    setType("followers");
    setDisplayType(tr("Followers"));
}

bool FollowersPostSelector::judge(const QJsonObject &object)
{
    if (!ready())
        return false;

    // 他人の自分をフォローするデータのとき追加する
    // deleteのときは消す
    if (!isMy(object)) {
        QJsonObject op = getOperation(object, "app.bsky.graph.follow");
        if (!op.isEmpty()) {
            QString action = op.value("action").toString();
            if (action == "create") {
                QString path = op.value("path").toString();
                QJsonObject block = getBlock(object, path);
                if (!block.isEmpty()) {
                    QString subject = block.value("value").toObject().value("subject").toString();
                    if (subject == did()) {
                        UserInfo user;
                        user.did = getRepo(object);
                        user.rkey = extractRkey(path);
                        QMutexLocker locker(&m_mutex);
                        m_followers[user.did] = user;
                    }
                }
            } else if (action == "delete") {
                QString rkey = extractRkey(op.value("path").toString());
                if (!rkey.isEmpty()) {
                    QString user_did = getRepo(object);
                    QMutexLocker locker(&m_mutex);
                    for (const auto &user : std::as_const(m_followers)) {
                        if (user.rkey == rkey && user.did == user_did) {
                            m_followers.remove(user.did);
                            break;
                        }
                    }
                }
            }
        }
    }
    return isTarget(object) && containsUser(getRepo(object)) && matchImageCondition(object)
            && matchMovieCondition(object) && matchQuoteCondition(object)
            && matchRepostCondition(object);
}

bool FollowersPostSelector::validate() const
{
    return true;
}

QStringList FollowersPostSelector::canContain() const
{
    return QStringList();
}

void FollowersPostSelector::setFollowers(const QList<UserInfo> &followers)
{
    AbstractPostSelector::setFollowers(followers);
    QMutexLocker locker(&m_mutex);
    for (const auto &user : followers) {
        m_followers[user.did] = user;
    }
}

UserInfo FollowersPostSelector::getUser(const QString &did) const
{
    {
        QMutexLocker locker(&m_mutex);
        if (m_followers.contains(did)) {
            return m_followers.value(did);
        }
    }
    return AbstractPostSelector::getUser(did);
}

bool FollowersPostSelector::containsUser(const QString &did) const
{
    QMutexLocker locker(&m_mutex);
    return m_followers.contains(did);
}

bool FollowersPostSelector::needFollowers() const
{
    return true;
}
}
