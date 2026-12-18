#ifndef POSTVERSIONLISTMODEL_H
#define POSTVERSIONLISTMODEL_H

#include "timelinelistmodel.h"
#include <QObject>

// ポストの編集履歴（新しい順）
class PostVersionListModel : public TimelineListModel
{
    Q_OBJECT

    Q_PROPERTY(QString postUri READ postUri WRITE setPostUri NOTIFY postUriChanged FINAL)
public:
    explicit PostVersionListModel(QObject *parent = nullptr);

    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

    Q_INVOKABLE bool getLatest();
    Q_INVOKABLE bool getNext();

    QString postUri() const;
    void setPostUri(const QString &newPostUri);

signals:
    void postUriChanged();

protected:
    void finishedDisplayingQueuedPosts() override;
    // 編集履歴は同じuriの版をすべて表示する
    bool mergesPostVersions() const override;

private:
    QString m_postUri;
};

#endif // POSTVERSIONLISTMODEL_H
