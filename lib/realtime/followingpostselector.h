#ifndef FOLLOWINGPOSTSELECTOR_H
#define FOLLOWINGPOSTSELECTOR_H

#include "abstractpostselector.h"

#include <QMutex>

namespace RealtimeFeed {

class FollowingPostSelector : public AbstractPostSelector
{
    Q_OBJECT
public:
    explicit FollowingPostSelector(QObject *parent = nullptr);

    virtual bool judge(const QJsonObject &object);
    virtual bool validate() const;
    virtual QStringList canContain() const;
    virtual void setFollowing(const QList<UserInfo> &following);
    virtual void setFollowers(const QList<UserInfo> &followers) { Q_UNUSED(followers) }
    virtual void setListMembers(const QList<UserInfo> &members) { Q_UNUSED(members) }
    virtual UserInfo getUser(const QString &did) const;

    virtual bool needFollowing() const;

private:
    bool containsUser(const QString &did) const;

    // 更新はセレクターのスレッド、参照はメインスレッドからも行うのでm_mutexで保護する
    mutable QMutex m_mutex;
    QHash<QString, UserInfo> m_following;
};

}

#endif // FOLLOWINGPOSTSELECTOR_H
