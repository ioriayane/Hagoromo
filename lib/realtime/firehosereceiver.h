#ifndef FIREHOSERECEIVER_H
#define FIREHOSERECEIVER_H

#include "abstractpostselector.h"

#include <QHash>
#include <QObject>
#include <QSet>
#include <QThread>

namespace RealtimeFeed {

class FirehoseWorker;

// リアルタイムフィードの受信の窓口(メインスレッドで使う)
// 受信から判定までの処理は、専用のスレッドで動くFirehoseWorkerがする
// このクラスが返す状態は、FirehoseWorkerから最後に通知されたもの
class FirehoseReceiver : public QObject
{
    Q_OBJECT

private:
    explicit FirehoseReceiver(QObject *parent = nullptr);
    ~FirehoseReceiver();

public:
    FirehoseReceiver(const FirehoseReceiver &) = delete;
    FirehoseReceiver &operator=(const FirehoseReceiver &) = delete;
    FirehoseReceiver(FirehoseReceiver &&) = delete;
    FirehoseReceiver &operator=(FirehoseReceiver &&) = delete;

    enum FirehoseReceiverStatus {
        Disconnected,
        Connected,
        Connecting,
        HostLookup,
        Bound,
        Closing,
        Error,
    };

    static FirehoseReceiver *getInstance();

    void start();
    void stop();

    void appendSelector(AbstractPostSelector *selector);
    void removeSelector(QObject *parent);
    void removeAllSelector();
    AbstractPostSelector *getSelector(QObject *parent) const;
    bool containsSelector(QObject *parent) const;
    int countSelector() const;
    bool selectorIsReady(QObject *parent) const;
    void activateSelector(QObject *parent, int max_backfill);

#ifdef QT_DEBUG // HAGOROMO_UNIT_TEST
    bool forUnittest;
    // 受信用のスレッドでの処理と、その結果の通知が終わるまで待つ
    void testReceived(const QJsonObject &json);
    void testJudgeReceivedData(const QJsonObject &json);
    void testUpdateReceivedCursorState(const QJsonObject &json);
    QString testTakeCursor();
    void testResetCursorState();
    void testUpdateCatchingUpState(const QJsonObject &json);
    void testSetCatchingUp(bool newCatchingUp);
    QStringList testSubscribeCollections() const;
    void testRetainReceivedData(const QByteArray &message);
    int testRetainedEventCount() const;
    void testClearRetainedEvents();
#endif

    QString serviceEndpoint() const;
    void setServiceEndpoint(const QString &newServiceEndpoint);
    void changeServiceEndpoint(const QString &newServiceEndpoint);

    FirehoseReceiverStatus status() const;
    bool receiving() const;
    QHash<QString, QString> nsidsReceivePerSecond() const;
    bool catchingUp() const;

    int initialLookbackMinutes() const;
    void setInitialLookbackMinutes(int newInitialLookbackMinutes);

signals:
    void errorOccurred(const QString &code, const QString &message);
    void connectedToService();
    void disconnectFromService();
    void receivingChanged(bool status);
    void statusChanged(FirehoseReceiverStatus newStatus);
    void analysisChanged();
    void serviceEndpointChanged(const QString &endpoint);
    void catchingUpChanged(bool catchingUp);

private:
    void shutdown();

    QThread m_workerThread;
    FirehoseWorker *m_worker; // m_workerThreadで動く。終了後はnullptr
    // FirehoseWorkerが所有しているセレクター
    // (削除を依頼するときに取り除くので、ここにある間は破棄されない)
    QHash<QObject *, AbstractPostSelector *> m_selectorHash;
    // activateSelector()を呼んだセレクターのキー
    // (セレクターのready()は受信用のスレッドで変わるので、こちらで判断する)
    QSet<QObject *> m_activatedSelectors;

    QString m_serviceEndpoint;
    int m_initialLookbackMinutes;
    FirehoseReceiverStatus m_status;
    bool m_receiving;
    bool m_catchingUp;
    QHash<QString, QString> m_nsidsReceivePerSecond; // QHash<nsid, receive/sec>
};

}

#endif // FIREHOSERECEIVER_H
