#ifndef SUBSCRIPTIONDOCUMENTLISTMODEL_H
#define SUBSCRIPTIONDOCUMENTLISTMODEL_H

#include "standarddocumentlistmodel.h"

#include <QTimer>

class SubscriptionDocumentSource;

// 購読しているStandard.siteのpublicationのドキュメントの一覧(カラム用)
class SubscriptionDocumentListModel : public StandardDocumentListModel
{
    Q_OBJECT
    Q_PROPERTY(bool autoLoading READ autoLoading WRITE setAutoLoading NOTIFY autoLoadingChanged)
    Q_PROPERTY(int loadingInterval READ loadingInterval WRITE setLoadingInterval NOTIFY
                       loadingIntervalChanged)
public:
    explicit SubscriptionDocumentListModel(QObject *parent = nullptr);

    bool autoLoading() const;
    void setAutoLoading(bool newAutoLoading);
    int loadingInterval() const;
    void setLoadingInterval(int newLoadingInterval);

signals:
    void autoLoadingChanged();
    void loadingIntervalChanged();

private:
    SubscriptionDocumentSource *m_subscriptionSource;
    QTimer m_timer;
};

#endif // SUBSCRIPTIONDOCUMENTLISTMODEL_H
