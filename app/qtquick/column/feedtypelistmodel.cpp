#include "feedtypelistmodel.h"

#include "atprotocol/lexicons.h"
#include "atprotocol/app/bsky/actor/appbskyactorgetpreferences.h"
#include "atprotocol/app/bsky/feed/appbskyfeedgetfeedgenerators.h"
#include "atprotocol/app/bsky/graph/appbskygraphgetlists.h"
#include "account/accountmanager.h"

using AtProtocolInterface::AppBskyActorGetPreferences;
using AtProtocolInterface::AppBskyFeedGetFeedGenerators;
using AtProtocolInterface::AppBskyGraphGetLists;
using namespace AtProtocolType::AppBskyActorDefs;

namespace {
struct PresetRealtimeFeed
{
    const char *name;
    const char *condition;
};
const PresetRealtimeFeed preset_realtime_feeds[] = {
    { QT_TRANSLATE_NOOP("FeedTypeListModel", "Following"),
      "{\"or\": [{\"following\": {}},{\"me\": {}}]}" },
    { QT_TRANSLATE_NOOP("FeedTypeListModel", "Followers"), "{\"followers\": {}}" },
    { QT_TRANSLATE_NOOP("FeedTypeListModel", "Mutual following"),
      "{\"or\": [{\"and\": [{\"following\": {}},{\"followers\": {}}]},{\"me\": {}}]}" },
    { QT_TRANSLATE_NOOP("FeedTypeListModel", "Following and Followers"),
      "{\"or\": [{\"following\": {}},{\"followers\": {}},{\"me\": {}}]}" },
};
}

FeedTypeListModel::FeedTypeListModel(QObject *parent) : AtpAbstractListModel { parent }
{
    clear();
}

int FeedTypeListModel::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    return m_feedTypeItemList.count();
}

QVariant FeedTypeListModel::data(const QModelIndex &index, int role) const
{
    return item(index.row(), static_cast<FeedTypeListModelRoles>(role));
}

QVariant FeedTypeListModel::item(int row, FeedTypeListModelRoles role) const
{
    if (row < 0 || row >= m_feedTypeItemList.count())
        return QVariant();

    if (role == GroupRole)
        return m_feedTypeItemList.at(row).group;
    else if (role == FeedTypeRole)
        return static_cast<int>(m_feedTypeItemList.at(row).type);
    else if (role == EditableRole)
        return m_feedTypeItemList.at(row).editable;
    else if (role == RuleIdRole)
        return m_feedTypeItemList.at(row).rule_id;
    else if (role == EnabledRole) {
        if (m_feedTypeItemList.at(row).type == FeedComponentType::ChatList) {
            return account().scope.contains(AtProtocolInterface::AccountScope::DirectMessage);
        } else {
            return true;
        }
    } else if (m_feedTypeItemList.at(row).type == FeedComponentType::ListFeed) {
        if (role == DisplayNameRole)
            return m_feedTypeItemList.at(row).list.name;
        else if (role == AvatarRole)
            return m_feedTypeItemList.at(row).list.avatar;
        else if (role == UriRole)
            return m_feedTypeItemList.at(row).list.uri;
        else if (role == CreatorDisplayNameRole) {
            if (m_feedTypeItemList.at(row).list.creator) {
                return m_feedTypeItemList.at(row).list.creator->displayName;
            } else {
                return QString();
            }
        }
    } else {
        if (role == DisplayNameRole)
            return m_feedTypeItemList.at(row).generator.displayName;
        else if (role == AvatarRole)
            return m_feedTypeItemList.at(row).generator.avatar;
        else if (role == UriRole)
            return m_feedTypeItemList.at(row).generator.uri;
        else if (role == CreatorDisplayNameRole)
            return m_feedTypeItemList.at(row).generator.creator.displayName;
    }
    return QVariant();
}

int FeedTypeListModel::indexOf(const QString &cid) const
{
    Q_UNUSED(cid)
    return -1;
}

QString FeedTypeListModel::getRecordText(const QString &cid)
{
    Q_UNUSED(cid)
    return QString();
}

