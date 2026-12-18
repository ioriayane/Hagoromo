#include "abstractdocumentsource.h"

#define DOCUMENT_COLLECTION QStringLiteral("site.standard.document")

AbstractDocumentSource::AbstractDocumentSource(QObject *parent) : QObject { parent } { }

void AbstractDocumentSource::refresh(Callback callback)
{
    getLatest(callback);
}

bool AbstractDocumentSource::isDocumentUriOf(const QString &uri, const QString &did)
{
    // at://did/site.standard.document/rkey
    if (did.isEmpty() || !uri.startsWith("at://"))
        return false;
    const QStringList items = uri.split("/");
    return items.length() == 5 && items.at(2) == did && items.at(3) == DOCUMENT_COLLECTION
            && !items.at(4).isEmpty();
}

AtProtocolInterface::AccountData AbstractDocumentSource::account() const
{
    return m_account;
}

void AbstractDocumentSource::setAccount(const AtProtocolInterface::AccountData &account)
{
    m_account = account;
}

QString AbstractDocumentSource::plcDirectory() const
{
    return m_plcDirectory;
}

void AbstractDocumentSource::setPlcDirectory(const QString &newPlcDirectory)
{
    m_plcDirectory = newPlcDirectory;
}
