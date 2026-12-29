#include "scheduledpostlistmodel.h"
#include "account/accountmanager.h"
#include "atprotocol/app/chronosky/schedule/appchronoskyscheduledeletepost.h"
#include "atprotocol/app/chronosky/schedule/appchronoskyschedulelistitems.h"
#include "atprotocol/lexicons_func_unknown.h"
#include "extension/app/chronosky/appchronoskyscheduleupdatepost.h"
#include "operation/scheduledpostoperator.h"

using AtProtocolInterface::AppChronoskyScheduleDeletePost;
using AtProtocolInterface::AppChronoskyScheduleListItems;
using AtProtocolInterface::AppChronoskyScheduleUpdatePost;
typedef AtProtocolType::AppChronoskyScheduleListItems::ScheduleItem ScheduleItem;
typedef AtProtocolType::AppChronoskyScheduleListItems::ScheduleItemEmbedType ScheduleItemEmbedType;

ScheduledPostListModel::ScheduledPostListModel(QObject *parent)
    : QAbstractListModel { parent },
      m_page(0),
      m_hasMore(false),
      m_running(false),
      m_status(QStringLiteral("PENDING"))
{
}

int ScheduledPostListModel::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    return m_items.count();
}

QVariant ScheduledPostListModel::data(const QModelIndex &index, int role) const
{
    return item(index.row(), static_cast<ScheduledPostListModelRoles>(role));
}

QVariant ScheduledPostListModel::item(int row, ScheduledPostListModelRoles role) const
{
    if (row < 0 || row >= m_items.count())
        return QVariant();

    const ScheduleItem &current = m_items.at(row);
    switch (role) {
    case IdRole:
        return current.id;
    case TextRole:
        return current.text;
    case ScheduledAtRole:
        return AtProtocolType::LexiconsTypeUnknown::formatDateTime(current.scheduledAt, true);
    case ScheduledAtDateTimeRole:
        return QDateTime::fromString(current.scheduledAt, Qt::ISODateWithMs).toLocalTime();
    case StatusRole:
        return current.status;
    case ErrorMsgRole:
        return current.errorMsg;
    case ImageThumbsRole:
        return imageThumbs(current);
    case ImageCountRole:
        return imageCount(current);
    case ThreadCountRole:
        return current.children.count() + 1;
    case LangsRole:
        return QStringList(current.langs);
    case EditableRole:
        return isEditable(current.status, current.scheduledAt, QDateTime::currentDateTimeUtc());
    default:
        break;
    }
    return QVariant();
}

int ScheduledPostListModel::indexOf(const QString &id) const
{
    for (int i = 0; i < m_items.count(); i++) {
        if (m_items.at(i).id == id) {
            return i;
        }
    }
    return -1;
}

AtProtocolInterface::AccountData ScheduledPostListModel::account() const
{
    return AccountManager::getInstance()->getAccount(m_account.uuid);
}

void ScheduledPostListModel::setAccount(const QString &uuid)
{
    m_account.uuid = uuid;
}

void ScheduledPostListModel::clear()
{
    if (!m_items.isEmpty()) {
        beginRemoveRows(QModelIndex(), 0, m_items.count() - 1);
        m_items.clear();
        endRemoveRows();
    }
    m_page = 0;
    setHasMore(false);
}

void ScheduledPostListModel::getLatest()
{
    if (running())
        return;
    clear();
    requestItems(1);
}

void ScheduledPostListModel::getNext()
{
    if (running() || !hasMore())
        return;
    requestItems(m_page + 1);
}

void ScheduledPostListModel::update(const QString &id, const QString &text,
                                    const QDateTime &scheduled_at)
{
    if (running())
        return;
    setRunning(true);

    AppChronoskyScheduleUpdatePost *update_post = new AppChronoskyScheduleUpdatePost(this);
    connect(update_post, &AppChronoskyScheduleUpdatePost::finished, this, [=](bool success) {
        if (success) {
            const int row = indexOf(id);
            if (row >= 0) {
                const auto &post = update_post->scheduledPost();
                if (!post.text.isEmpty() || !text.isEmpty()) {
                    m_items[row].text = post.text.isEmpty() ? text : post.text;
                }
                if (!post.scheduledAt.isEmpty()) {
                    m_items[row].scheduledAt = post.scheduledAt;
                } else if (scheduled_at.isValid()) {
                    m_items[row].scheduledAt = AtProtocolInterface::AppChronoskyScheduleCreatePost::
                            toScheduledAtString(scheduled_at);
                }
                emit dataChanged(index(row), index(row));
            }
        } else {
            emit errorOccurred(update_post->errorCode(),
                               ScheduledPostOperator::makeErrorMessage(update_post->errorMessage(),
                                                                       update_post->replyJson()));
        }
        setRunning(false);
        emit finishedUpdate(success);
        update_post->deleteLater();
    });
    update_post->setAccount(account());
    update_post->updatePost(id, text, scheduled_at);
}

