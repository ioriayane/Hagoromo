#ifndef SESSIONSTORE_H
#define SESSIONSTORE_H

#include <QString>

// ログインで得たセッション
// (毎回createSessionを呼ぶとレートリミットにかかりやすいので保存して使い回す)
struct Session
{
    QString did;
    QString handle;
    QString service; // 接続先(PDS)
    QString accessJwt;
    QString refreshJwt;

    bool isValid() const
    {
        return !did.isEmpty() && !service.isEmpty() && !accessJwt.isEmpty()
                && !refreshJwt.isEmpty();
    }
};

// セッションをアカウント(--accountで指定する名前)ごとにファイルへ保存する
// トークンは暗号化し、ファイルは所有者だけが読み書きできるようにする
class SessionStore
{
public:
    // directoryが空ならユーザーごとの設定フォルダを使う
    explicit SessionStore(const QString &directory = QString());

    QString directory() const;
    QString filePath(const QString &account) const;
    // アカウント名として使えるか(ファイル名に使うため英数字と-_だけ)
    static bool isValidAccountName(const QString &account);

    bool load(const QString &account, Session &session) const;
    bool save(const QString &account, const Session &session) const;
    bool remove(const QString &account) const;

private:
    QString m_directory;
};

#endif // SESSIONSTORE_H
