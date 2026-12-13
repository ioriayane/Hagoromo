#include "subscriptiondocumentsource.h"
#include "atprotocol/lexicons_func_unknown.h"
#include "extension/com/atproto/repo/comatprotorepolistrecordsex.h"

#include <QDateTime>

using AtProtocolInterface::ComAtprotoRepoListRecordsEx;
using namespace AtProtocolType;

#define PUBLICATION_COLLECTION QStringLiteral("site.standard.publication")

const int SubscriptionDocumentSource::MAX_SUBSCRIPTION_PAGES = 10;
const int SubscriptionDocumentSource::DOCUMENTS_PER_OWNER = 10;
const int SubscriptionDocumentSource::MAX_CONCURRENT_OWNERS = 4;

SubscriptionDocumentSource::SubscriptionDocumentSource(QObject *parent)
    : AbstractDocumentSource { parent },
      m_generation(0),
      m_fetchStartedUs(0),
      m_active(0),
      m_batchUpdatesOwners(false)
{
    // 所有者ごとのPDSの解決の失敗はその所有者を飛ばすだけにする(エラーとして通知しない)
}

void SubscriptionDocumentSource::getLatest(Callback callback)
{
    m_owners.clear();
    m_ownerOrder.clear();
    startSubscriptions(false, callback);
}

void SubscriptionDocumentSource::refresh(Callback callback)
{
    if (m_owners.isEmpty()) {
        // まだ取得していない(または購読がなかった)ときは最初から取得する
        getLatest(callback);
        return;
    }
    startSubscriptions(true, callback);
}

QHash<QString, DocumentStreamSource::Target> SubscriptionDocumentSource::streamTargets() const
{
    QHash<QString, DocumentStreamSource::Target> targets;
    for (auto it = m_owners.cbegin(); it != m_owners.cend(); ++it) {
        DocumentStreamSource::Target target;
        target.publications = it.value().publications;
        target.serviceEndpoint = it.value().serviceEndpoint;
        targets.insert(it.key(), target);
    }
    return targets;
}

qint64 SubscriptionDocumentSource::fetchStartedUs() const
{
    return m_fetchStartedUs;
}

void SubscriptionDocumentSource::startSubscriptions(bool refreshing, Callback callback)
{
    m_generation++;
    // リアルタイムの受信はこの時刻から始めれば取得中に作成されたドキュメントも取りこぼさない
    m_fetchStartedUs = QDateTime::currentMSecsSinceEpoch() * 1000;
    m_pendingPublications.clear();
    m_pendingOrder.clear();
    m_queue.clear();
    m_headOnlyDids.clear();
    m_active = 0;
    m_batchItems.clear();
    m_batchCallback = nullptr;
    m_batchUpdatesOwners = false;

    if (account().did.isEmpty()) {
        callback(false, QList<StandardDocumentItem>());
        return;
    }
    listSubscriptions(QString(), 0, m_generation, refreshing, callback);
}

void SubscriptionDocumentSource::getNext(Callback callback)
{
    QStringList dids;
    const QStringList order = m_ownerOrder;
    for (const auto &did : order) {
        if (!m_owners.value(did).cursor.isEmpty()) {
            dids.append(did);
        }
    }
    if (dids.isEmpty()) {
        callback(true, QList<StandardDocumentItem>());
        return;
    }
    fetchOwners(dids, QSet<QString>(), false, callback);
}

bool SubscriptionDocumentSource::hasNext() const
{
    for (const auto &owner : m_owners) {
        if (!owner.cursor.isEmpty())
            return true;
    }
    return false;
}

void SubscriptionDocumentSource::listSubscriptions(const QString &cursor, int page,
                                                   quint64 generation, bool refreshing,
                                                   Callback callback)
{
    // 自分の購読情報は自分のPDSにある
    ComAtprotoRepoListRecordsEx *list = new ComAtprotoRepoListRecordsEx(this);
    connect(list, &ComAtprotoRepoListRecordsEx::finished, this, [=](bool success) {
        list->deleteLater();
        if (generation != m_generation)
            return;
        if (!success) {
            emit errorOccurred(list->errorCode(), list->errorMessage());
            callback(false, QList<StandardDocumentItem>());
            return;
        }
        for (const auto &r : list->recordsList()) {
            if (!r.value.canConvert<SiteStandardGraphSubscription::Main>())
                continue;
            const QString publication =
                    LexiconsTypeUnknown::fromQVariant<SiteStandardGraphSubscription::Main>(r.value)
                            .publication;
            // at://did/site.standard.publication/rkey
            const QStringList items = publication.split("/");
            if (!publication.startsWith("at://") || items.length() != 5 || items.at(2).isEmpty()
                || items.at(3) != PUBLICATION_COLLECTION || items.at(4).isEmpty()) {
                continue;
            }
            const QString did = items.at(2);
            if (!m_pendingPublications.contains(did)) {
                m_pendingOrder.append(did);
            }
            m_pendingPublications[did].insert(publication);
        }
        if (!list->recordsList().isEmpty() && !list->cursor().isEmpty()
            && (page + 1) < MAX_SUBSCRIPTION_PAGES) {
            listSubscriptions(list->cursor(), page + 1, generation, refreshing, callback);
        } else {
            finishSubscriptions(refreshing, callback);
        }
    });
    list->setAccount(account());
    list->listStandardSubscriptions(account().did, cursor);
}

