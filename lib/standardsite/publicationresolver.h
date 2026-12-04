#ifndef PUBLICATIONRESOLVER_H
#define PUBLICATIONRESOLVER_H

#include "atprotocol/accessatprotocol.h"
#include "standardsite/standarddocumentitem.h"

#include <QHash>
#include <QObject>
#include <functional>

// publicationのat-uriからpublicationのレコードを取得する
// 取得結果はat-uriごとに保持し、同じpublicationを何度も取得しない
// 接続先は他のアカウントのPDS(信頼できるとは限らない)なので認証情報は送らない
// PDSはアカウントに依存しないように空ではなく実際のURLで保持する
class PublicationResolver : public QObject
{
    Q_OBJECT
public:
    enum class Status : int {
        Unknown,
        Resolving,
        Resolved,
        Failed,
    };

    explicit PublicationResolver(QObject *parent = nullptr);

    AtProtocolInterface::AccountData account() const;
    void setAccount(const AtProtocolInterface::AccountData &account);
    QString plcDirectory() const;
    void setPlcDirectory(const QString &newPlcDirectory);

    // 解決済みのPDSを登録する(空は自分のPDSとして扱い、didが自分の場合だけ登録する)
    void setServiceEndpoint(const QString &did, const QString &service_endpoint);

    // 未取得なら取得を開始する。取得中・取得済み・失敗済みなら何もしない
    void resolve(const QString &uri);

    // 取得に失敗したpublicationを再取得できるようにする
    void resetFailed();

    Status status(const QString &uri) const;
    StandardPublicationItem publication(const QString &uri) const;

signals:
    // 取得が終わったとき(成功・失敗とも)
    void resolved(const QString &uri, bool success);

private:
    typedef std::function<void(bool success, const QString &service_endpoint)> EndpointCallback;

    void resolveServiceEndpoint(const QString &did, EndpointCallback callback);
    void getPublication(const QString &uri, const QString &did, const QString &rkey,
                        const QString &service_endpoint);
    void finish(const QString &uri, bool success);
    QString accountServiceEndpoint() const;

    AtProtocolInterface::AccountData m_account;
    QString m_plcDirectory;
    QHash<QString, StandardPublicationItem> m_publications; // [uri]
    QHash<QString, Status> m_status; // [uri]
    QHash<QString, QString> m_serviceEndpoints; // [did]
    QHash<QString, QList<EndpointCallback>> m_pendingEndpoints; // [did]
};

#endif // PUBLICATIONRESOLVER_H
