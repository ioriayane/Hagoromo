#ifndef SUBSCRIPTIONDOCUMENTSOURCE_H
#define SUBSCRIPTIONDOCUMENTSOURCE_H

#include "standardsite/abstractdocumentsource.h"
#include "standardsite/documentstreamsource.h"
#include "account/serviceendpointresolver.h"

#include <QHash>
#include <QSet>
#include <QStringList>

// 自分の購読情報(site.standard.graph.subscription)にあるpublicationのドキュメントを取得する
// 購読しているpublicationの所有者ごとにリポジトリのドキュメントを取得し、
// 購読しているpublicationに属するものだけを残す
class SubscriptionDocumentSource : public AbstractDocumentSource
{
    Q_OBJECT
public:
    explicit SubscriptionDocumentSource(QObject *parent = nullptr);

    void getLatest(Callback callback) override;
    void getNext(Callback callback) override;
    bool hasNext() const override;
    // 購読情報を取得し直し、各所有者の最新のドキュメントだけを取得する
    // 取得済みの所有者の続きの取得位置は変えない(新しく購読した所有者は続きを取得できるようにする)
    void refresh(Callback callback) override;

    // リアルタイムで受信する対象(所有者DIDごとの購読しているpublicationとPDS)
    QHash<QString, DocumentStreamSource::Target> streamTargets() const;
    // 最後に購読情報から取得し直し始めた時刻(unix時間のマイクロ秒)
    qint64 fetchStartedUs() const;

    // 購読情報を取得するページ数の上限(1ページ100件)
    static const int MAX_SUBSCRIPTION_PAGES;
    // 所有者ごとに1回で取得するドキュメントの件数
    static const int DOCUMENTS_PER_OWNER;
    // 同時に取得する所有者の数
    static const int MAX_CONCURRENT_OWNERS;

signals:
    // 購読情報から取得し直し終えた(streamTargets()が更新された)
    void ownersUpdated();

private:
    struct Owner
    {
        Owner() : loaded(false) { }
        QSet<QString> publications; // 購読しているpublicationのat-uri
        QString serviceEndpoint; // 解決済みのPDS(空は未解決)
        QString cursor;
        // 先頭のページから続きの取得位置を得られたか
        // (得られていない所有者は取得し直すときに先頭から取得して続きの取得位置を得る)
        bool loaded;
    };

    void startSubscriptions(bool refreshing, Callback callback);
    void listSubscriptions(const QString &cursor, int page, quint64 generation, bool refreshing,
                           Callback callback);
    void finishSubscriptions(bool refreshing, Callback callback);
    void fetchOwners(const QStringList &dids, const QSet<QString> &head_only_dids,
                     bool updating_owners, Callback callback);
    void startNextOwners();
    void fetchOwner(const QString &did, quint64 generation);
    void listDocuments(const QString &did, const QString &service_endpoint, quint64 generation);
    void finishOwner(const QString &did, const QList<StandardDocumentItem> &items,
                     quint64 generation);

    // 取得し直したときに前回の取得結果を捨てるための世代
    quint64 m_generation;
    qint64 m_fetchStartedUs;
    QHash<QString, Owner> m_owners; // [did]
    QStringList m_ownerOrder; // 購読情報に出てきた順のdid
    // 取得中の購読情報(取得し終えてからm_ownersへ反映する)
    QHash<QString, QSet<QString>> m_pendingPublications; // [did]
    QStringList m_pendingOrder;

    // 取得中の所有者の情報
    QStringList m_queue;
    // 続きの取得位置を変えずに最新のドキュメントだけを取得する所有者
    QSet<QString> m_headOnlyDids;
    int m_active;
    QList<StandardDocumentItem> m_batchItems;
    Callback m_batchCallback;
    // 取得中の処理が購読情報から取得し直したものか(終わったらownersUpdatedを通知する)
    bool m_batchUpdatesOwners;

    ServiceEndpointResolver m_serviceEndpointResolver;
};

#endif // SUBSCRIPTIONDOCUMENTSOURCE_H
