#include "standarddocumentlistmodel.h"
#include "account/accountmanager.h"
#include "atprotocol/lexicons_func_unknown.h"
#include "extension/site/standard/sitestandardutil.h"
#include "standardsite/authordocumentsource.h"
#include "standardsite/publicationresolver.h"

#include <QUrl>

using namespace AtProtocolType;

const int StandardDocumentListModel::PREVIEW_LENGTH = 500;
const int StandardDocumentListModel::MAX_EMPTY_PAGE_FETCH = 5;

StandardDocumentListModel::StandardDocumentListModel(QObject *parent)
    : QAbstractListModel { parent },
      m_running(false),
      m_authorSource(new AuthorDocumentSource(this)),
      m_source(nullptr),
      m_publicationResolver(new PublicationResolver(this))
{
    setSource(nullptr);
    connect(m_publicationResolver, &PublicationResolver::resolved, this,
            [=](const QString &uri, bool success) {
                Q_UNUSED(success)
                updatePublication(uri);
            });
}

int StandardDocumentListModel::rowCount(const QModelIndex &parent) const
{
    // 階層のない一覧なので子の行はない
    if (parent.isValid())
        return 0;
    return m_documentList.count();
}

QVariant StandardDocumentListModel::data(const QModelIndex &index, int role) const
{
    return item(index.row(), static_cast<StandardDocumentListModelRoles>(role));
}

QVariant StandardDocumentListModel::item(int row, StandardDocumentListModelRoles role) const
{
    if (row < 0 || row >= m_documentList.count())
        return QVariant();

    const StandardDocumentItem &current = m_documentList.at(row);
    const SiteStandardDocument::Main &record = current.record;
    const bool has_publication = SiteStandardUtil::isPublicationUri(record.site);
    const bool publication_resolved = has_publication
            && m_publicationResolver->status(record.site) == PublicationResolver::Status::Resolved;

    if (role == UriRole)
        return current.uri;
    else if (role == CidRole)
        return current.cid;
    else if (role == DidRole)
        return current.did;
    else if (role == TitleRole)
        return record.title;
    else if (role == DescriptionRole)
        return record.description;
    else if (role == PreviewRole) {
        // ブログシステムによっては画像の段落などが空行として出力されるため前後の空白を除く
        const QString text_content = record.textContent.trimmed();
        return makePreview(text_content.isEmpty() ? record.description.trimmed() : text_content);
    } else if (role == TextContentRole)
        return record.textContent.trimmed();
    else if (role == PublishedAtRole)
        return LexiconsTypeUnknown::formatDateTime(record.publishedAt, true);
    else if (role == UpdatedAtRole) {
        if (record.updatedAt.isEmpty())
            return QString();
        return LexiconsTypeUnknown::formatDateTime(record.updatedAt, true);
    } else if (role == TagsRole)
        return QStringList(record.tags);
    else if (role == LabelsRole) {
        QStringList labels;
        if (record.labels_type
            == SiteStandardDocument::MainLabelsType::labels_ComAtprotoLabelDefs_SelfLabels) {
            for (const auto &label : record.labels_ComAtprotoLabelDefs_SelfLabels.values) {
                labels.append(label.val);
            }
        }
        return labels;
    } else if (role == CoverImageRole) {
        if (record.coverImage.cid.isEmpty())
            return QString();
        return blobUrl(current.serviceEndpoint, current.did, record.coverImage.cid);
    } else if (role == PermalinkReadyRole) {
        return !has_publication || publication_resolved
                || m_publicationResolver->status(record.site)
                == PublicationResolver::Status::Failed;
    } else if (role == BskyPostUriRole)
        return record.bskyPostRef.uri;
    else if (role == PermalinkRole) {
        if (!has_publication) {
            return SiteStandardUtil::makeDocumentUrl(record, QString());
        } else if (publication_resolved) {
            return SiteStandardUtil::makeDocumentUrl(
                    record, m_publicationResolver->publication(record.site).record.url);
        } else {
            return QString();
        }
    } else if (role == PublicationUriRole) {
        return has_publication ? record.site : QString();
    } else if (role == PublicationNameRole) {
        if (!has_publication) {
            return QUrl(record.site).host();
        } else if (publication_resolved) {
            return m_publicationResolver->publication(record.site).record.name;
        } else {
            return QString();
        }
    } else if (role == PublicationIconRole) {
        if (publication_resolved) {
            const StandardPublicationItem publication =
                    m_publicationResolver->publication(record.site);
            if (!publication.record.icon.cid.isEmpty()) {
                return blobUrl(publication.serviceEndpoint, publication.did,
                               publication.record.icon.cid);
            }
        }
        return QString();
    } else if (role == PublicationUrlRole) {
        if (!has_publication) {
            return record.site;
        } else if (publication_resolved) {
            return m_publicationResolver->publication(record.site).record.url;
        } else {
            return QString();
        }
    }

    return QVariant();
}

