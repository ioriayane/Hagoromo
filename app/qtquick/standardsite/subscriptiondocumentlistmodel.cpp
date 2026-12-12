#include "subscriptiondocumentlistmodel.h"
#include "realtime/firehosereceiver.h"
#include "standardsite/documentstreamsource.h"
#include "standardsite/subscriptiondocumentsource.h"

using RealtimeFeed::FirehoseReceiver;

SubscriptionDocumentListModel::SubscriptionDocumentListModel(QObject *parent)
    : StandardDocumentListModel { parent },
      m_subscriptionSource(new SubscriptionDocumentSource(this)),
      m_streamSource(new DocumentStreamSource(this)),
      m_autoLoading(false),
      m_realtime(false),
      m_ownersReady(false)
{
    setSource(m_subscriptionSource);
    m_timer.setInterval(300000);
    connect(&m_timer, &QTimer::timeout, this, [=]() {
        // 自動更新では表示中の一覧を残したまま新しいドキュメントを追加する
        reload(false);
    });

    connect(m_subscriptionSource, &SubscriptionDocumentSource::ownersUpdated, this, [=]() {
        m_ownersReady = true;
        if (m_realtime) {
            // 一覧を取得し直したので、その受信対象で取得し始めた時刻から受信し直す
            // (取得中の変更は取得結果を反映したあとに受信し直すので、受信した内容が優先される)
            startStream();
        }
    });
    connect(m_streamSource, &DocumentStreamSource::documentReceived, this,
            [=](const StandardDocumentItem &item) {
                // 並び順、公開前のドキュメントの除外、publicationの解決は取得したときと同じ
                appendItems(QList<StandardDocumentItem>() << item);
            });
    connect(m_streamSource, &DocumentStreamSource::documentRemoved, this,
            [=](const QString &uri) { removeItem(uri); });
    connect(m_streamSource, &DocumentStreamSource::connectedChanged, this,
            &SubscriptionDocumentListModel::receivingChanged);

    // 接続先はリアルタイムフィードと同じ設定を使う
    FirehoseReceiver *receiver = FirehoseReceiver::getInstance();
    m_streamSource->setServiceEndpoint(receiver->serviceEndpoint());
    connect(receiver, &FirehoseReceiver::serviceEndpointChanged, this,
            [=](const QString &endpoint) { m_streamSource->setServiceEndpoint(endpoint); });
}

bool SubscriptionDocumentListModel::autoLoading() const
{
    return m_autoLoading;
}

void SubscriptionDocumentListModel::setAutoLoading(bool newAutoLoading)
{
    if (m_autoLoading == newAutoLoading)
        return;
    m_autoLoading = newAutoLoading;
    updateLoadingMode();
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
    updateLoadingMode();
    emit realtimeChanged();
}

bool SubscriptionDocumentListModel::receiving() const
{
    return m_streamSource->connected();
}

#ifdef QT_DEBUG // HAGOROMO_UNIT_TEST
DocumentStreamSource *SubscriptionDocumentListModel::testStreamSource() const
{
    return m_streamSource;
}

bool SubscriptionDocumentListModel::testTimerActive() const
{
    return m_timer.isActive();
}
#endif

void SubscriptionDocumentListModel::updateLoadingMode()
{
    if (m_realtime) {
        // 定期的な取得とリアルタイムの受信が同時に一覧を書き換えないようにする
        m_timer.stop();
        if (!m_streamSource->running()) {
            startStream();
        }
    } else {
        m_streamSource->stop();
        if (m_autoLoading) {
            if (!m_timer.isActive()) {
                m_timer.start();
            }
        } else {
            m_timer.stop();
        }
    }
}

void SubscriptionDocumentListModel::startStream()
{
    // 受信対象は購読情報から取得し終えるまで決まらない
    if (!m_ownersReady)
        return;
    // 一覧を取得し始めた時刻から受信して、取得中に作成されたドキュメントも取りこぼさない
    m_streamSource->start(m_subscriptionSource->streamTargets(),
                          m_subscriptionSource->fetchStartedUs());
}
