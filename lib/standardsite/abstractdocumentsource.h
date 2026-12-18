#ifndef ABSTRACTDOCUMENTSOURCE_H
#define ABSTRACTDOCUMENTSOURCE_H

#include "atprotocol/accessatprotocol.h"
#include "standardsite/standarddocumentitem.h"

#include <QObject>
#include <functional>

// Standard.siteのドキュメントの取得元
// 取得元ごとの違い(特定アカウントのリポジトリ、購読情報、リアルタイムフィードなど)を吸収する
class AbstractDocumentSource : public QObject
{
    Q_OBJECT
public:
    typedef std::function<void(bool success, const QList<StandardDocumentItem> &items)> Callback;

    explicit AbstractDocumentSource(QObject *parent = nullptr);

    // 最初から取得し直す
    virtual void getLatest(Callback callback) = 0;
    // 続きを取得する(続きがなければ空のリストで成功を返す)
    virtual void getNext(Callback callback) = 0;
    virtual bool hasNext() const = 0;
    // 表示中の一覧を残したまま新しいドキュメントを取得する(続きの取得位置は変えない)
    // 既定では最初から取得し直すため、続きの取得位置を保持したい取得元は再実装する
    virtual void refresh(Callback callback);

    AtProtocolInterface::AccountData account() const;
    void setAccount(const AtProtocolInterface::AccountData &account);
    QString plcDirectory() const;
    void setPlcDirectory(const QString &newPlcDirectory);

    // uriが指定したDIDのリポジトリのsite.standard.documentのレコードを指しているか
    // (取得元のPDSが他の所有者のドキュメントを名乗るレコードを返しても取り込まないため)
    static bool isDocumentUriOf(const QString &uri, const QString &did);

signals:
    void errorOccurred(const QString &code, const QString &message);

private:
    AtProtocolInterface::AccountData m_account;
    QString m_plcDirectory;
};

#endif // ABSTRACTDOCUMENTSOURCE_H