AtProtocolInterface::AccountData StandardDocumentListModel::account() const
{
    return AccountManager::getInstance()->getAccount(m_account.uuid);
}

void StandardDocumentListModel::setAccount(const QString &uuid)
{
    m_account.uuid = uuid;
}

bool StandardDocumentListModel::isSameUrl(const QString &url1, const QString &url2) const
{
    return SiteStandardUtil::isSameDocumentUrl(url1, url2);
}

bool StandardDocumentListModel::getLatest()
{
    return reload(true);
}

bool StandardDocumentListModel::reload(bool clear_items)
{
    if (running())
        return false;
    if (m_source == m_authorSource && targetDid().isEmpty())
        return false;
    setRunning(true);

    if (clear_items) {
        clear();
    }

    const AtProtocolInterface::AccountData current_account = account();
    m_authorSource->setTargetDid(targetDid());
    m_authorSource->setTargetServiceEndpoint(targetServiceEndpoint());
    m_source->setAccount(current_account);
    m_source->setPlcDirectory(m_plcDirectory);
    m_publicationResolver->setAccount(current_account);
    m_publicationResolver->setPlcDirectory(m_plcDirectory);
    m_publicationResolver->resetFailed();

    if (clear_items) {
        m_source->getLatest([=](bool success, const QList<StandardDocumentItem> &items) {
            receiveItems(success, items, MAX_EMPTY_PAGE_FETCH);
        });
    } else {
        // 新しいドキュメントがなかったときに続き(古いドキュメント)を取得しにいかない
        m_source->refresh([=](bool success, const QList<StandardDocumentItem> &items) {
            receiveItems(success, items, 0);
        });
    }

    return true;
}

bool StandardDocumentListModel::getNext()
{
    if (running() || !m_source->hasNext())
        return false;
    setRunning(true);

    m_source->getNext([=](bool success, const QList<StandardDocumentItem> &items) {
        receiveItems(success, items, MAX_EMPTY_PAGE_FETCH);
    });

    return true;
}

QHash<int, QByteArray> StandardDocumentListModel::roleNames() const
{
    QHash<int, QByteArray> roles;

    roles[UriRole] = "uri";
    roles[CidRole] = "cid";
    roles[DidRole] = "did";

    roles[TitleRole] = "title";
    roles[DescriptionRole] = "description";
    roles[PreviewRole] = "preview";
    roles[TextContentRole] = "textContent";
    roles[PublishedAtRole] = "publishedAt";
    roles[UpdatedAtRole] = "updatedAt";
    roles[TagsRole] = "tags";
    roles[LabelsRole] = "labels";
    roles[CoverImageRole] = "coverImage";
    roles[BskyPostUriRole] = "bskyPostUri";
    roles[PermalinkRole] = "permalink";
    roles[PermalinkReadyRole] = "permalinkReady";

    roles[PublicationUriRole] = "publicationUri";
    roles[PublicationNameRole] = "publicationName";
    roles[PublicationIconRole] = "publicationIcon";
    roles[PublicationUrlRole] = "publicationUrl";

    return roles;
}

void StandardDocumentListModel::setSource(AbstractDocumentSource *source)
{
    if (source == nullptr) {
        source = m_authorSource;
    }
    if (m_source == source)
        return;
    if (m_source != nullptr) {
        disconnect(m_source, &AbstractDocumentSource::errorOccurred, this,
                   &StandardDocumentListModel::errorOccurred);
    }
    m_source = source;
    connect(m_source, &AbstractDocumentSource::errorOccurred, this,
            &StandardDocumentListModel::errorOccurred);
}

void StandardDocumentListModel::receiveItems(bool success, const QList<StandardDocumentItem> &items,
                                             int remaining_pages)
{
    if (success && appendItems(filterFetchedItems(items)) == 0 && remaining_pages > 0
        && m_source->hasNext()) {
        // 公開前のドキュメントだけのページだったときは表示できるものが見つかるまで続きを取得する
        // (空のページが続くリポジトリで取得し続けないように回数を制限する)
        m_source->getNext([=](bool success, const QList<StandardDocumentItem> &items) {
            receiveItems(success, items, remaining_pages - 1);
        });
        return;
    }
    setRunning(false);
}

int StandardDocumentListModel::appendItems(const QList<StandardDocumentItem> &items)
{
    const QDateTime now = QDateTime::currentDateTimeUtc();
    QList<StandardDocumentItem> appended;
    for (const auto &item : items) {
        if (SiteStandardUtil::isPublished(item.record, now)) {
            insertItem(item);
            appended.append(item);
        } else {
            // 公開日時が未来に変更された場合などは一覧から除く
            removeItem(item.uri);
        }
    }
    resolvePublications(appended);
    return appended.count();
}

void StandardDocumentListModel::removeItem(const QString &uri)
{
    const int row = findRow(uri);
    if (row < 0)
        return;
    beginRemoveRows(QModelIndex(), row, row);
    m_sortDateTime.remove(uri);
    m_documentList.removeAt(row);
    endRemoveRows();
}