void SubscriptionDocumentSource::finishSubscriptions(bool refreshing, Callback callback)
{
    // 購読情報の内容で所有者を置き換える(購読をやめた所有者は取り除く)
    // 取得し直したときは取得済みの所有者のPDSと続きの取得位置を引き継ぐ
    QHash<QString, Owner> owners;
    QSet<QString> head_only_dids;
    const QStringList order = m_pendingOrder;
    for (const auto &did : order) {
        Owner owner;
        if (refreshing && m_owners.contains(did)) {
            owner = m_owners.value(did);
            if (owner.loaded) {
                head_only_dids.insert(did);
            } else {
                owner.cursor.clear();
            }
        }
        owner.publications = m_pendingPublications.value(did);
        owners.insert(did, owner);
    }
    m_owners = owners;
    m_ownerOrder = order;
    m_pendingPublications.clear();
    m_pendingOrder.clear();

    if (m_ownerOrder.isEmpty()) {
        emit ownersUpdated();
        callback(true, QList<StandardDocumentItem>());
    } else {
        fetchOwners(m_ownerOrder, head_only_dids, true, callback);
    }
}

void SubscriptionDocumentSource::fetchOwners(const QStringList &dids,
                                             const QSet<QString> &head_only_dids,
                                             bool updating_owners, Callback callback)
{
    m_queue = dids;
    m_headOnlyDids = head_only_dids;
    m_active = 0;
    m_batchItems.clear();
    m_batchCallback = callback;
    m_batchUpdatesOwners = updating_owners;
    startNextOwners();
}

void SubscriptionDocumentSource::startNextOwners()
{
    // 購読数が多いときに一度に大量に接続しないように同時に取得する数を制限する
    while (m_active < MAX_CONCURRENT_OWNERS && !m_queue.isEmpty()) {
        m_active++;
        fetchOwner(m_queue.takeFirst(), m_generation);
    }
}

void SubscriptionDocumentSource::fetchOwner(const QString &did, quint64 generation)
{
    const QString service_endpoint = m_owners.value(did).serviceEndpoint;
    if (!service_endpoint.isEmpty()) {
        listDocuments(did, service_endpoint, generation);
        return;
    }
    // ドキュメントは所有者のPDSから取得する
    m_serviceEndpointResolver.setPlcDirectory(plcDirectory());
    m_serviceEndpointResolver.resolve(
            account(), did, QString(), [=](bool success, const QString &endpoint) {
                if (generation != m_generation)
                    return;
                if (!success) {
                    finishOwner(did, QList<StandardDocumentItem>(), generation);
                    return;
                }
                listDocuments(did, endpoint, generation);
            });
}

void SubscriptionDocumentSource::listDocuments(const QString &did, const QString &service_endpoint,
                                               quint64 generation)
{
    ComAtprotoRepoListRecordsEx *list = new ComAtprotoRepoListRecordsEx(this);
    connect(list, &ComAtprotoRepoListRecordsEx::finished, this, [=](bool success) {
        list->deleteLater();
        if (generation != m_generation)
            return;
        QList<StandardDocumentItem> items;
        if (!m_owners.contains(did)) {
            finishOwner(did, items, generation);
            return;
        }
        Owner &owner = m_owners[did];
        const bool head_only = m_headOnlyDids.contains(did);
        if (success) {
            // 取得元のPDSはアカウントに依存しないように実際のURLで保持する
            owner.serviceEndpoint = list->service();
            for (const auto &r : list->recordsList()) {
                if (!r.value.canConvert<SiteStandardDocument::Main>())
                    continue;
                // 他の所有者のドキュメントを名乗るレコードで一覧を書き換えられないようにする
                if (!isDocumentUriOf(r.uri, did))
                    continue;
                StandardDocumentItem item;
                item.uri = r.uri;
                item.cid = r.cid;
                item.did = did;
                item.serviceEndpoint = owner.serviceEndpoint;
                item.record =
                        LexiconsTypeUnknown::fromQVariant<SiteStandardDocument::Main>(r.value);
                // 購読しているpublicationのドキュメントだけ
                if (owner.publications.contains(item.record.site)) {
                    items.append(item);
                }
            }
            if (!head_only) {
                owner.cursor = list->recordsList().isEmpty() ? QString() : list->cursor();
                owner.loaded = true;
            }
        } else {
            // PDSを移行した所有者は以前のPDSから取得できなくなるので、次回はDIDから解決し直す
            owner.serviceEndpoint.clear();
            m_serviceEndpointResolver.clearResolved(did);
            if (!head_only) {
                // 続きは取得せず、次回の更新で先頭から取得し直して続きの取得位置を得る
                // (他の所有者の取得は続ける)
                owner.cursor.clear();
                owner.loaded = false;
            }
        }
        finishOwner(did, items, generation);
    });
    list->setAccount(account());
    if (!service_endpoint.isEmpty()) {
        list->setService(service_endpoint);
    }
    // 最新のドキュメントだけを取得するときは先頭から取得する
    const QString cursor = m_headOnlyDids.contains(did) ? QString() : m_owners.value(did).cursor;
    list->listStandardDocuments(did, cursor, DOCUMENTS_PER_OWNER);
}

void SubscriptionDocumentSource::finishOwner(const QString &did,
                                             const QList<StandardDocumentItem> &items,
                                             quint64 generation)
{
    Q_UNUSED(did)
    if (generation != m_generation)
        return;
    m_batchItems.append(items);
    m_active--;
    if (m_active <= 0 && m_queue.isEmpty()) {
        Callback callback = m_batchCallback;
        const QList<StandardDocumentItem> batch_items = m_batchItems;
        m_batchCallback = nullptr;
        m_batchItems.clear();
        m_active = 0;
        if (m_batchUpdatesOwners) {
            // 所有者のPDSが解決できてから通知する(受信したドキュメントの画像の取得に使う)
            m_batchUpdatesOwners = false;
            emit ownersUpdated();
        }
        if (callback) {
            callback(true, batch_items);
        }
    } else {
        startNextOwners();
    }
}
