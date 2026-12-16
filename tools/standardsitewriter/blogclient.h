#ifndef BLOGCLIENT_H
#define BLOGCLIENT_H

#include "blogrecords.h"
#include "sessionstore.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QString>
#include <functional>

namespace AtProtocolInterface {
class AccessAtProtocol;
struct AccountData;
}

struct RecordItem
{
    QString uri;
    QString cid;
    QString rkey;
    QJsonObject value;
};

// コマンドラインツール用にリクエストの完了を待って結果を返すクライアント
// 保存したセッションを使い、アクセストークンの期限が切れていたら更新して保存し直す
class BlogClient : public QObject
{
    Q_OBJECT
public:
    BlogClient(const SessionStore &store, const QString &account, QObject *parent = nullptr);

    // アプリパスワードでログインしてセッションを保存する(パスワードは保存しない)
    bool login(const QString &service, const QString &identifier, const QString &password);
    // 保存したセッションを読み込み、期限が切れていたら更新する
    bool ensureSession();
    Session session() const;
    QString errorCode() const;
    QString errorMessage() const;

    bool listRecords(const QString &repo, const QString &collection, QList<RecordItem> &records);
    bool getRecord(const QString &repo, const QString &collection, const QString &rkey,
                   RecordItem &record);
    // 複数の書き込みを1回のコミットにまとめる(検証しない)
    bool applyWrites(const QJsonArray &writes);
    bool uploadBlob(const QString &path, BlogRecords::BlobRef &blob);

    static QJsonObject writeCreate(const QString &collection, const QString &rkey,
                                   const QJsonObject &record);
    static QJsonObject writeUpdate(const QString &collection, const QString &rkey,
                                   const QJsonObject &record);
    static QJsonObject writeDelete(const QString &collection, const QString &rkey);

    // JWTの期限(exp)が切れている(またはmargin_secs以内に切れる)か
    static bool isTokenExpired(const QString &jwt, const QDateTime &now, int margin_secs);
    // createSessionの応答のdidDocからPDSを取り出す(なければ空)
    static QString pdsFromDidDoc(const QJsonObject &did_doc);

    // アクセストークンの期限が切れたとみなす残り時間(秒)
    static const int TOKEN_MARGIN_SECS;
    // 画像の上限(site.standard.*のcoverImage/iconのmaxSize)
    static const int IMAGE_SIZE_LIMIT;

private:
    bool refresh();
    AtProtocolInterface::AccountData accountData() const;
    // リクエストを送って完了を待つ。アクセストークンの期限切れなら更新して1回だけ送り直す
    bool request(std::function<AtProtocolInterface::AccessAtProtocol *(QObject *parent)> create,
                 std::function<void(AtProtocolInterface::AccessAtProtocol *)> start,
                 std::function<void(AtProtocolInterface::AccessAtProtocol *)> done);
    bool wait(AtProtocolInterface::AccessAtProtocol *api,
              std::function<void(AtProtocolInterface::AccessAtProtocol *)> start);
    void setError(AtProtocolInterface::AccessAtProtocol *api);

    const SessionStore &m_store;
    QString m_account;
    Session m_session;
    QString m_errorCode;
    QString m_errorMessage;
};

#endif // BLOGCLIENT_H
