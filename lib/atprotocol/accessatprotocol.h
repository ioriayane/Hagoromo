#ifndef ACCESSATPROTOCOL_H
#define ACCESSATPROTOCOL_H

#include "atprotocol/lexicons.h"
#include "http/httpaccessmanager.h"
#include <QJsonObject>
#include <QNetworkReply>
#include <QObject>
#include <QUrl>

namespace AtProtocolInterface {

enum class AccountStatus : int {
    Unknown,
    Unauthorized,
    Authorized,
};

enum class AccountScope : int {
    DirectMessage,
    Mochott, // mochottの長文投稿の書き込み
    Chronosky, // Chronoskyの予約投稿(OAuthのみ)
};

enum class AuthType : int {
    Password, // createSession(アプリパスワード)、Bearer
    OAuth, // DPoPに紐づいたアクセストークン
};

struct RealtimeFeedRule
{
    QString id; // ルールを識別するID(利用者には表示しない)
    QString name;
    QString condition;
};

struct AccountData
{
    QString uuid; // 主にUIでカラムとの紐付け確認で使う
    bool is_main = false;

    QString service;
    QString identifier;
    QString password;
    QString service_endpoint;

    QString did;
    QString handle;
    QString email;
    QString accessJwt;
    QString refreshJwt;

    QString displayName;
    QString description;
    QString avatar;
    QString banner;

    QStringList post_languages; // BCP47形式で3つまで
    QString thread_gate_type; // everybody, nobody, choice
    QStringList thread_gate_options; // mentioned, followed, follower, at://uri
    bool post_gate_quote_enabled = true;
    QList<RealtimeFeedRule> realtime_feed_rules; // リアルタイムフィードのルールのJSON
    QStringList labeler_dids; // ラベラーのdid

    AccountStatus status = AccountStatus::Unknown;
    QList<AccountScope> scope;
    AuthType auth_type = AuthType::Password;

    bool isValid() const
    {
        return (service.startsWith("http") && did.startsWith("did:") && !accessJwt.isEmpty());
    }
    QString accountKey() const { return QString("%1_%2").arg(QUrl(service).host()).arg(did); }
};

// app.bsky.feed.postのレコードの作成に必要な情報（本文以外）
struct PostRecordData
{
    AtProtocolType::ComAtprotoRepoStrongRef::Main reply_parent;
    AtProtocolType::ComAtprotoRepoStrongRef::Main reply_root;
    AtProtocolType::ComAtprotoRepoStrongRef::Main embed_quote;
    QList<AtProtocolType::Blob> embed_image_blobs;
    QList<AtProtocolType::AppBskyRichtextFacet::Main> facets;
    QStringList post_languages;
    QString external_link_uri;
    QString external_link_title;
    QString external_link_description;
    QString feed_generator_link_uri;
    QString feed_generator_link_cid;
    QStringList self_labels;
    // mochottの長文投稿の記事(site.mochott.longPost)
    AtProtocolType::ComAtprotoRepoStrongRef::Main long_post;
};

class AtProtocolAccount : public QObject
{
    Q_OBJECT
public:
    explicit AtProtocolAccount(QObject *parent = nullptr);

    const AccountData &account() const;
    void setAccount(const AccountData &account);
    void setSession(const QString &did, const QString &handle, const QString &email,
                    const QString &access_jwt, const QString &refresh_jwt);
    const QStringList &labelers() const;
    void setLabelers(const QStringList &dids);
    QString service() const;
    void setService(const QString &newService);
    QString did() const;
    QString handle() const;
    QString email() const;
    QString displayName() const;
    QString accessJwt() const;
    QString refreshJwt() const;

    bool allowedScope(AccountScope scope) const;

protected:
    void setAccessToken(AuthType auth_type, const QString &access_jwt);

private:
    AccountData m_account;
};

class AccessAtProtocol : public AtProtocolAccount
{
    Q_OBJECT
public:
    explicit AccessAtProtocol(QObject *parent = nullptr);

    QString replyJson() const;
    QString errorCode() const;
    QString errorMessage() const;
    int httpStatusCode() const;
    QString cursor() const;
    void setCursor(const QString &newCursor);

    void appendRawHeader(const QString &name, const QString &value);
    void setContentType(const QString &newContentType);
    QString dPopNonce() const;
signals:
    void finished(bool success);

public slots:

protected:
    void get(const QString &endpoint, const QUrlQuery &query, const bool with_auth_header = true);
    void post(const QString &endpoint, const QByteArray &json, const bool with_auth_header = true);
    void postWithImage(const QString &endpoint, const QString &path);

    virtual bool parseJson(bool success, const QString reply_json) = 0;
    virtual bool recvImage(const QByteArray &data, const QString &content_type);
    // JSONとして扱わずrecvImage()に渡すContent-Type
    virtual bool isRawContentType(const QString &content_type) const;
    bool checkReply(HttpReply *reply);
    // 直前のcheckReply()でDPoPのnonceの更新を求められたか
    bool dPopNonceRequired() const;

    void setJsonBlob(const AtProtocolType::Blob &blob, QJsonObject &json_blob);
    void setJsonAspectRatio(const QSize &aspect_ratio, QJsonObject &json_aspect_ratio);

    QJsonObject makePostJsonObject(const QString &text, const PostRecordData &data);
    QJsonObject makeThreadGateJsonObject(const QString &uri,
                                         const AtProtocolType::ThreadGateType type,
                                         const QList<AtProtocolType::ThreadGateAllow> &allow_rules);
    QJsonObject
    makePostGateJsonObject(const QString &uri,
                           const AtProtocolType::AppBskyFeedPostgate::MainEmbeddingRulesType type,
                           const QStringList &detached_uris);
    QJsonObject makeTokimekiPollJsonObject(const QString &post_uri, const QString &post_cid,
                                           const QStringList &options, const int duration);

    QString m_listKey;

private:
    void sendGet(QNetworkRequest request, const QString &endpoint, const bool with_auth_header,
                 const bool retried);
    void sendPost(QNetworkRequest request, const QByteArray &data, const bool with_auth_header,
                  const bool retried);
    bool setAuthorizationHeader(QNetworkRequest &request, const QByteArray &method);
    // AccountDataのコピーが古くなっていても、アカウントの最新のアクセストークンで送る
    void applyLatestAccessToken(const QString &endpoint);
    // 再ログインが必要なアカウント、アクセストークンの期限が切れたアカウントのリクエストは送らない
    bool isSessionAvailable();
    bool canRetryWithDPopNonce(const bool with_auth_header, const bool retried) const;
    void setAdditionalRawHeader(QNetworkRequest &request);
    void setAtprotoProxyHeader(QNetworkRequest &request);

    static HttpAccessManager *m_manager;

    QString m_replyJson;
    QString m_errorCode;
    QString m_errorMessage;
    int m_httpStatusCode;
    QString m_cursor;

    QString m_contentType;
    QHash<QString, QString> m_additionalRawHeaders;
    QString m_dPopNonce;
    bool m_dPopNonceRequired;
    // PDSによるAPIのプロキシ先はアカウントごとに置き換えて使う可能性あり（将来的に）
    QHash<QString, QString> m_atprotoProxyDids;
    QStringList m_excludedAtprotoProxyEndpoints;
};
}

Q_DECLARE_METATYPE(AtProtocolInterface::AccountStatus)
Q_DECLARE_METATYPE(AtProtocolInterface::AuthType)
Q_DECLARE_METATYPE(AtProtocolInterface::AccountData)

#endif // ACCESSATPROTOCOL_H