void FeedTypeListModel::clear()
{
    m_cursor.clear();
    if (!m_feedTypeItemList.isEmpty()) {
        beginRemoveRows(QModelIndex(), 0, rowCount() - 1);
        m_feedTypeItemList.clear();
        endRemoveRows();
    }

    // デフォルトで追加した状態にするアイテムを増減させるときは
    // AddColumnDialog.qmlのchangeColumnTypeView()を
    // 修正しないとカスタムフィードなどが読み込まれない
    beginInsertRows(QModelIndex(), 0, 9);
    {
        FeedTypeItem item;
        item.group = tr("Default Feeds");
        item.type = FeedComponentType::Timeline;
        item.generator.displayName = tr("Following");
        m_feedTypeItemList.append(item);
    }
    {
        FeedTypeItem item;
        item.group = tr("Default Feeds");
        item.type = FeedComponentType::Notification;
        item.generator.displayName = tr("Notification");
        m_feedTypeItemList.append(item);
    }
    for (const auto &preset : preset_realtime_feeds) {
        FeedTypeItem item;
        item.group = tr("Realtime Feeds");
        item.type = FeedComponentType::RealtimeFeed;
        item.generator.displayName = tr(preset.name);
        item.generator.uri = QString::fromUtf8(preset.condition);
        m_feedTypeItemList.append(item);
    }
    {
        FeedTypeItem item;
        item.group = tr("Realtime Feeds");
        item.type = FeedComponentType::EditRealtimeFeed;
        item.generator.displayName = tr("Create Realtime Feed");
        item.generator.uri = "";
        m_feedTypeItemList.append(item);
    }
    {
        FeedTypeItem item;
        item.group = tr("Chat");
        item.type = FeedComponentType::ChatList;
        item.generator.displayName = tr("Chat list");
        m_feedTypeItemList.append(item);
    }
    {
        FeedTypeItem item;
        item.group = tr("Saved");
        item.type = FeedComponentType::Bookmark;
        item.generator.displayName = tr("Saved posts");
        m_feedTypeItemList.append(item);
    }
    {
        FeedTypeItem item;
        item.group = tr("Standard.site");
        item.type = FeedComponentType::StandardDocuments;
        item.generator.displayName = tr("Subscribed articles");
        m_feedTypeItemList.append(item);
    }
    endInsertRows();
}

bool FeedTypeListModel::getLatest()
{
    if (running())
        return false;
    setRunning(true);

    clear();
    reloadRealtimeFeedRules();

    AppBskyActorGetPreferences *pref = new AppBskyActorGetPreferences(this);
    connect(pref, &AppBskyActorGetPreferences::finished, this, [=](bool success) {
        if (success) {
            for (const auto &feed : pref->preferences().savedFeedsPref) {
                m_cueUri = feed.saved;
            }
        } else {
            emit errorOccurred(pref->errorCode(), pref->errorMessage());
        }
        QTimer::singleShot(10, this, &FeedTypeListModel::getFeedDetails);
        pref->deleteLater();
    });
    pref->setAccount(account());
    pref->getPreferences();

    return true;
}

bool FeedTypeListModel::getNext()
{
    return true;
}

bool FeedTypeListModel::isPresetRealtimeFeedName(const QString &name)
{
    for (const auto &preset : preset_realtime_feeds) {
        if (name == tr(preset.name) || name == QString::fromUtf8(preset.name)) {
            return true;
        }
    }
    return false;
}

void FeedTypeListModel::reloadRealtimeFeedRules()
{

    AccountManager *manager = AccountManager::getInstance();
    const QList<AtProtocolInterface::RealtimeFeedRule> rules =
            manager->getRealtimeFeedRules(account().uuid);
    int rule_insert_pos = 0;
    QHash<QString, int> rule_pos; // QHash<rule_id, pos>
    for (const auto &item : m_feedTypeItemList) {
        if (item.type == FeedComponentType::RealtimeFeed && item.editable) {
            rule_pos[item.rule_id] = rule_insert_pos;
        } else if (item.type == FeedComponentType::EditRealtimeFeed) {
            break;
        }
        rule_insert_pos++;
    }
    for (const auto &rule : rules) {
        if (rule_pos.contains(rule.id)) {
            int pos = rule_pos[rule.id];
            m_feedTypeItemList[pos].generator.displayName = rule.name;
            m_feedTypeItemList[pos].generator.uri = rule.condition;
            emit dataChanged(index(pos), index(pos));
        } else {
            FeedTypeItem item;
            item.group = tr("Realtime Feeds");
            item.type = FeedComponentType::RealtimeFeed;
            item.generator.displayName = rule.name;
            item.generator.uri = rule.condition;
            item.editable = true;
            item.rule_id = rule.id;
            beginInsertRows(QModelIndex(), rule_insert_pos, rule_insert_pos);
            m_feedTypeItemList.insert(rule_insert_pos, item);
            endInsertRows();
            rule_insert_pos++;
        }
    }
}

