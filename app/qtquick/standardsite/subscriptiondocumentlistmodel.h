#ifndef SUBSCRIPTIONDOCUMENTLISTMODEL_H
#define SUBSCRIPTIONDOCUMENTLISTMODEL_H

#include "standarddocumentlistmodel.h"

#include <QTimer>

class DocumentStreamSource;
class SubscriptionDocumentSource;

// 購読しているStandard.siteのpublicationのドキュメントの一覧(カラム用)
// 更新方法は自動更新(定期的な取得)とリアルタイム更新(Jetstream)の排他とする
// (両方を指定したときはリアルタイム更新を優先する)
class SubscriptionDocumentListModel : public StandardDocumentListModel
{
    Q_OBJECT
    Q_PROPERTY(bool autoLoading READ autoLoading WRITE setAutoLoading NOTIFY autoLoadingChanged)
    Q_PROPERTY(int loadingInterval READ loadingInterval WRITE setLoadingInterval NOTIFY
                       loadingIntervalChanged)
    // Jetstreamで新しいドキュメントや更新、削除をリアルタイムに反映する
    Q_PROPERTY(bool realtime READ realtime WRITE setRealtime NOTIFY realtimeChanged)
    // リアルタイム更新でJetstreamに接続できているか
    Q_PROPERTY(bool receiving READ receiving NOTIFY receivingChanged)
public:
    explicit SubscriptionDocumentListModel(QObject *parent = nullptr);

    bool autoLoading() const;
    void setAutoLoading(bool newAutoLoading);
    int loadingInterval() const;
    void setLoadingInterval(int newLoadingInterval);
    bool realtime() const;
    void setRealtime(bool newRealtime);
    bool receiving() const;

#ifdef QT_DEBUG // HAGOROMO_UNIT_TEST
    DocumentStreamSource *testStreamSource() const;
    bool testTimerActive() const;
#endif

signals:
    void autoLoadingChanged();
    void loadingIntervalChanged();
    void realtimeChanged();
    void receivingChanged();

private:
    // 更新方法の指定に合わせて定期的な取得とリアルタイムの受信を切り替える
    void updateLoadingMode();
    void startStream();

    SubscriptionDocumentSource *m_subscriptionSource;
    DocumentStreamSource *m_streamSource;
    QTimer m_timer;
    bool m_autoLoading;
    bool m_realtime;
    // 購読情報から一度でも取得し終えたか(受信対象が決まったか)
    bool m_ownersReady;
};

#endif // SUBSCRIPTIONDOCUMENTLISTMODEL_H
