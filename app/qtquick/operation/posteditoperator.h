#ifndef POSTEDITOPERATOR_H
#define POSTEDITOPERATOR_H

#include "atprotocol/accessatprotocol.h"

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>

// 投稿済みのポストを編集する
// PDSはAppViewが受け付けない編集も書き込むので、反映されなければ元に戻す
// 仕様は docs/design/post_edit.md を参照
class PostEditOperator : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(bool loaded READ loaded NOTIFY loadedChanged)
    Q_PROPERTY(QString text READ text NOTIFY loadedChanged)
    Q_PROPERTY(QStringList languages READ languages NOTIFY loadedChanged)
    Q_PROPERTY(QStringList alts READ alts NOTIFY loadedChanged)
    Q_PROPERTY(bool hasEmbed READ hasEmbed NOTIFY loadedChanged)

public:
    explicit PostEditOperator(QObject *parent = nullptr);

    Q_INVOKABLE void setAccount(const QString &uuid);
    // 編集するレコードをPDSから取得する
    Q_INVOKABLE void load(const QString &uri, const QString &cid, const QString &indexed_at);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void save(const QString &text, const QStringList &langs, const QStringList &alts);

    // 編集の締め切りまでの時間(ミリ秒)
    Q_INVOKABLE int remainingTime() const;
    Q_INVOKABLE bool isChanged(const QString &text, const QStringList &langs,
                               const QStringList &alts) const;
    // 編集後の本文で見つからないリンクなどの文字列
    Q_INVOKABLE QStringList missingTexts(const QString &text) const;
    // 編集で追加されたが、リンクなどにならない文字列
    Q_INVOKABLE QStringList unlinkedTexts(const QString &text) const;

    bool running() const;
    bool loaded() const;
    QString text() const;
    QStringList languages() const;
    QStringList alts() const;
    bool hasEmbed() const;

    // 反映を確認する間隔(テスト用)
    void setConfirmInterval(int msec);

signals:
    // saveの結果。失敗したときは先にerrorOccurredを通知する
    void finished(bool success);
    void errorOccurred(const QString &code, const QString &message);
    void runningChanged();
    void loadedChanged();

private:
    enum class WriteState {
        Written,
        Rejected, // 書き込まれていない
        Unknown, // 書き込まれたか分からない
    };
    struct WriteResult
    {
        WriteState state;
        QString cid;
        QString error_code;
        QString error_message;
    };
    enum class AppViewState {
        NotFetched,
        Original,
        Edited,
        Other, // ポストがない、または想定外の版
    };

    AtProtocolInterface::AccountData account() const;
    void setRunning(bool running);
    void getRecord(std::function<void(bool success, const QString &cid, const QJsonObject &record,
                                      const QString &error_code, const QString &error_message)>
                           callback);
    void putRecord(const QJsonObject &record, const QString &swap_cid,
                   std::function<void(const WriteResult &result)> callback);
    void verifyWritten(const WriteResult &result);
    // 編集後の版になるか、指定した回数に達するまでAppViewの版を確認する
    void pollAppView(int remaining_count, AppViewState last_state,
                     std::function<void(AppViewState state)> callback);
    void confirmEdited();
    void restore();
    void rewriteEdited();
    void finishUnconfirmed();
    void finish(const QString &error_code = QString(), const QString &error_message = QString());
    QString errorMessage(const QString &error_code) const;

    QString m_uuid;
    bool m_running;
    bool m_loaded;
    int m_confirmInterval;

    QString m_uri;
    QString m_indexedAt;
    QString m_originalCid;
    QJsonObject m_originalRecord;
    QString m_editedCid;
    QJsonObject m_editedRecord;
};

#endif // POSTEDITOPERATOR_H
