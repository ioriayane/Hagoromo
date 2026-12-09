#include "subscriptiondocumentlistmodel.h"
#include "standardsite/subscriptiondocumentsource.h"

SubscriptionDocumentListModel::SubscriptionDocumentListModel(QObject *parent)
    : StandardDocumentListModel { parent },
      m_subscriptionSource(new SubscriptionDocumentSource(this))
{
    setSource(m_subscriptionSource);
    m_timer.setInterval(300000);
    connect(&m_timer, &QTimer::timeout, this, [=]() {
        // 自動更新では表示中の一覧を残したまま新しいドキュメントを追加する
        reload(false);
    });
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
