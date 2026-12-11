#include "subscriptiondocumentlistmodel.h"
#include "realtime/firehosereceiver.h"
#include "standardsite/documentstreamsource.h"
#include "standardsite/subscriptiondocumentsource.h"

using RealtimeFeed::FirehoseReceiver;

SubscriptionDocumentListModel::SubscriptionDocumentListModel(QObject *parent)
    : StandardDocumentListModel { parent },
      m_subscriptionSource(new SubscriptionDocumentSource(this)),
      m_streamSource(new DocumentStreamSource(this)),
      m_realtime(false),
      m_ownersReady(false)
{
    setSource(m_subscriptionSource);
    m_timer.setInterval(300000);
    connect(&m_timer, &QTimer::timeout, this, [=]() {
        // 自動更新では表示中の一覧を残したまま新しいドキュメントを追加する
        reload(false);
    });

    // 購読情報から取得し直すたびに受信対象を更新する
    connect(m_subscriptionSource, &SubscriptionDocumentSource::ownersUpdated, this, [=]() {
        m_ownersReady = true;
        updateStreamTargets();
    });
    connect(m_streamSource, &DocumentStreamSource::documentReceived, this,
            [=](const StandardDocumentItem &item) {
                if (running()) {
                    m_streamChangedUris.insert(item.uri);
                }
                // 並び順、公開前のドキュメントの除外、publicationの解決は取得したときと同じ
                appendItems(QList<StandardDocumentItem>() << item);
            });
    connect(m_streamSource, &DocumentStreamSource::documentRemoved, this, [=](const QString &uri) {
        if (running()) {
            m_streamChangedUris.insert(uri);
        }
        removeItem(uri);
    });
    connect(this, &StandardDocumentListModel::runningChanged, this, [=]() {
        if (running()) {
            // 取得し直したあとに受信対象が増えたときは、ここから受信し直す
            m_streamSource->markReplayPoint();
        } else {
            m_streamChangedUris.clear();
        }
    });

    // 接続先はリアルタイムフィードと同じ設定を使う
    FirehoseReceiver *receiver = FirehoseReceiver::getInstance();
    m_streamSource->setServiceEndpoint(receiver->serviceEndpoint());
    connect(receiver, &FirehoseReceiver::serviceEndpointChanged, this,
            [=](const QString &endpoint) { m_streamSource->setServiceEndpoint(endpoint); });
}

bool SubscriptionDocumentListModel::autoLoading() const
{
    return m_timer.isActive();
}

void SubscriptionDocumentListModel::setAutoLoading(bool newAutoLoading)
{
    if (m_timer.isActive() == newAutoLoading)
        return;
    if (newAutoLoading) {
        m_timer.start();
    } else {
        m_timer.stop();
    }
    emit autoLoadingChanged();
}

int SubscriptionDocumentListModel::loadingInterval() const
{
    return m_timer.interval();
}

void SubscriptionDocumentListModel::setLoadingInterval(int newLoadingInterval)
{
    if (newLoadingInterval <= 0 || m_timer.interval() == newLoadingInterval)
        return;
    m_timer.setInterval(newLoadingInterval);
    emit loadingIntervalChanged();
}

bool SubscriptionDocumentListModel::realtime() const
{
    return m_realtime;
}

void SubscriptionDocumentListModel::setRealtime(bool newRealtime)
{
    if (m_realtime == newRealtime)
        return;
    m_realtime = newRealtime;
    if (m_realtime) {
        updateStreamTargets();
    } else {
        m_streamSource->stop();
    }
    emit realtimeChanged();
}

QList<StandardDocumentItem>
SubscriptionDocumentListModel::filterFetchedItems(const QList<StandardDocumentItem> &items)
{
    if (m_streamChangedUris.isEmpty())
        return items;
    // 取得中に受信した変更の方が新しいので、取得結果で上書きしたり削除したものを戻したりしない
    // (受信が取得結果より古いときは、取得結果と同じかそれ以降の変更も順に受信している)
    QList<StandardDocumentItem> filtered;
    for (const auto &item : items) {
        if (!m_streamChangedUris.contains(item.uri)) {
            filtered.append(item);
        }
    }
    return filtered;
}

#ifdef QT_DEBUG // HAGOROMO_UNIT_TEST
DocumentStreamSource *SubscriptionDocumentListModel::testStreamSource() const
{
    return m_streamSource;
}
#endif

void SubscriptionDocumentListModel::updateStreamTargets()
{
    // 受信対象は購読情報から取得し終えるまで決まらない
    if (!m_ownersReady)
        return;
    m_streamSource->setTargets(m_subscriptionSource->streamTargets(),
                               m_subscriptionSource->fetchStartedUs());
    if (m_realtime && !m_streamSource->running()) {
        // 一覧を取得し始めた時刻から受信して、取得中に作成されたドキュメントも取りこぼさない
        m_streamSource->start(m_subscriptionSource->fetchStartedUs());
    }
}
