#ifndef AUTHORDOCUMENTSOURCE_H
#define AUTHORDOCUMENTSOURCE_H

#include "standardsite/abstractdocumentsource.h"
#include "account/serviceendpointresolver.h"

// 特定のアカウントのリポジトリにあるドキュメントを取得する
class AuthorDocumentSource : public AbstractDocumentSource
{
    Q_OBJECT
public:
    explicit AuthorDocumentSource(QObject *parent = nullptr);

    void getLatest(Callback callback) override;
    void getNext(Callback callback) override;
    bool hasNext() const override;

    QString targetDid() const;
    void setTargetDid(const QString &newTargetDid);
    QString targetServiceEndpoint() const;
    void setTargetServiceEndpoint(const QString &newTargetServiceEndpoint);

private:
    void listDocuments(const QString &service_endpoint, const QString &cursor, Callback callback);

    QString m_targetDid;
    QString m_targetServiceEndpoint;
    QString m_resolvedServiceEndpoint;
    QString m_cursor;
    ServiceEndpointResolver m_serviceEndpointResolver;
};

#endif // AUTHORDOCUMENTSOURCE_H
