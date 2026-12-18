#ifndef SINGLEDOCUMENTSOURCE_H
#define SINGLEDOCUMENTSOURCE_H

#include "standardsite/abstractdocumentsource.h"
#include "account/serviceendpointresolver.h"

// ドキュメントのat-uriを指定して1件だけ取得する
// 全文表示やリンクカードからの表示のように、どこで見つけたドキュメントかに依存せずuriだけで扱う
class SingleDocumentSource : public AbstractDocumentSource
{
    Q_OBJECT
public:
    explicit SingleDocumentSource(QObject *parent = nullptr);

    void getLatest(Callback callback) override;
    void getNext(Callback callback) override;
    bool hasNext() const override;

    QString targetUri() const;
    void setTargetUri(const QString &newTargetUri);

private:
    void getDocument(const QString &uri, const QString &did, const QString &rkey,
                     const QString &service_endpoint, Callback callback);

    QString m_targetUri;
    ServiceEndpointResolver m_serviceEndpointResolver;
};

#endif // SINGLEDOCUMENTSOURCE_H