QList<StandardDocumentItem>
StandardDocumentListModel::filterFetchedItems(const QList<StandardDocumentItem> &items)
{
    return items;
}

void StandardDocumentListModel::clear()
{
    if (m_documentList.isEmpty())
        return;
    beginRemoveRows(QModelIndex(), 0, m_documentList.count() - 1);
    m_documentList.clear();
    m_sortDateTime.clear();
    endRemoveRows();
}

void StandardDocumentListModel::insertItem(const StandardDocumentItem &item)
{
    const int exist_row = findRow(item.uri);
    if (exist_row >= 0) {
        beginRemoveRows(QModelIndex(), exist_row, exist_row);
        m_sortDateTime.remove(item.uri);
        m_documentList.removeAt(exist_row);
        endRemoveRows();
    }

    // 更新日時の新しい順(同じ日時ならuriの降順)
    const QDateTime sort_date_time = SiteStandardUtil::sortDateTime(item.record);
    int row = 0;
    for (; row < m_documentList.count(); row++) {
        const StandardDocumentItem &current = m_documentList.at(row);
        const QDateTime current_date_time = m_sortDateTime.value(current.uri);
        if (current_date_time < sort_date_time
            || (current_date_time == sort_date_time && current.uri < item.uri)) {
            break;
        }
    }
    beginInsertRows(QModelIndex(), row, row);
    m_sortDateTime[item.uri] = sort_date_time;
    m_documentList.insert(row, item);
    endInsertRows();
}

int StandardDocumentListModel::findRow(const QString &uri) const
{
    for (int row = 0; row < m_documentList.count(); row++) {
        if (m_documentList.at(row).uri == uri) {
            return row;
        }
    }
    return -1;
}

void StandardDocumentListModel::resolvePublications(const QList<StandardDocumentItem> &items)
{
    for (const auto &item : items) {
        if (!SiteStandardUtil::isPublicationUri(item.record.site))
            continue;
        // ドキュメントを取得したPDSはpublicationの取得にも使える
        m_publicationResolver->setServiceEndpoint(item.did, item.serviceEndpoint);
        m_publicationResolver->resolve(item.record.site);
    }
}

void StandardDocumentListModel::updatePublication(const QString &uri)
{
    const QVector<int> roles = QVector<int>()
            << PermalinkRole << PermalinkReadyRole << PublicationNameRole << PublicationIconRole
            << PublicationUrlRole;
    for (int row = 0; row < m_documentList.count(); row++) {
        if (m_documentList.at(row).record.site == uri) {
            emit dataChanged(index(row), index(row), roles);
        }
    }
}

QString StandardDocumentListModel::blobUrl(const QString &service_endpoint, const QString &did,
                                           const QString &cid) const
{
    QString service = service_endpoint;
    if (service.isEmpty()) {
        // 自分のPDS(他のアカウントのPDSが不明なときに自分のPDSへ問い合わせない)
        const AtProtocolInterface::AccountData current_account = account();
        if (did != current_account.did)
            return QString();
        service = current_account.service_endpoint.isEmpty() ? current_account.service
                                                             : current_account.service_endpoint;
    }
    while (service.endsWith('/')) {
        service.chop(1);
    }
    if (service.isEmpty() || did.isEmpty() || cid.isEmpty())
        return QString();
    return QString("%1/xrpc/com.atproto.sync.getBlob?did=%2&cid=%3").arg(service, did, cid);
}

QString StandardDocumentListModel::makePreview(const QString &text)
{
    if (text.length() <= PREVIEW_LENGTH)
        return text;
    int length = PREVIEW_LENGTH;
    if (text.at(length - 1).isHighSurrogate()) {
        // サロゲートペアの途中で切らない
        length--;
    }
    return text.left(length) + QChar(0x2026);
}

bool StandardDocumentListModel::running() const
{
    return m_running;
}

void StandardDocumentListModel::setRunning(bool newRunning)
{
    if (m_running == newRunning)
        return;
    m_running = newRunning;
    emit runningChanged();
}

QString StandardDocumentListModel::targetDid() const
{
    return m_targetDid;
}

void StandardDocumentListModel::setTargetDid(const QString &newTargetDid)
{
    if (m_targetDid == newTargetDid)
        return;
    m_targetDid = newTargetDid;
    emit targetDidChanged();
}

QString StandardDocumentListModel::targetServiceEndpoint() const
{
    return m_targetServiceEndpoint;
}

void StandardDocumentListModel::setTargetServiceEndpoint(const QString &newTargetServiceEndpoint)
{
    if (m_targetServiceEndpoint == newTargetServiceEndpoint)
        return;
    m_targetServiceEndpoint = newTargetServiceEndpoint;
    emit targetServiceEndpointChanged();
}

void StandardDocumentListModel::setPlcDirectory(const QString &newPlcDirectory)
{
    m_plcDirectory = newPlcDirectory;
}
