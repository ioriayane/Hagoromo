#include "sessionstore.h"
#include "crypto/encryption.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>

SessionStore::SessionStore(const QString &directory) : m_directory(directory)
{
    if (m_directory.isEmpty()) {
        m_directory = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    }
}

QString SessionStore::directory() const
{
    return m_directory;
}

QString SessionStore::filePath(const QString &account) const
{
    return QDir(m_directory).absoluteFilePath(QString("session_%1.json").arg(account));
}

bool SessionStore::isValidAccountName(const QString &account)
{
    static const QRegularExpression name(QStringLiteral("^[A-Za-z0-9_-]{1,64}$"));
    return name.match(account).hasMatch();
}

bool SessionStore::load(const QString &account, Session &session) const
{
    if (!isValidAccountName(account))
        return false;
    QFile file(filePath(account));
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QJsonObject json = QJsonDocument::fromJson(file.readAll()).object();
    Encryption encryption;
    session.did = json.value("did").toString();
    session.handle = json.value("handle").toString();
    session.service = json.value("service").toString();
    session.accessJwt = encryption.decrypt(json.value("access_jwt").toString());
    session.refreshJwt = encryption.decrypt(json.value("refresh_jwt").toString());
    return session.isValid();
}

bool SessionStore::save(const QString &account, const Session &session) const
{
    if (!isValidAccountName(account) || !session.isValid())
        return false;
    if (!QDir().mkpath(m_directory))
        return false;
    Encryption encryption;
    QJsonObject json;
    json.insert("did", session.did);
    json.insert("handle", session.handle);
    json.insert("service", session.service);
    json.insert("access_jwt", encryption.encrypt(session.accessJwt));
    json.insert("refresh_jwt", encryption.encrypt(session.refreshJwt));

    // 新しく作るときも所有者だけが読み書きできる状態で作る
    const QFileDevice::Permissions permissions = QFileDevice::ReadOwner | QFileDevice::WriteOwner;
    QFile file(filePath(account));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate, permissions))
        return false;
    file.setPermissions(permissions);
    const QByteArray data = QJsonDocument(json).toJson();
    const bool written = (file.write(data) == data.size());
    file.close();
    return written;
}

bool SessionStore::remove(const QString &account) const
{
    if (!isValidAccountName(account))
        return false;
    QFile file(filePath(account));
    if (!file.exists())
        return true;
    return file.remove();
}
