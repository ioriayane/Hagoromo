#ifndef STANDARDDOCUMENTMODEL_H
#define STANDARDDOCUMENTMODEL_H

#include "standarddocumentlistmodel.h"

class SingleDocumentSource;

// at-uriを指定したStandard.siteのドキュメント1件(全文表示用)
// 表示用のデータの作り方は一覧と同じにするため、一覧のモデルの取得元を差し替えて使う
class StandardDocumentModel : public StandardDocumentListModel
{
    Q_OBJECT
    Q_PROPERTY(QString uri READ uri WRITE setUri NOTIFY uriChanged)
public:
    explicit StandardDocumentModel(QObject *parent = nullptr);

    QString uri() const;
    void setUri(const QString &newUri);

signals:
    void uriChanged();

private:
    SingleDocumentSource *m_singleSource;
};

#endif // STANDARDDOCUMENTMODEL_H
