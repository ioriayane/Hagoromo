#ifndef FOLLOWERSPOSTSELECTOR_H
#define FOLLOWERSPOSTSELECTOR_H

#include "abstractpostselector.h"

#include <QMutex>

namespace RealtimeFeed {

class FollowersPostSelector : public AbstractPostSelector
{
    Q_OBJECT
public:
    explicit FollowersPostSelector(QObject *parent = nullptr);

    virtual bool judge(const QJsonObject &object);
    virtual bool validate() const;
    virtual QStringList canContain() const;
    virtual void setFollowing(const QList<UserInfo> &following) { Q_UNUSED(following) }
    virtual void setFollowers(const QList<UserInfo> &followers);
    virtual void setListMembers(const QList<UserInfo> &members) { Q_UNUSED(members) }
    virtual UserInfo getUser(const QString &did) const;

    virtual bool needFollowers() const;

private:
    bool containsUser(const QString &did) const;

    // 更新はセレクターのスレッド、参照はメインスレッドからも行うのでm_mutexで保護する
    mutable QMutex m_mutex;
    QHash<QString, UserInfo> m_followers;
};

}

#endif // FOLLOWERSPOSTSELECTOR_H