void ScheduledPostListModel::remove(const QString &id)
{
    if (running())
        return;
    setRunning(true);

    AppChronoskyScheduleDeletePost *delete_post = new AppChronoskyScheduleDeletePost(this);
    connect(delete_post, &AppChronoskyScheduleDeletePost::finished, this, [=](bool success) {
        if (success) {
            const int row = indexOf(id);
            if (row >= 0) {
                beginRemoveRows(QModelIndex(), row, row);
                m_items.removeAt(row);
                endRemoveRows();
            }
        } else {
            emit errorOccurred(delete_post->errorCode(),
                               ScheduledPostOperator::makeErrorMessage(delete_post->errorMessage(),
                                                                       delete_post->replyJson()));
        }
        setRunning(false);
        emit finishedRemove(success);
        delete_post->deleteLater();
    });
    delete_post->setAccount(account());
    delete_post->deletePost(id);
}

bool ScheduledPostListModel::isEditable(const QString &status, const QString &scheduled_at,
                                        const QDateTime &now)
{
    if (status != QStringLiteral("PENDING"))
        return false;
    const QDateTime at = QDateTime::fromString(scheduled_at, Qt::ISODateWithMs);
    if (!at.isValid())
        return false;
    return now.addSecs(EDIT_DEADLINE_SECONDS) < at;
}

bool ScheduledPostListModel::running() const
{
    return m_running;
}

void ScheduledPostListModel::setRunning(bool newRunning)
{
    if (m_running == newRunning)
        return;
    m_running = newRunning;
    emit runningChanged();
}

QString ScheduledPostListModel::status() const
{
    return m_status;
}

void ScheduledPostListModel::setStatus(const QString &newStatus)
{
    if (m_status == newStatus)
        return;
    m_status = newStatus;
    emit statusChanged();
}

bool ScheduledPostListModel::hasMore() const
{
    return m_hasMore;
}

QHash<int, QByteArray> ScheduledPostListModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[ModelData] = "modelData";
    roles[IdRole] = "scheduledPostId";
    roles[TextRole] = "text";
    roles[ScheduledAtRole] = "scheduledAt";
    roles[ScheduledAtDateTimeRole] = "scheduledAtDateTime";
    roles[StatusRole] = "status";
    roles[ErrorMsgRole] = "errorMsg";
    roles[ImageThumbsRole] = "imageThumbs";
    roles[ImageCountRole] = "imageCount";
    roles[ThreadCountRole] = "threadCount";
    roles[LangsRole] = "langs";
    roles[EditableRole] = "editable";
    return roles;
}

void ScheduledPostListModel::requestItems(int page)
{
    setRunning(true);

    AppChronoskyScheduleListItems *list_items = new AppChronoskyScheduleListItems(this);
    connect(list_items, &AppChronoskyScheduleListItems::finished, this, [=](bool success) {
        if (success) {
            QList<ScheduleItem> items;
            for (const auto &item : list_items->itemsList()) {
                // 一覧はPOSTだけを扱う(リポストと削除の予約は対象外)
                if (item.kind == QStringLiteral("POST") && indexOf(item.id) < 0) {
                    items.append(item);
                }
            }
            if (!items.isEmpty()) {
                beginInsertRows(QModelIndex(), m_items.count(),
                                m_items.count() + items.count() - 1);
                m_items.append(items);
                endInsertRows();
            }
            m_page = page;
            setHasMore(list_items->pagination().page < list_items->pagination().totalPages);
        } else {
            emit errorOccurred(list_items->errorCode(),
                               ScheduledPostOperator::makeErrorMessage(list_items->errorMessage(),
                                                                       list_items->replyJson()));
        }
        setRunning(false);
        emit finished(success);
        list_items->deleteLater();
    });
    list_items->setAccount(account());
    list_items->listItems(m_status, QStringLiteral("POST"), page, PAGE_SIZE, QString());
}

void ScheduledPostListModel::setHasMore(bool newHasMore)
{
    if (m_hasMore == newHasMore)
        return;
    m_hasMore = newHasMore;
    emit hasMoreChanged();
}

QStringList ScheduledPostListModel::imageThumbs(const ScheduleItem &item) const
{
    QStringList thumbs;
    if (item.embed_type == ScheduleItemEmbedType::embed_AppChronoskyScheduleListPosts_ImageView) {
        for (const auto &image : item.embed_AppChronoskyScheduleListPosts_ImageView.images) {
            thumbs.append(image.thumb);
        }
    }
    return thumbs;
}

int ScheduledPostListModel::imageCount(const ScheduleItem &item) const
{
    int count = 0;
    if (item.embed_type == ScheduleItemEmbedType::embed_AppChronoskyScheduleListPosts_ImageView) {
        count = item.embed_AppChronoskyScheduleListPosts_ImageView.images.count();
    } else if (item.embed_type == ScheduleItemEmbedType::embed_AppBskyEmbedImages_Main) {
        count = item.embed_AppBskyEmbedImages_Main.images.count();
    }
    // スレッドに分けた画像も数える
    for (const auto &child : item.children) {
        if (child) {
            count += imageCount(*child);
        }
    }
    return count;
}
