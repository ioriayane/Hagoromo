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

    AtProtocolInterface::AccountData account() const;
    void setAccount(const AtProtocolInterface::AccountData &account);
    QString plcDirectory() const;
    void setPlcDirectory(const QString &newPlcDirectory);

signals:
    void errorOccurred(const QString &code, const QString &message);

private:
    AtProtocolInterface::AccountData m_account;
    QString m_plcDirectory;
};

#endif // ABSTRACTDOCUMENTSOURCE_H
