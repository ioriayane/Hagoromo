#ifndef COMATPROTOREPOGETRECORDEX_H
#define COMATPROTOREPOGETRECORDEX_H

#include "atprotocol/com/atproto/repo/comatprotorepogetrecord.h"

#include <QJsonObject>

namespace AtProtocolInterface {

class ComAtprotoRepoGetRecordEx : public ComAtprotoRepoGetRecord
{
public:
    explicit ComAtprotoRepoGetRecordEx(QObject *parent = nullptr);

    void profile(const QString &did);
    void list(const QString &did, const QString &rkey);
    void postGate(const QString &did, const QString &rkey);
    void skyBlurPost(const QString &did, const QString &rkey);
    void notificationDeclaration(const QString &did);
    void profileLink(const QString &did, const QString &rkey);
    // 他のアカウントのPDSにある公開レコードを取得する
    // 接続先が信頼できないPDSの場合があるので認証情報は送らない
    void standardPublication(const QString &did, const QString &rkey);
    void standardDocument(const QString &did, const QString &rkey);

    const QJsonObject &rawValue() const;

private:
    virtual bool parseJson(bool success, const QString reply_json);
    void getPublicRecord(const QString &repo, const QString &collection, const QString &rkey);

    QJsonObject m_rawValue;
};

}

#endif // COMATPROTOREPOGETRECORDEX_H
