#include "singledocumentsource.h"
#include "atprotocol/lexicons_func_unknown.h"
#include "extension/com/atproto/repo/comatprotorepogetrecordex.h"

using AtProtocolInterface::ComAtprotoRepoGetRecordEx;
using namespace AtProtocolType;

#define DOCUMENT_COLLECTION QStringLiteral("site.standard.document")

SingleDocumentSource::SingleDocumentSource(QObject *parent) : AbstractDocumentSource { parent }
{
    connect(&m_serviceEndpointResolver, &ServiceEndpointResolver::errorOccurred, this,
            &AbstractDocumentSource::errorOccurred);
}

void SingleDocumentSource::getLatest(Callback callback)
{
    // at://did/site.standard.document/rkey
    const QString uri = targetUri();
    const QStringList items = uri.split("/");
    if (!uri.startsWith("at://") || items.length() != 5 || items.at(2).isEmpty()
        || items.at(3) != DOCUMENT_COLLECTION || items.at(4).isEmpty()) {
        callback(false, QList<StandardDocumentItem>());
        return;
    }
    const QString did = items.at(2);
    const QString rkey = items.at(4);

    // ドキュメントは所有者のPDSから取得する
    m_serviceEndpointResolver.setPlcDirectory(plcDirectory());
    m_serviceEndpointResolver.resolve(account(), did, QString(),
                                      [=](bool success, const QString &service_endpoint) {
                                          if (!success) {
                                              callback(false, QList<StandardDocumentItem>());
                                              return;
                                          }
                                          getDocument(uri, did, rkey, service_endpoint, callback);
                                      });
}

void SingleDocumentSource::getNext(Callback callback)
{
    callback(true, QList<StandardDocumentItem>());
}

bool SingleDocumentSource::hasNext() const
{
    return false;
}

QString SingleDocumentSource::targetUri() const
{
    return m_targetUri;
}

void SingleDocumentSource::setTargetUri(const QString &newTargetUri)
{
    m_targetUri = newTargetUri;
}

void SingleDocumentSource::getDocument(const QString &uri, const QString &did, const QString &rkey,
                                       const QString &service_endpoint, Callback callback)
{
    ComAtprotoRepoGetRecordEx *record = new ComAtprotoRepoGetRecordEx(this);
    connect(record, &ComAtprotoRepoGetRecordEx::finished, this, [=](bool success) {
        QList<StandardDocumentItem> items;
        if (success && record->value().canConvert<SiteStandardDocument::Main>()) {
            StandardDocumentItem item;
            // 接続先のPDSが返すuriではなく要求したuriで扱う
            item.uri = uri;
            item.cid = record->cid();
            item.did = did;
            // 取得元のPDSはアカウントに依存しないように実際のURLで保持する
            item.serviceEndpoint = record->service();
            item.record =
                    LexiconsTypeUnknown::fromQVariant<SiteStandardDocument::Main>(record->value());
            items.append(item);
        } else if (success) {
            // ドキュメント以外のレコードが返ってきた
            success = false;
            emit errorOccurred(QStringLiteral("InvalidRecord"),
                               QStringLiteral("The record is not a site.standard.document."));
        } else {
            emit errorOccurred(record->errorCode(), record->errorMessage());
        }
        callback(success, items);
        record->deleteLater();
    });
    record->setAccount(account());
    if (!service_endpoint.isEmpty()) {
        record->setService(service_endpoint);
    }
    record->standardDocument(did, rkey);
}
