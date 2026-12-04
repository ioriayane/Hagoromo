#include "publicationresolver.h"
#include "account/identityresolver.h"
#include "atprotocol/com/atproto/repo/comatprotorepogetrecord.h"
#include "atprotocol/lexicons_func_unknown.h"

using AtProtocolInterface::ComAtprotoRepoGetRecord;
using namespace AtProtocolType;

#define PUBLICATION_COLLECTION QStringLiteral("site.standard.publication")

PublicationResolver::PublicationResolver(QObject *parent) : QObject { parent } { }

AtProtocolInterface::AccountData PublicationResolver::account() const
{
    return m_account;
}

void PublicationResolver::setAccount(const AtProtocolInterface::AccountData &account)
{
    m_account = account;
}

QString PublicationResolver::plcDirectory() const
{
    return m_plcDirectory;
}

void PublicationResolver::setPlcDirectory(const QString &newPlcDirectory)
{
    m_plcDirectory = newPlcDirectory;
}

void PublicationResolver::setServiceEndpoint(const QString &did, const QString &service_endpoint)
{
    if (did.isEmpty())
        return;
    m_serviceEndpoints[did] = service_endpoint;
}

void PublicationResolver::resolve(const QString &uri)
{
    if (status(uri) != Status::Unknown)
        return;

    // at://did/site.standard.publication/rkey
    const QStringList items = uri.split("/");
    if (!uri.startsWith("at://") || items.length() != 5 || items.at(2).isEmpty()
        || items.at(3) != PUBLICATION_COLLECTION || items.at(4).isEmpty()) {
        m_status[uri] = Status::Failed;
        emit resolved(uri, false);
        return;
    }
    const QString did = items.at(2);
    const QString rkey = items.at(4);

    m_status[uri] = Status::Resolving;
    resolveServiceEndpoint(did, [=](bool success, const QString &service_endpoint) {
        if (success) {
            getPublication(uri, did, rkey, service_endpoint);
        } else {
            finish(uri, false);
        }
    });
}

void PublicationResolver::resetFailed()
{
    for (auto it = m_status.begin(); it != m_status.end();) {
        if (it.value() == Status::Failed) {
            it = m_status.erase(it);
        } else {
            ++it;
        }
    }
}

PublicationResolver::Status PublicationResolver::status(const QString &uri) const
{
    return m_status.value(uri, Status::Unknown);
}

StandardPublicationItem PublicationResolver::publication(const QString &uri) const
{
    return m_publications.value(uri);
}

void PublicationResolver::resolveServiceEndpoint(const QString &did, EndpointCallback callback)
{
    if (did == account().did) {
        // 自分のリポジトリは自分のPDSのまま
        callback(true, QString());
        return;
    }
    if (m_serviceEndpoints.contains(did)) {
        callback(true, m_serviceEndpoints.value(did));
        return;
    }
    if (m_pendingEndpoints.contains(did)) {
        // 同じDIDを解決中なら終わるのを待つ
        m_pendingEndpoints[did].append(callback);
        return;
    }
    m_pendingEndpoints[did].append(callback);

    IdentityResolver *resolver = new IdentityResolver(this);
    connect(resolver, &IdentityResolver::finished, this, [=](bool success) {
        if (success) {
            m_serviceEndpoints[did] = resolver->pdsEndpoint();
        }
        const QList<EndpointCallback> callbacks = m_pendingEndpoints.take(did);
        for (const auto &c : callbacks) {
            c(success, resolver->pdsEndpoint());
        }
        resolver->deleteLater();
    });
    if (!plcDirectory().isEmpty()) {
        resolver->setPlcDirectory(plcDirectory());
    }
    resolver->resolvePdsEndpoint(did);
}

void PublicationResolver::getPublication(const QString &uri, const QString &did,
                                         const QString &rkey, const QString &service_endpoint)
{
    ComAtprotoRepoGetRecord *record = new ComAtprotoRepoGetRecord(this);
    connect(record, &ComAtprotoRepoGetRecord::finished, this, [=](bool success) {
        if (success && record->value().canConvert<SiteStandardPublication::Main>()) {
            StandardPublicationItem item;
            item.uri = uri;
            item.cid = record->cid();
            item.did = did;
            item.serviceEndpoint = service_endpoint;
            item.record = LexiconsTypeUnknown::fromQVariant<SiteStandardPublication::Main>(
                    record->value());
            m_publications[uri] = item;
            finish(uri, true);
        } else {
            finish(uri, false);
        }
        record->deleteLater();
    });
    record->setAccount(account());
    if (!service_endpoint.isEmpty()) {
        record->setService(service_endpoint);
    }
    record->getRecord(did, PUBLICATION_COLLECTION, rkey, QString());
}

void PublicationResolver::finish(const QString &uri, bool success)
{
    m_status[uri] = success ? Status::Resolved : Status::Failed;
    emit resolved(uri, success);
}
