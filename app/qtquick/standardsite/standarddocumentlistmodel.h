#ifndef STANDARDDOCUMENTLISTMODEL_H
#define STANDARDDOCUMENTLISTMODEL_H

#include "atprotocol/accessatprotocol.h"
#include "standardsite/standarddocumentitem.h"

#include <QAbstractListModel>
#include <QDateTime>

class AbstractDocumentSource;
class AuthorDocumentSource;
class PublicationResolver;

// Standard.siteのドキュメントの一覧
// 公開済み(publishedAtが現在時刻以前)のドキュメントだけを更新日時の新しい順に並べる
class StandardDocumentListModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(bool running READ running WRITE setRunning NOTIFY runningChanged)
    Q_PROPERTY(QString targetDid READ targetDid WRITE setTargetDid NOTIFY targetDidChanged)
    Q_PROPERTY(QString targetServiceEndpoint READ targetServiceEndpoint WRITE
                       setTargetServiceEndpoint NOTIFY targetServiceEndpointChanged)

public:
    explicit StandardDocumentListModel(QObject *parent = nullptr);

    enum StandardDocumentListModelRoles {
        ModelData = Qt::UserRole + 1,

        UriRole,
        CidRole,
        DidRole,

        TitleRole,
        DescriptionRole,
        PreviewRole,
        TextContentRole,
        PublishedAtRole,
        UpdatedAtRole,
        TagsRole,
        LabelsRole,
        CoverImageRole,
        BskyPostUriRole,
        PermalinkRole,
        // permalinkが確定したか(publicationの取得が終わったか。取得に失敗した場合も確定とする)
        PermalinkReadyRole,

        PublicationUriRole,
        PublicationNameRole,
        PublicationIconRole,
        PublicationUrlRole,
    };
    Q_ENUM(StandardDocumentListModelRoles)

    int rowCount(const QModelIndex &parent = QModelIndex()) const;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const;

    Q_INVOKABLE QVariant item(int row,
                              StandardDocumentListModel::StandardDocumentListModelRoles role) const;

    AtProtocolInterface::AccountData account() const;
    Q_INVOKABLE void setAccount(const QString &uuid);

    // 2つのURLが同じページを指しているか(リンクカードとドキュメントの照合用)
    Q_INVOKABLE bool isSameUrl(const QString &url1, const QString &url2) const;

    Q_INVOKABLE bool getLatest();
    Q_INVOKABLE bool getNext();

    bool running() const;
    void setRunning(bool newRunning);
    QString targetDid() const;
    void setTargetDid(const QString &newTargetDid);
    QString targetServiceEndpoint() const;
    void setTargetServiceEndpoint(const QString &newTargetServiceEndpoint);

    void setPlcDirectory(const QString &newPlcDirectory);

    // プレビューとして表示する本文の最大文字数
    static const int PREVIEW_LENGTH;
    // 表示できるドキュメントがないページが続いたときに続けて取得するページ数の上限
    static const int MAX_EMPTY_PAGE_FETCH;

signals:
    void errorOccurred(const QString &code, const QString &message);
    void runningChanged();
    void targetDidChanged();
    void targetServiceEndpointChanged();

protected:
    QHash<int, QByteArray> roleNames() const;

    // 取得元を差し替える(nullptrで特定アカウントのリポジトリから取得する既定の取得元に戻す)
    void setSource(AbstractDocumentSource *source);
    // 最初から取得し直す
    // clear_items=falseのときは表示中の一覧と続きの取得位置を残したまま新しいものを追加する
    bool reload(bool clear_items);
    // 取得したドキュメントを並び順を保って追加する(同じuriは置き換える)
    // 戻り値は一覧に追加(置き換え)した件数
    int appendItems(const QList<StandardDocumentItem> &items);
    // 一覧から取り除く(見つからなければ何もしない)
    void removeItem(const QString &uri);
    // 取得したドキュメントを一覧に反映する前に取捨する(既定ではすべて反映する)
    virtual QList<StandardDocumentItem>
    filterFetchedItems(const QList<StandardDocumentItem> &items);

private:
    void receiveItems(bool success, const QList<StandardDocumentItem> &items, int remaining_pages);
    void clear();
    void insertItem(const StandardDocumentItem &item);
    int findRow(const QString &uri) const;
    void resolvePublications(const QList<StandardDocumentItem> &items);
    void updatePublication(const QString &uri);

    QString blobUrl(const QString &service_endpoint, const QString &did, const QString &cid) const;
    static QString makePreview(const QString &text);

    QList<StandardDocumentItem> m_documentList;
    QHash<QString, QDateTime> m_sortDateTime; // [uri]
    AtProtocolInterface::AccountData m_account;
    bool m_running;
    QString m_targetDid;
    QString m_targetServiceEndpoint;
    QString m_plcDirectory;
    AuthorDocumentSource *m_authorSource;
    AbstractDocumentSource *m_source;
    PublicationResolver *m_publicationResolver;
};

#endif // STANDARDDOCUMENTLISTMODEL_H
