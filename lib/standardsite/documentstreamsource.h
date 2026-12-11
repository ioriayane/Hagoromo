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

    // 受信対象(所有者DIDごとの購読しているpublication)
    // 受信対象が増えたとき(所有者やpublicationの追加)は、追加した対象の取得中の変更を
    // 取りこぼさないようにreplay_since_us(unix時間のマイクロ秒)から受信し直す
    // 所有者が減っただけのときは続きから受信し直し、publicationが減っただけのときは接続し直さない
    void setTargets(const QHash<QString, Target> &targets, qint64 replay_since_us = 0);
    QHash<QString, Target> targets() const;

    // 購読情報から取得し直し始めたときに呼び、その時点の受信位置を覚えておく
    // 受信対象が増えたときは、この位置まで戻って受信し直す
    // (保留中の変更と、追加した対象の取得中の変更の両方を取りこぼさないため)
    void markReplayPoint();

    // 受信を開始する
    // since_usは最初の接続で受信を始める時刻(unix時間のマイクロ秒。0は接続した時点から)
    void start(qint64 since_us);
    void stop();
    bool running() const;

    QString serviceEndpoint() const;
    // 受信中に変更したときは接続し直す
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

#ifdef QT_DEBUG // HAGOROMO_UNIT_TEST
    // 実際には接続せず、接続しようとしたURLを記録する
    bool forUnittest;
    void testReceived(const QByteArray &message);
    int testConnectCount() const;
    QUrl testLastUrl() const;
    qint64 testCursor() const;
    void testConnected();
    void testDisconnected();
    void testError(const QString &code, const QString &message, const QString &error_string);
#endif

signals:
    // 購読しているpublicationのドキュメントが作成・更新された
    void documentReceived(const StandardDocumentItem &item);
    // ドキュメントが削除された(購読していないpublicationへ変更された場合を含む)
    void documentRemoved(const QString &uri);

private:
    void connectToService();
    void reconnect();
    void scheduleReconnect();
    void onConnected();
    void onSocketStateChanged(QAbstractSocket::SocketState state);
    void onClientError(const QString &code, const QString &message, const QString &error_string);
    // 受信位置を捨てて、次は接続した時点から受信する
    void dropCursor();
    void onReceived(const QString &type, const QJsonObject &json);
    qint64 cursor() const;

    AtProtocolInterface::ComAtprotoSyncSubscribeReposEx *m_client;
    QHash<QString, Target> m_targets; // [did]
    QString m_serviceEndpoint;
    bool m_running;
    qint64 m_sinceUs; // 最初の接続で受信を始める時刻
    qint64 m_lastSeq; // 最後に受信したseq(再接続で続きから受信する)
    bool m_connected; // 今回の接続が確立したか
    bool m_usedSeqCursor; // 今回の接続で受信位置をseqで指定したか
    // 購読情報から取得し直し始めた時点の受信位置
    bool m_replayMarked;
    qint64 m_replaySeq;
    qint64 m_replaySinceUs;
    bool m_reconnectRequested; // 切断し終えたらすぐに接続し直す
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
