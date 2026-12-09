#include "authordocumentsource.h"
#include "atprotocol/lexicons_func_unknown.h"
#include "extension/com/atproto/repo/comatprotorepolistrecordsex.h"

using AtProtocolInterface::ComAtprotoRepoListRecordsEx;
using namespace AtProtocolType;

AuthorDocumentSource::AuthorDocumentSource(QObject *parent) : AbstractDocumentSource { parent }
{
    connect(&m_serviceEndpointResolver, &ServiceEndpointResolver::errorOccurred, this,
            &AbstractDocumentSource::errorOccurred);
}

void AuthorDocumentSource::getLatest(Callback callback)
{
    m_cursor.clear();
    m_resolvedServiceEndpoint.clear();
    if (targetDid().isEmpty()) {
        callback(false, QList<StandardDocumentItem>());
        return;
    }

    // 対象のアカウントのレコードは対象のPDSから取得する
    m_serviceEndpointResolver.setPlcDirectory(plcDirectory());
    m_serviceEndpointResolver.resolve(account(), targetDid(), targetServiceEndpoint(),
                                      [=](bool success, const QString &service_endpoint) {
                                          if (!success) {
                                              callback(false, QList<StandardDocumentItem>());
                                              return;
                                          }
                                          m_resolvedServiceEndpoint = service_endpoint;
                                          listDocuments(service_endpoint, QString(), callback);
                                      });
}

void AuthorDocumentSource::getNext(Callback callback)
{
    if (!hasNext()) {
        callback(true, QList<StandardDocumentItem>());
        return;
    }
    listDocuments(m_resolvedServiceEndpoint, m_cursor, callback);
}

bool AuthorDocumentSource::hasNext() const
{
    return !m_cursor.isEmpty();
}

void AuthorDocumentSource::listDocuments(const QString &service_endpoint, const QString &cursor,
                                         Callback callback)
{
    ComAtprotoRepoListRecordsEx *list = new ComAtprotoRepoListRecordsEx(this);
    connect(list, &ComAtprotoRepoListRecordsEx::finished, this, [=](bool success) {
        QList<StandardDocumentItem> items;
        // 取得元のPDSはアカウントに依存しないように実際のURLで保持する
        const QString record_service = list->service();
        if (success) {
            for (const auto &r : list->recordsList()) {
                if (!r.value.canConvert<SiteStandardDocument::Main>()) {
                    continue;
                }
                // 対象アカウント以外のドキュメントを名乗るレコードは取り込まない
                if (!isDocumentUriOf(r.uri, targetDid())) {
                    continue;
                }
                StandardDocumentItem item;
                item.uri = r.uri;
                item.cid = r.cid;
                item.did = targetDid();
                item.serviceEndpoint = record_service;
                item.record =
                        LexiconsTypeUnknown::fromQVariant<SiteStandardDocument::Main>(r.value);
                items.append(item);
            }
            // レコードが返ってこなくなったら終わり
            m_cursor = list->recordsList().isEmpty() ? QString() : list->cursor();
        } else {
            m_cursor.clear();
            emit errorOccurred(list->errorCode(), list->errorMessage());
        }
        callback(success, items);
        list->deleteLater();
    });
    list->setAccount(account());
    if (!service_endpoint.isEmpty()) {
        list->setService(service_endpoint);
    }
    list->listStandardDocuments(targetDid(), cursor);
}

QString AuthorDocumentSource::targetDid() const
{
    return m_targetDid;
}

void AuthorDocumentSource::setTargetDid(const QString &newTargetDid)
{
    m_targetDid = newTargetDid;
}

QString AuthorDocumentSource::targetServiceEndpoint() const
{
    return m_targetServiceEndpoint;
}

void AuthorDocumentSource::setTargetServiceEndpoint(const QString &newTargetServiceEndpoint)
{
    m_targetServiceEndpoint = newTargetServiceEndpoint;
}
