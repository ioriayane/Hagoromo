#include "comatprotorepogetrecordex.h"

#include <QJsonDocument>
#include <QUrlQuery>

namespace AtProtocolInterface {

ComAtprotoRepoGetRecordEx::ComAtprotoRepoGetRecordEx(QObject *parent)
    : ComAtprotoRepoGetRecord { parent }
{
}

void ComAtprotoRepoGetRecordEx::profile(const QString &did)
{
    getRecord(did, QStringLiteral("app.bsky.actor.profile"), QStringLiteral("self"), QString());
}

void ComAtprotoRepoGetRecordEx::list(const QString &did, const QString &rkey)
{
    getRecord(did, QStringLiteral("app.bsky.graph.list"), rkey, QString());
}

void ComAtprotoRepoGetRecordEx::postGate(const QString &did, const QString &rkey)
{
    getRecord(did, QStringLiteral("app.bsky.feed.postgate"), rkey, QString());
}

void ComAtprotoRepoGetRecordEx::skyBlurPost(const QString &did, const QString &rkey)
{
    getRecord(did, QStringLiteral("uk.skyblur.post"), rkey, QString());
}

void ComAtprotoRepoGetRecordEx::notificationDeclaration(const QString &did)
{
    getRecord(did, QStringLiteral("app.bsky.notification.declaration"), QStringLiteral("self"),
              QString());
}

void ComAtprotoRepoGetRecordEx::profileLink(const QString &did, const QString &rkey)
{
    getRecord(did, QStringLiteral("app.bsky.actor.link"), rkey, QString());
}

void ComAtprotoRepoGetRecordEx::standardPublication(const QString &did, const QString &rkey)
{
    getPublicRecord(did, QStringLiteral("site.standard.publication"), rkey);
}

void ComAtprotoRepoGetRecordEx::standardDocument(const QString &did, const QString &rkey)
{
    getPublicRecord(did, QStringLiteral("site.standard.document"), rkey);
}

void ComAtprotoRepoGetRecordEx::getPublicRecord(const QString &repo, const QString &collection,
                                                const QString &rkey)
{
    QUrlQuery url_query;
    url_query.addQueryItem(QStringLiteral("repo"), repo);
    url_query.addQueryItem(QStringLiteral("collection"), collection);
    url_query.addQueryItem(QStringLiteral("rkey"), rkey);

    get(QStringLiteral("xrpc/com.atproto.repo.getRecord"), url_query, false);
}

const QJsonObject &ComAtprotoRepoGetRecordEx::rawValue() const
{
    return m_rawValue;
}

bool ComAtprotoRepoGetRecordEx::parseJson(bool success, const QString reply_json)
{
    success = ComAtprotoRepoGetRecord::parseJson(success, reply_json);
    if (success) {
        m_rawValue =
                QJsonDocument::fromJson(reply_json.toUtf8()).object().value("value").toObject();
    }

    return success;
}

}
