#include "blogclient.h"
#include "atprotocol/accessatprotocol.h"
#include "atprotocol/com/atproto/repo/comatprotorepoapplywrites.h"
#include "atprotocol/com/atproto/repo/comatprotorepogetrecord.h"
#include "atprotocol/com/atproto/repo/comatprotorepolistrecords.h"
#include "atprotocol/com/atproto/repo/comatprotorepouploadblob.h"
#include "atprotocol/com/atproto/server/comatprotoservercreatesession.h"
#include "atprotocol/com/atproto/server/comatprotoserverrefreshsession.h"

#include <QEventLoop>
#include <QJsonDocument>

using namespace AtProtocolInterface;

const int BlogClient::TOKEN_MARGIN_SECS = 60;
const int BlogClient::IMAGE_SIZE_LIMIT = 1000000;

BlogClient::BlogClient(const SessionStore &store, const QString &account, QObject *parent)
    : QObject { parent }, m_store(store), m_account(account)
{
}

bool BlogClient::login(const QString &service, const QString &identifier, const QString &password)
{
    ComAtprotoServerCreateSession api;
    AccountData account;
    account.service = service;
    api.setAccount(account);
    if (!wait(&api, [&](AccessAtProtocol *) {
            api.createSession(identifier, password, QString(), false);
        })) {
        setError(&api);
        return false;
    }
    Session session;
    session.did = api.did();
    session.handle = api.handle();
    session.accessJwt = api.accessJwt();
    session.refreshJwt = api.refreshJwt();
    // 以降はアカウントのPDSへ直接接続する(わからなければログインした接続先)
    const QJsonObject reply = QJsonDocument::fromJson(api.replyJson().toUtf8()).object();
    session.service = pdsFromDidDoc(reply.value("didDoc").toObject());
    if (session.service.isEmpty()) {
        session.service = service;
    }
    if (!m_store.save(m_account, session)) {
        m_errorCode.clear();
        m_errorMessage =
                QStringLiteral("Failed to save the session: ") + m_store.filePath(m_account);
        return false;
    }
    m_session = session;
    return true;
}

bool BlogClient::ensureSession()
{
    if (!m_session.isValid()) {
        if (!m_store.load(m_account, m_session)) {
            m_errorCode.clear();
            m_errorMessage =
                    QString("No session for the account '%1'. Run login first.").arg(m_account);
            return false;
        }
    }
    if (isTokenExpired(m_session.accessJwt, QDateTime::currentDateTimeUtc(), TOKEN_MARGIN_SECS)) {
        return refresh();
    }
    return true;
}

Session BlogClient::session() const
{
    return m_session;
}

QString BlogClient::errorCode() const
{
    return m_errorCode;
}

QString BlogClient::errorMessage() const
{
    return m_errorMessage;
}

bool BlogClient::listRecords(const QString &repo, const QString &collection,
                             QList<RecordItem> &records)
{
    records.clear();
    QString cursor;
    do {
        QString next_cursor;
        const bool success = request(
                [](QObject *parent) -> AccessAtProtocol * {
                    return new ComAtprotoRepoListRecords(parent);
                },
                [&](AccessAtProtocol *api) {
                    static_cast<ComAtprotoRepoListRecords *>(api)->listRecords(repo, collection,
                                                                               100, cursor, false);
                },
                [&](AccessAtProtocol *api) {
                    // 未知のコレクションも扱えるように応答のJSONをそのまま使う
                    const QJsonObject reply =
                            QJsonDocument::fromJson(api->replyJson().toUtf8()).object();
                    for (const auto &value : reply.value("records").toArray()) {
                        const QJsonObject json = value.toObject();
                        RecordItem item;
                        item.uri = json.value("uri").toString();
                        item.cid = json.value("cid").toString();
                        item.rkey = item.uri.split("/").last();
                        item.value = json.value("value").toObject();
                        records.append(item);
                    }
                    if (!reply.value("records").toArray().isEmpty()) {
                        next_cursor = reply.value("cursor").toString();
                    }
                });
        if (!success)
            return false;
        cursor = next_cursor;
    } while (!cursor.isEmpty());
    return true;
}

bool BlogClient::getRecord(const QString &repo, const QString &collection, const QString &rkey,
                           RecordItem &record)
{
    return request(
            [](QObject *parent) -> AccessAtProtocol * {
                return new ComAtprotoRepoGetRecord(parent);
            },
            [&](AccessAtProtocol *api) {
                static_cast<ComAtprotoRepoGetRecord *>(api)->getRecord(repo, collection, rkey,
                                                                       QString());
            },
            [&](AccessAtProtocol *api) {
                const QJsonObject reply =
                        QJsonDocument::fromJson(api->replyJson().toUtf8()).object();
                record.uri = reply.value("uri").toString();
                record.cid = reply.value("cid").toString();
                record.rkey = rkey;
                record.value = reply.value("value").toObject();
            });
}

bool BlogClient::applyWrites(const QJsonArray &writes)
{
    if (writes.isEmpty())
        return true;
    return request(
            [](QObject *parent) -> AccessAtProtocol * {
                return new ComAtprotoRepoApplyWrites(parent);
            },
            [&](AccessAtProtocol *api) {
                // PDSが知らないlexiconを含むので検証しない
                static_cast<ComAtprotoRepoApplyWrites *>(api)->applyWrites(m_session.did, false,
                                                                           writes, QString());
            },
            [](AccessAtProtocol *) {});
}

