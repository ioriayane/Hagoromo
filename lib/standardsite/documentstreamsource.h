#ifndef DOCUMENTSTREAMSOURCE_H
#define DOCUMENTSTREAMSOURCE_H

#include "standardsite/standarddocumentitem.h"

#include <QAbstractSocket>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QStringList>
#include <QTimer>
#include <QUrl>

namespace AtProtocolInterface {
class ComAtprotoSyncSubscribeReposEx;
}

// Jetstreamで購読先のStandard.siteのドキュメントの作成・更新・削除を受信する
// 一覧を取得するAbstractDocumentSourceとは異なり、受信したものをシグナルで通知する
// 受信位置は時刻だけで管理する(時刻は保持期間より古くても拒否されないため)
class DocumentStreamSource : public QObject
{
    Q_OBJECT
public:
    struct Target
    {
        QSet<QString> publications; // 購読しているpublicationのat-uri
        QString serviceEndpoint; // 所有者のPDS(画像の取得に使う。空は未解決)
    };

    explicit DocumentStreamSource(QObject *parent = nullptr);

    // 受信対象(所有者DIDごとの購読しているpublication)を指定して受信を開始する
    // 受信中に呼んだときは、受信対象と受信位置を置き換えて接続し直す
    // since_usは受信を始める時刻(unix時間のマイクロ秒。0は接続した時点から)
    void start(const QHash<QString, Target> &targets, qint64 since_us);
    void stop();
    bool running() const;
    // Jetstreamに接続できているか
    bool connected() const;
    QHash<QString, Target> targets() const;

    QString serviceEndpoint() const;
    // 受信中に変更したときは続きから受信し直す
    void setServiceEndpoint(const QString &newServiceEndpoint);

    // 接続先のURLを作る(DIDが多すぎるときはdidsを付けずに受信側で絞り込む)
    static QUrl makeUrl(const QString &service_endpoint, const QStringList &dids, qint64 cursor);

    // URLに列挙する所有者DIDの上限
    static const int MAX_URL_DIDS;
    // 再接続までの間隔の初期値と上限(ms)
    static const int RECONNECT_INTERVAL;
    static const int MAX_RECONNECT_INTERVAL;
    // 接続を確認する間隔(ms)
    static const int PING_INTERVAL;
    // 受信位置を指定せずに接続したときに、接続した時刻から戻す時間(us)
    // (PCとJetstreamの時計のずれを吸収する)
    static const qint64 CLOCK_MARGIN_US;

#ifdef QT_DEBUG // HAGOROMO_UNIT_TEST
    // 実際には接続せず、接続しようとしたURLを記録する
    bool forUnittest;
    void testReceived(const QByteArray &message);
    int testConnectCount() const;
    QUrl testLastUrl() const;
    qint64 testCursor() const;
    void testConnected();
    void testDisconnected();
    void testError(const QString &code, const QString &message);
    void testPong();
    int testReconnectInterval() const;
#endif

signals:
    // 購読しているpublicationのドキュメントが作成・更新された
    void documentReceived(const StandardDocumentItem &item);
    // ドキュメントが削除された(購読していないpublicationへ変更された場合を含む)
    void documentRemoved(const QString &uri);
    void connectedChanged(bool connected);

private:
    void connectToService();
    void reconnect();
    void scheduleReconnect();
    void onConnected();
    void onSocketStateChanged(QAbstractSocket::SocketState state);
    void onClientError(const QString &code, const QString &message);
    void onReceived(const QString &type, const QJsonObject &json);
    void onPong();
    // 接続が生きていることを確認できた
    void markAlive();
    void setConnected(bool connected);

    AtProtocolInterface::ComAtprotoSyncSubscribeReposEx *m_client;
    QHash<QString, Target> m_targets; // [did]
    QString m_serviceEndpoint;
    bool m_running;
    bool m_connected;
    // 次に接続するときの受信位置(unix時間のマイクロ秒。0は接続した時点から)
    // 最後に受信したイベントの時刻(Jetstreamが受け取った時刻)で進める
    qint64 m_cursorUs;
    // 切断し終えたらすぐに接続し直す(切断し終えるまでに届いたものは使わない)
    bool m_reconnectRequested;
    // 次に再接続するまでの間隔(ms)。接続が生きていることを確認できたら初期値に戻す
    int m_reconnectInterval;
    bool m_waitingPong;
    QTimer m_reconnectTimer;
    QTimer m_pingTimer;

#ifdef QT_DEBUG // HAGOROMO_UNIT_TEST
    int m_testConnectCount;
    QUrl m_testLastUrl;
#endif
};

#endif // DOCUMENTSTREAMSOURCE_H