void FeedTypeListModel::removeRealtimeFeedRule(int row)
{
    if (row < 0 || row >= m_feedTypeItemList.count())
        return;

    AccountManager *manager = AccountManager::getInstance();
    manager->removeRealtimeFeedRule(account().uuid, m_feedTypeItemList.at(row).rule_id);
    beginRemoveRows(QModelIndex(), row, row);
    m_feedTypeItemList.removeAt(row);
    endRemoveRows();
}

QHash<int, QByteArray> FeedTypeListModel::roleNames() const
{
    QHash<int, QByteArray> roles;

    roles[GroupRole] = "group";
    roles[FeedTypeRole] = "feedType";
    roles[DisplayNameRole] = "displayName";
    roles[AvatarRole] = "avatar";
    roles[UriRole] = "uri";
    roles[CreatorDisplayNameRole] = "creatorDisplayName";
    roles[EditableRole] = "editable";
    roles[EnabledRole] = "enabled";
    roles[RuleIdRole] = "ruleId";

    return roles;
}

bool FeedTypeListModel::checkVisibility(const QString &cid)
{
    Q_UNUSED(cid)
    return true;
}

void FeedTypeListModel::getFeedDetails()
{
    if (m_cueUri.isEmpty()) {
        FeedTypeItem item;
        item.group = tr("My Feeds");
        item.type = FeedComponentType::DiscoverFeeds;
        item.generator.displayName = tr("Discover Feeds");
        beginInsertRows(QModelIndex(), rowCount(), rowCount());
        m_feedTypeItemList.append(item);
        endInsertRows();

        QTimer::singleShot(10, this, &FeedTypeListModel::getLists);
        return;
    }

    // 最大25個までいっきに取得できる
    QStringList uris;
    for (int i = 0; i < 25; i++) {
        if (m_cueUri.isEmpty())
            break;
        uris.append(m_cueUri.first());
        m_cueUri.removeFirst();
    }

    AppBskyFeedGetFeedGenerators *generators = new AppBskyFeedGetFeedGenerators(this);
    connect(generators, &AppBskyFeedGetFeedGenerators::finished, this, [=](bool success) {
        if (success) {
            // apiで渡した順番と逆順で結果が来るので元の順番で追加する
            // 結果の仕様がいつ変わるか分からないのでAPIに投げるuriの順番で制御しない
            for (const auto &uri : std::as_const(uris)) {
                for (const auto &generator : generators->feedsList()) {
                    if (uri == generator.uri) {
                        FeedTypeItem item;
                        item.group = tr("My Feeds");
                        item.type = FeedComponentType::CustomFeed;
                        item.generator = generator;
                        beginInsertRows(QModelIndex(), rowCount(), rowCount());
                        m_feedTypeItemList.append(item);
                        endInsertRows();
                        break;
                    }
                }
            }
        } else {
            emit errorOccurred(generators->errorCode(), generators->errorMessage());
        }
        QTimer::singleShot(10, this, &FeedTypeListModel::getFeedDetails);
        generators->deleteLater();
    });
    generators->setAccount(account());
    generators->getFeedGenerators(uris);
}

void FeedTypeListModel::getLists()
{
    AppBskyGraphGetLists *lists = new AppBskyGraphGetLists(this);
    connect(lists, &AppBskyGraphGetLists::finished, this, [=](bool success) {
        if (success) {
            if (m_cursor.isEmpty()) {
                m_cursor = lists->cursor();
            }
            for (const auto &list : lists->listsList()) {
                if (list.purpose == "app.bsky.graph.defs#modlist") {
                    continue;
                }
                FeedTypeItem item;
                item.group = tr("My Lists");
                item.type = FeedComponentType::ListFeed;
                item.list = list;
                beginInsertRows(QModelIndex(), rowCount(), rowCount());
                m_feedTypeItemList.append(item);
                endInsertRows();
            }
        } else {
            emit errorOccurred(lists->errorCode(), lists->errorMessage());
        }

        setRunning(false);
        lists->deleteLater();
    });
    lists->setAccount(account());
    lists->getLists(account().did, 0, QString(), QStringList());
}
