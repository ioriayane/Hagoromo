#ifndef FIREHOSEWORKER_H
#define FIREHOSEWORKER_H

#include "abstractpostselector.h"
#include "firehosereceiver.h"
#include "extension/com/atproto/sync/comatprotosyncsubscribereposex.h"

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QTimer>

namespace RealtimeFeed {

struct RetainedEvent
{
    qint64 time = 0; // 受信データの時刻(ms since epoch)
    QByteArray message; // JetStreamの受信データ
};

// 受信、解析、保持、セレクターの判定をする
// FirehoseReceiverが専用のスレッドで動かすので、メソッドを直接呼び出さずに
// QMetaObject::invokeMethod()でこのオブジェクトのスレッドに実行させること
class FirehoseWorker : public QObject
{
    Q_OBJECT
public:
    explicit FirehoseWorker(const QString &service_endpoint, int initial_lookback_minutes);
    ~FirehoseWorker();

    // 通信用のオブジェクトを所属スレッドで作成する(最初に1回だけ呼ぶ)
    void initialize();

    void start();
    void stop();

    void appendSelector(AbstractPostSelector *selector); // 所有権を受け取る
    void removeSelector(AbstractPostSelector *selector);
    void activateSelector(AbstractPostSelector *selector, int max_backfill);

    void setServiceEndpoint(const QString &newServiceEndpoint);
    void changeServiceEndpoint(const QString &newServiceEndpoint);
    void setInitialLookbackMinutes(int newInitialLookbackMinutes);

    void judgeReceivedData(const QJsonObject &json);
    void updateReceivedCursorState(const QJsonObject &json);
    QString takeCursor();
    void setCatchingUp(bool newCatchingUp);
    void updateCatchingUpState(const QJsonObject &json);
    QStringList subscribeCollections() const;
    void retainReceivedData(const QJsonObject &json, const QByteArray &message);

#ifdef QT_DEBUG // HAGOROMO_UNIT_TEST
    void testReceived(const QJsonObject &json);
    void testResetCursorState();
    int testRetainedEventCount() const;
    void testClearRetainedEvents();
#endif

signals:
    void errorOccurred(const QString &code, const QString &message);
    void connectedToService();
    void disconnectFromService();
    void receivingChanged(bool receiving);
    void statusChanged(FirehoseReceiver::FirehoseReceiverStatus newStatus);
    void analysisChanged(const QHash<QString, QString> &nsidsReceivePerSecond);
    void catchingUpChanged(bool catchingUp);

private:
    enum class SelectorPhase : int {
        Waiting, // 開始前(受信データは無視する)
        Replaying, // 保持している受信データを処理中
        Active,
    };
    struct SelectorState
    {
        SelectorPhase phase = SelectorPhase::Waiting;
        int max_backfill = 0;
        QList<RetainedEvent> events; // 開始した時点で保持していた受信データ
        int next_event = 0;
        QList<QJsonObject> backfill; // eventsのうち選択されたもの(新しいものから上限件数まで)
        QList<QJsonObject> pending; // 保持データの処理中に受信したもの
    };

    void replayRetainedEvents(AbstractPostSelector *selector);
    void analizeReceivingData(const QJsonObject &json, const qsizetype size);
    QString getCursor() const;
    QString getInitialCursor() const;
    bool isDisconnecting() const;
    void setStatus(FirehoseReceiver::FirehoseReceiverStatus newStatus);
    void setReceiving(bool newReceiving);

    QHash<AbstractPostSelector *, SelectorState> m_selectors;
    AtProtocolInterface::ComAtprotoSyncSubscribeReposEx *m_client;
    QTimer m_wdgTimer;
    int m_wdgCounter;
    QElapsedTimer m_analysisTimer;

    QString m_serviceEndpoint;
    QString m_connectedEndpoint; // 実際に接続している(最後に接続した)サーバー
    FirehoseReceiver::FirehoseReceiverStatus m_status;
    bool m_receiving;

    QHash<QString, int> m_nsidsCount; // QHash<nsid, count>
    QHash<QString, QString> m_nsidsReceivePerSecond; // QHash<nsid, receive/sec>
    qint64 m_previousAnalysisTime;
    qsizetype m_receivedDataSize; // byte
    qint64 m_timeOfReceivedData; // 最終受信時刻(ローカル時刻)
    qint64 m_lastSeq; // JetStreamの最終受信seq(カーソル再開用)
    QString m_lastSeqEndpoint; // m_lastSeqを受信したサーバー(seqはサーバーごとに異なる)
    qint64 m_lastEventTime; // 最終受信データの時刻(ms since epoch)
    int m_initialLookbackMinutes; // 起動後最初の接続でさかのぼって受信する時間(0:さかのぼらない)
    bool m_initialCursorRequested; // 起動後最初の接続でさかのぼり受信を要求したか
    bool m_catchingUp; // さかのぼり受信で現在時刻に追いつくまでの間
    QElapsedTimer m_catchingUpTimer;
    bool m_closeRequested; // 切断を要求してから完了が通知されるまでの間
    bool m_restartAfterDisconnect; // 切断が完了したら再接続する
    // 後から開始するセレクター用に保持しているポストとリポストの受信データ(古い順)
    QList<RetainedEvent> m_retainedEvents;
};

}

#endif // FIREHOSEWORKER_H
