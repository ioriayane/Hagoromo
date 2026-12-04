#include "abstractdocumentsource.h"

AbstractDocumentSource::AbstractDocumentSource(QObject *parent) : QObject { parent } { }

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
