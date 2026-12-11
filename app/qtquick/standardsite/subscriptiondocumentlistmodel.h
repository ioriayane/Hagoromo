#ifndef SUBSCRIPTIONDOCUMENTLISTMODEL_H
#define SUBSCRIPTIONDOCUMENTLISTMODEL_H

#include "standarddocumentlistmodel.h"

#include <QSet>
#include <QTimer>

class DocumentStreamSource;
class SubscriptionDocumentSource;

// 購読しているStandard.siteのpublicationのドキュメントの一覧(カラム用)
class SubscriptionDocumentListModel : public StandardDocumentListModel
{
    Q_OBJECT
    Q_PROPERTY(bool autoLoading READ autoLoading WRITE setAutoLoading NOTIFY autoLoadingChanged)
    Q_PROPERTY(int loadingInterval READ loadingInterval WRITE setLoadingInterval NOTIFY
                       loadingIntervalChanged)
    // Jetstreamで新しいドキュメントや更新、削除をリアルタイムに反映する
    Q_PROPERTY(bool realtime READ realtime WRITE setRealtime NOTIFY realtimeChanged)
public:
    explicit SubscriptionDocumentListModel(QObject *parent = nullptr);

    bool autoLoading() const;
    void setAutoLoading(bool newAutoLoading);
    int loadingInterval() const;
    void setLoadingInterval(int newLoadingInterval);
    bool realtime() const;
    void setRealtime(bool newRealtime);

#ifdef QT_DEBUG // HAGOROMO_UNIT_TEST
    DocumentStreamSource *testStreamSource() const;
#endif

protected:
    QList<StandardDocumentItem>
    filterFetchedItems(const QList<StandardDocumentItem> &items) override;

signals:
    void autoLoadingChanged();
    void loadingIntervalChanged();
    void realtimeChanged();

private:
    void updateStreamTargets();

    SubscriptionDocumentSource *m_subscriptionSource;
    DocumentStreamSource *m_streamSource;
    QTimer m_timer;
    bool m_realtime;
    // 購読情報から一度でも取得し終えたか(受信対象が決まったか)
    bool m_ownersReady;
    // 取得中にリアルタイムで変更を受信したドキュメント
    // (取得結果はそれより古い可能性があるので反映しない)
    QSet<QString> m_streamChangedUris;
};

#endif // SUBSCRIPTIONDOCUMENTLISTMODEL_H
