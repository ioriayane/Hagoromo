#ifndef POSTTHREADLISTMODEL_H
#define POSTTHREADLISTMODEL_H

#include "atprotocol/lexicons.h"
#include "timelinelistmodel.h"
#include "moderation/labelprovider.h"
#include <QObject>

class PostThreadListModel : public TimelineListModel
{
    Q_OBJECT

    Q_PROPERTY(QString postThreadUri READ postThreadUri WRITE setPostThreadUri NOTIFY
                       postThreadUriChanged)
public:
    explicit PostThreadListModel(QObject *parent = nullptr);
    ~PostThreadListModel();

    Q_INVOKABLE bool getLatest();

    QString postThreadUri() const;
    void setPostThreadUri(const QString &newPostThreadUri);

signals:
    void postThreadUriChanged();

public slots:
    void finishedConnector(const QString &labeler_did);

protected:
    virtual void finishedDisplayingQueuedPosts();
    void replaceCid(const QString &old_cid, const QString &new_cid) override;

private:
    QString m_postThreadCid;
    QString m_postThreadUri;
    LabelConnector m_labelConnector;

    void
    copyFrom(const QList<AtProtocolType::AppBskyUnspeccedGetPostThreadV2::ThreadItem> &thread_list);
};

#endif // POSTTHREADLISTMODEL_H
