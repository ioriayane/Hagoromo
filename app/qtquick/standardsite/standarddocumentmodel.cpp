#include "standarddocumentmodel.h"
#include "standardsite/singledocumentsource.h"

StandardDocumentModel::StandardDocumentModel(QObject *parent)
    : StandardDocumentListModel { parent }, m_singleSource(new SingleDocumentSource(this))
{
    setSource(m_singleSource);
}

QString StandardDocumentModel::uri() const
{
    return m_singleSource->targetUri();
}

void StandardDocumentModel::setUri(const QString &newUri)
{
    if (m_singleSource->targetUri() == newUri)
        return;
    m_singleSource->setTargetUri(newUri);
    emit uriChanged();
}