bool BlogClient::uploadBlob(const QString &path, BlogRecords::BlobRef &blob)
{
    return request(
            [](QObject *parent) -> AccessAtProtocol * {
                return new ComAtprotoRepoUploadBlob(parent);
            },
            [&](AccessAtProtocol *api) {
                static_cast<ComAtprotoRepoUploadBlob *>(api)->uploadBlob(path, IMAGE_SIZE_LIMIT);
            },
            [&](AccessAtProtocol *api) {
                ComAtprotoRepoUploadBlob *upload = static_cast<ComAtprotoRepoUploadBlob *>(api);
                blob.cid = upload->cid();
                blob.mimeType = upload->mimeType();
                blob.size = upload->size();
            });
}

QJsonObject BlogClient::writeCreate(const QString &collection, const QString &rkey,
                                    const QJsonObject &record)
{
    QJsonObject write;
    write.insert("$type", "com.atproto.repo.applyWrites#create");
    write.insert("collection", collection);
    write.insert("rkey", rkey);
    write.insert("value", record);
    return write;
}

QJsonObject BlogClient::writeUpdate(const QString &collection, const QString &rkey,
                                    const QJsonObject &record)
{
    QJsonObject write;
    write.insert("$type", "com.atproto.repo.applyWrites#update");
    write.insert("collection", collection);
    write.insert("rkey", rkey);
    write.insert("value", record);
    return write;
}

QJsonObject BlogClient::writeDelete(const QString &collection, const QString &rkey)
{
    QJsonObject write;
    write.insert("$type", "com.atproto.repo.applyWrites#delete");
    write.insert("collection", collection);
    write.insert("rkey", rkey);
    return write;
}

bool BlogClient::isTokenExpired(const QString &jwt, const QDateTime &now, int margin_secs)
{
    const QStringList items = jwt.split(".");
    if (items.length() != 3)
        return true;
    const QByteArray payload = QByteArray::fromBase64(
            items.at(1).toUtf8(), QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
    const QJsonObject json = QJsonDocument::fromJson(payload).object();
    if (!json.contains("exp"))
        return true;
    const qint64 exp = static_cast<qint64>(json.value("exp").toDouble());
    return now.toSecsSinceEpoch() + margin_secs >= exp;
}

QString BlogClient::pdsFromDidDoc(const QJsonObject &did_doc)
{
    const QString did = did_doc.value("id").toString();
    for (const auto &value : did_doc.value("service").toArray()) {
        const QJsonObject service = value.toObject();
        const QString id = service.value("id").toString();
        if ((id == "#atproto_pds" || id == did + "#atproto_pds")
            && service.value("type").toString() == "AtprotoPersonalDataServer") {
            return service.value("serviceEndpoint").toString();
        }
    }
    return QString();
}

bool BlogClient::refresh()
{
    ComAtprotoServerRefreshSession api;
    // refreshSessionはrefreshJwtで認証する
    AccountData account = accountData();
    account.accessJwt = m_session.refreshJwt;
    api.setAccount(account);
    if (!wait(&api, [&](AccessAtProtocol *) { api.refreshSession(); })) {
        setError(&api);
        m_errorMessage =
                QString("Failed to refresh the session (%1). Run login again.").arg(m_errorMessage);
        return false;
    }
    m_session.accessJwt = api.accessJwt();
    m_session.refreshJwt = api.refreshJwt();
    // refreshJwtも置き換わるので、保存できないと次回は再ログインが必要になる
    if (!m_store.save(m_account, m_session)) {
        m_errorCode.clear();
        m_errorMessage =
                QStringLiteral("Failed to save the session: ") + m_store.filePath(m_account);
        return false;
    }
    return true;
}

AccountData BlogClient::accountData() const
{
    AccountData account;
    account.service = m_session.service;
    account.service_endpoint = m_session.service;
    account.did = m_session.did;
    account.handle = m_session.handle;
    account.accessJwt = m_session.accessJwt;
    account.refreshJwt = m_session.refreshJwt;
    return account;
}

bool BlogClient::request(std::function<AccessAtProtocol *(QObject *)> create,
                         std::function<void(AccessAtProtocol *)> start,
                         std::function<void(AccessAtProtocol *)> done)
{
    if (!ensureSession())
        return false;
    for (int i = 0; i < 2; i++) {
        QObject parent;
        AccessAtProtocol *api = create(&parent);
        api->setAccount(accountData());
        if (wait(api, start)) {
            done(api);
            return true;
        }
        setError(api);
        if (i == 0 && api->errorCode() == QStringLiteral("ExpiredToken")) {
            // 期限の判定より先に失効していたときは更新して送り直す
            if (!refresh())
                return false;
            continue;
        }
        return false;
    }
    return false;
}

bool BlogClient::wait(AccessAtProtocol *api, std::function<void(AccessAtProtocol *)> start)
{
    QEventLoop loop;
    bool finished = false;
    bool result = false;
    connect(api, &AccessAtProtocol::finished, &loop, [&](bool success) {
        finished = true;
        result = success;
        loop.quit();
    });
    start(api);
    // 送信前に失敗したときは開始の中で完了している
    if (!finished) {
        loop.exec();
    }
    return result;
}

void BlogClient::setError(AccessAtProtocol *api)
{
    m_errorCode = api->errorCode();
    m_errorMessage = api->errorCode();
    if (!api->errorMessage().isEmpty()) {
        m_errorMessage += QStringLiteral(": ") + api->errorMessage();
    }
}
