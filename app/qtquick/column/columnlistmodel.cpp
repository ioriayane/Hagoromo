#include "columnlistmodel.h"
#include "common.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QUuid>

#include <account/accountmanager.h>

ColumnListModel::ColumnListModel(QObject *parent)
    : QAbstractListModel { parent }, m_selectedPosition(-1)
{
}

int ColumnListModel::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    return m_columnList.count();
}

QVariant ColumnListModel::data(const QModelIndex &index, int role) const
{
    return item(index.row(), static_cast<ColumnListModelRoles>(role));
}

QVariant ColumnListModel::item(int row, ColumnListModelRoles role) const
{
    if (row < 0 || row >= m_columnList.count())
        return QVariant();

    if (role == KeyRole)
        return m_columnList.at(row).key;
    else if (role == AccountUuidRole)
        return m_columnList.at(row).account_uuid;
    else if (role == ComponentTypeRole)
        return static_cast<int>(m_columnList.at(row).component_type);
    else if (role == AutoLoadingRole)
        return m_columnList.at(row).auto_loading;
    else if (role == LoadingIntervalRole)
        return m_columnList.at(row).loading_interval;
    else if (role == WidthRole)
        return m_columnList.at(row).width;
    else if (role == ImageLayoutTypeRole)
        return static_cast<int>(m_columnList.at(row).image_layout_type);
    else if (role == NameRole)
        return m_columnList.at(row).name;
    else if (role == ValueRole)
        return m_columnList.at(row).value;
    else if (role == ValueListRole)
        return m_columnList.at(row).value_list;
    else if (role == RuleIdRole)
        return m_columnList.at(row).rule_id;

    else if (role == SelectedRole)
        return (m_columnList.at(row).position == m_selectedPosition);

    else if (role == VisibleLikeRole)
        return m_columnList.at(row).type_visibility.like;
    else if (role == VisibleRepostRole)
        return m_columnList.at(row).type_visibility.repost;
    else if (role == VisibleFollowRole)
        return m_columnList.at(row).type_visibility.follow;
    else if (role == VisibleMentionRole)
        return m_columnList.at(row).type_visibility.mention;
    else if (role == VisibleReplyRole)
        return m_columnList.at(row).type_visibility.reply;
    else if (role == VisibleQuoteRole)
        return m_columnList.at(row).type_visibility.quote;
    else if (role == VisibleLikeViaRepostRole)
        return m_columnList.at(row).type_visibility.like_via_repost;
    else if (role == VisibleRepostViaRepostRole)
        return m_columnList.at(row).type_visibility.repost_via_repost;
    else if (role == VisibleReplyToUnfollowedUsersRole)
        return m_columnList.at(row).type_visibility.reply_to_unfollowed_users;
    else if (role == VisibleRepostOfOwnRole)
        return m_columnList.at(row).type_visibility.repost_of_own;
    else if (role == VisibleRepostOfFollowingUsersRole)
        return m_columnList.at(row).type_visibility.repost_of_following_users;
    else if (role == VisibleRepostOfUnfollowingUsersRole)
        return m_columnList.at(row).type_visibility.repost_of_unfollowing_users;
    else if (role == VisibleRepostOfMineRole)
        return m_columnList.at(row).type_visibility.repost_of_mine;
    else if (role == VisibleRepostByMeRole)
        return m_columnList.at(row).type_visibility.repost_by_me;
    else if (role == VisibleSubscribedPostRole)
        return m_columnList.at(row).type_visibility.subscribed_post;
    else if (role == AggregateReactionsRole)
        return m_columnList.at(row).aggregate_reactions;
    else if (role == RealtimeRole)
        return m_columnList.at(row).realtime;

    return QVariant();
}

void ColumnListModel::update(int row, ColumnListModelRoles role, const QVariant &value)
{
    if (row < 0 || row >= m_columnList.count())
        return;

    if (role == KeyRole)
        m_columnList[row].key = value.toString();
    else if (role == AccountUuidRole)
        m_columnList[row].account_uuid = value.toString();
    else if (role == ComponentTypeRole)
        m_columnList[row].component_type = static_cast<FeedComponentType>(value.toInt());
    else if (role == AutoLoadingRole)
        m_columnList[row].auto_loading = value.toBool();
    else if (role == LoadingIntervalRole)
        m_columnList[row].loading_interval = value.toInt();
    else if (role == WidthRole)
        m_columnList[row].width = value.toInt();
    else if (role == ImageLayoutTypeRole)
        m_columnList[row].image_layout_type = static_cast<ImageLayoutType>(value.toInt());
    else if (role == NameRole)
        m_columnList[row].name = value.toString();
    else if (role == ValueRole)
        m_columnList[row].value = value.toString();
    else if (role == ValueListRole)
        m_columnList[row].value_list = value.toStringList();
    else if (role == RuleIdRole)
        m_columnList[row].rule_id = value.toString();

    else if (role == VisibleLikeRole)
        m_columnList[row].type_visibility.like = value.toBool();
    else if (role == VisibleRepostRole)
        m_columnList[row].type_visibility.repost = value.toBool();
    else if (role == VisibleFollowRole)
        m_columnList[row].type_visibility.follow = value.toBool();
    else if (role == VisibleMentionRole)
        m_columnList[row].type_visibility.mention = value.toBool();
    else if (role == VisibleReplyRole)
        m_columnList[row].type_visibility.reply = value.toBool();
    else if (role == VisibleQuoteRole)
        m_columnList[row].type_visibility.quote = value.toBool();
    else if (role == VisibleLikeViaRepostRole)
        m_columnList[row].type_visibility.like_via_repost = value.toBool();
    else if (role == VisibleRepostViaRepostRole)
        m_columnList[row].type_visibility.repost_via_repost = value.toBool();
    else if (role == VisibleReplyToUnfollowedUsersRole)
        m_columnList[row].type_visibility.reply_to_unfollowed_users = value.toBool();
    else if (role == VisibleRepostOfOwnRole)
        m_columnList[row].type_visibility.repost_of_own = value.toBool();
    else if (role == VisibleRepostOfFollowingUsersRole)
        m_columnList[row].type_visibility.repost_of_following_users = value.toBool();
    else if (role == VisibleRepostOfUnfollowingUsersRole)
        m_columnList[row].type_visibility.repost_of_unfollowing_users = value.toBool();
    else if (role == VisibleRepostOfMineRole)
        m_columnList[row].type_visibility.repost_of_mine = value.toBool();
    else if (role == VisibleRepostByMeRole)
        m_columnList[row].type_visibility.repost_by_me = value.toBool();
    else if (role == VisibleSubscribedPostRole)
        m_columnList[row].type_visibility.subscribed_post = value.toBool();
    else if (role == AggregateReactionsRole)
        m_columnList[row].aggregate_reactions = value.toBool();
    else if (role == RealtimeRole)
        m_columnList[row].realtime = value.toBool();

    emit dataChanged(index(row), index(row));

    save();
}

void ColumnListModel::append(const QString &account_uuid, int component_type, bool auto_loading,
                             int interval, int width, int image_layout_type, const QString &name,
                             const QString &value, const QStringList &value_list,
                             const QString &rule_id)
{
    insert(rowCount(), account_uuid, component_type, auto_loading, interval, width,
           image_layout_type, name, value, value_list, rule_id);
}

void ColumnListModel::insert(int row, const QString &account_uuid, int component_type,
                             bool auto_loading, int interval, int width, int image_layout_type,
                             const QString &name, const QString &value,
                             const QStringList &value_list, const QString &rule_id)
{
    if (row < 0 || row > m_columnList.count())
        return;

    ColumnItem item;
    item.position = row;
    item.key = QUuid::createUuid().toString(QUuid::WithoutBraces);
    item.account_uuid = account_uuid;
    item.component_type = static_cast<FeedComponentType>(component_type);
    item.auto_loading = auto_loading;
    item.loading_interval = interval;
    item.width = width;
    item.image_layout_type = static_cast<ImageLayoutType>(image_layout_type);
    item.name = name;
    item.value = value;
    item.value_list = value_list;
    item.rule_id = rule_id;

    if (m_columnList.isEmpty()) {
        m_selectedPosition = 0;
    }

    beginInsertRows(QModelIndex(), row, row);
    m_columnList.insert(row, item);
    endInsertRows();

    save();
}

int ColumnListModel::insertNext(const QString &key, const QString &account_uuid, int component_type,
                                bool auto_loading, int interval, int width, int image_layout_type,
                                const QString &name, const QString &value,
                                const QStringList &value_list, const QString &rule_id)
{
    insert(rowCount(), account_uuid, component_type, auto_loading, interval, width,
           image_layout_type, name, value, value_list, rule_id);

    int to_position = -1;
    int from_index = -1;
    int to_index = rowCount() - 1;
    for (int i = 0; i < m_columnList.length(); i++) {
        if (m_columnList.at(i).key == key) {
            to_position = m_columnList.at(i).position + 1;
            from_index = i;
            break;
        }
    }
    if (to_position == -1)
        return -1;
    for (int i = 0; i < m_columnList.length(); i++) {
        if (m_columnList.at(i).position >= to_position) {
            m_columnList[i].position++;
        }
    }
    m_columnList.last().position = to_position;

    emit dataChanged(index(from_index), index(to_index));

    save();

    return to_position;
}

void ColumnListModel::move(const QString &key, const MoveDirection direction)
{
    // モデルのリストの位置は変更しないで管理indexを移動させる

    int to_position = -1;
    int from_index = -1;
    int to_index = -1;
    for (int i = 0; i < m_columnList.length(); i++) {
        if (m_columnList.at(i).key == key) {
            if (direction == MoveLeft) {
                to_position = m_columnList.at(i).position - 1;
            } else {
                to_position = m_columnList.at(i).position + 1;
            }
            from_index = i;
        }
    }
    for (int i = 0; i < m_columnList.length(); i++) {
        if (m_columnList.at(i).position == to_position) {
            to_index = i;
        }
    }
    if (from_index == -1 || to_index == -1)
        return;

    int temp = m_columnList.at(from_index).position;
    m_columnList[from_index].position = m_columnList.at(to_index).position;
    m_columnList[to_index].position = temp;

    emit dataChanged(index(from_index), index(from_index));
    emit dataChanged(index(to_index), index(to_index));

    save();
}

void ColumnListModel::moveToPosition(const QString &key, int to_position)
{
    // モデルのリストの位置は変更しないで表示位置(position)を付け替える
    // 移動元と移動先の間にあるカラムは1つずつずらす

    if (to_position < 0 || to_position >= m_columnList.length())
        return;
    int from_index = indexOf(key);
    if (from_index < 0)
        return;
    const int from_position = m_columnList.at(from_index).position;
    if (from_position == to_position)
        return;

    for (int i = 0; i < m_columnList.length(); i++) {
        int &pos = m_columnList[i].position;
        if (i == from_index) {
            pos = to_position;
        } else if (from_position < to_position && pos > from_position && pos <= to_position) {
            pos--;
        } else if (from_position > to_position && pos >= to_position && pos < from_position) {
            pos++;
        }
    }

    // 選択位置もカラムに追従させる
    if (m_selectedPosition == from_position) {
        m_selectedPosition = to_position;
    } else if (from_position < to_position && m_selectedPosition > from_position
               && m_selectedPosition <= to_position) {
        m_selectedPosition--;
    } else if (from_position > to_position && m_selectedPosition >= to_position
               && m_selectedPosition < from_position) {
        m_selectedPosition++;
    }

    emit dataChanged(index(0), index(m_columnList.length() - 1));

    save();
}

int ColumnListModel::moveSelectionToLeft()
{
    if (m_selectedPosition > 0) {
        m_selectedPosition--;
        for (int i = 0; i < m_columnList.length(); i++) {
            if (m_columnList.at(i).position == m_selectedPosition) {
                emit dataChanged(index(i), index(i));
                break;
            }
        }
    }
    return m_selectedPosition;
}
int ColumnListModel::moveSelectionToRight()
{
    if (m_selectedPosition < (rowCount() - 1)) {
        m_selectedPosition++;
        for (int i = 0; i < m_columnList.length(); i++) {
            if (m_columnList.at(i).position == m_selectedPosition) {
                emit dataChanged(index(i), index(i));
                break;
            }
        }
    }
    return m_selectedPosition;
}

void ColumnListModel::moveSelection(int position)
{
    if (m_selectedPosition == position)
        return;
    if (position < 0 || position >= m_columnList.length())
        return;
    m_selectedPosition = position;
    for (int i = 0; i < m_columnList.length(); i++) {
        if (m_columnList.at(i).position == m_selectedPosition) {
            emit dataChanged(index(i), index(i));
            break;
        }
    }
}

void ColumnListModel::remove(int row)
{
    if (row < 0 || row >= m_columnList.count())
        return;

    beginRemoveRows(QModelIndex(), row, row);
    int remove_pos = m_columnList.at(row).position;
    m_columnList.removeAt(row);
    // 消したカラムよりも位置が大きいものをひとつ詰める
    for (int i = 0; i < m_columnList.length(); i++) {
        if (m_columnList.at(i).position > remove_pos) {
            if (m_columnList.at(i).position == m_selectedPosition) {
                m_selectedPosition--;
            }
            m_columnList[i].position--;
        }
    }
    // 選択位置が範囲外の場合は移動する
    if (m_selectedPosition >= m_columnList.length()) {
        m_selectedPosition = m_columnList.length() - 1;
    }
    endRemoveRows();

    save();
}

// カラム側からの操作で消すとき
void ColumnListModel::removeByKey(const QString &key)
{
    for (int i = 0; i < m_columnList.count(); i++) {
        if (m_columnList.at(i).key == key) {
            remove(i);
            break;
        }
    }
}

bool ColumnListModel::containsKey(const QString &key) const
{
    for (const auto &item : m_columnList) {
        if (item.key == key) {
            return true;
        }
    }
    return false;
}

int ColumnListModel::indexOf(const QString &key) const
{
    for (int i = 0; i < m_columnList.count(); i++) {
        if (m_columnList.at(i).key == key) {
            return i;
        }
    }
    return -1;
}

int ColumnListModel::indexOf(const QString &account_uuid, int component_type, int start) const
{
    for (int i = start; i < m_columnList.count(); i++) {
        if (m_columnList.at(i).account_uuid == account_uuid
            && m_columnList.at(i).component_type
                    == static_cast<FeedComponentType>(component_type)) {
            return i;
        }
    }
    return -1;
}

bool ColumnListModel::contains(const QString &account_uuid, int component_type) const
{
    for (const auto &item : m_columnList) {
        if (item.account_uuid == account_uuid
            && item.component_type == static_cast<FeedComponentType>(component_type)) {
            return true;
        }
    }
    return false;
}

// 自分のposition-1が入っているアイテムのインデックスを返す
QStringList ColumnListModel::keysOfRealtimeFeedRule(const QString &account_uuid,
                                                    const QString &rule_id) const
{
    QStringList keys;
    if (rule_id.isEmpty())
        return keys;
    for (const auto &item : m_columnList) {
        if (item.account_uuid == account_uuid
            && item.component_type == FeedComponentType::RealtimeFeed && item.rule_id == rule_id) {
            keys.append(item.key);
        }
    }
    return keys;
}

int ColumnListModel::updateRealtimeFeedRule(const QString &account_uuid, const QString &rule_id,
                                            const QString &name, const QString &condition)
{
    if (rule_id.isEmpty())
        return 0;
    int count = 0;
    for (int i = 0; i < m_columnList.count(); i++) {
        ColumnItem &item = m_columnList[i];
        if (item.account_uuid != account_uuid
            || item.component_type != FeedComponentType::RealtimeFeed || item.rule_id != rule_id) {
            continue;
        }
        if (item.name != name || item.value != condition) {
            item.name = name;
            item.value = condition;
            emit dataChanged(index(i), index(i));
            count++;
        }
    }
    if (count > 0) {
        save();
    }
    return count;
}

bool ColumnListModel::linkRealtimeFeedRule(ColumnItem &item) const
{
    // 条件の元になるのはルールなので、カラムの名前と条件をルールに合わせる。
    // 以前のバージョンで保存したカラムやルールはIDが一致しないので、名前で紐づける
    if (item.component_type != FeedComponentType::RealtimeFeed)
        return false;
    const QList<AtProtocolInterface::RealtimeFeedRule> rules =
            AccountManager::getInstance()->getRealtimeFeedRules(item.account_uuid);
    const AtProtocolInterface::RealtimeFeedRule *found = nullptr;
    if (!item.rule_id.isEmpty()) {
        for (const auto &rule : rules) {
            if (rule.id == item.rule_id) {
                found = &rule;
                break;
            }
        }
    }
    if (found == nullptr) {
        for (const auto &rule : rules) {
            if (rule.name == item.name) {
                found = &rule;
                break;
            }
        }
    }
    if (found == nullptr) {
        // 用意されている条件のカラム、または削除されたルールのカラム
        if (item.rule_id.isEmpty())
            return false;
        item.rule_id.clear();
        return true;
    }
    if (item.rule_id == found->id && item.name == found->name && item.value == found->condition) {
        return false;
    }
    item.rule_id = found->id;
    item.name = found->name;
    item.value = found->condition;
    return true;
}

int ColumnListModel::getPreviousRow(const int row)
{
    if (row < 0 || row >= m_columnList.count())
        return -1;

    int pos = m_columnList.at(row).position - 1;
    for (int i = 0; i < m_columnList.count(); i++) {
        if (m_columnList.at(i).position == pos) {
            return i;
        }
    }
    return -1;
}

int ColumnListModel::getPosition(const int row) const
{
    if (row < 0 || row >= m_columnList.count())
        return -1;
    return m_columnList.at(row).position;
}

QList<int> ColumnListModel::getRowListInOrderOfPosition() const
{
    QList<int> row_list;
    for (int i = 0; i < m_columnList.count(); i++) {
        row_list.append(i);
    }
    for (int i = 0; i < row_list.count() - 1; i++) {
        for (int j = i + 1; j < row_list.count(); j++) {
            if (m_columnList.at(row_list.at(i)).position
                > m_columnList.at(row_list.at(j)).position) {
                row_list.swapItemsAt(i, j);
            }
        }
    }
    return row_list;
}

void ColumnListModel::save() const
{
    QJsonArray column_array;
    for (const ColumnItem &item : m_columnList) {
        QJsonObject column_item;
        column_item["position"] = item.position;
        column_item["key"] = item.key;
        column_item["account_uuid"] = item.account_uuid;
        column_item["component_type"] = static_cast<int>(item.component_type);
        column_item["auto_loading"] = item.auto_loading;
        column_item["interval"] = item.loading_interval;
        column_item["width"] = item.width;
        column_item["image_layout_type"] = static_cast<int>(item.image_layout_type);
        column_item["name"] = item.name;
        column_item["value"] = item.value;
        column_item["value_list"] = QJsonArray::fromStringList(item.value_list);
        if (!item.rule_id.isEmpty()) {
            column_item["rule_id"] = item.rule_id;
        }
        column_item["aggregate_reactions"] = item.aggregate_reactions;
        column_item["realtime"] = item.realtime;

        QJsonObject notification;
        notification["like"] = item.type_visibility.like;
        notification["repost"] = item.type_visibility.repost;
        notification["follow"] = item.type_visibility.follow;
        notification["mention"] = item.type_visibility.mention;
        notification["reply"] = item.type_visibility.reply;
        notification["quote"] = item.type_visibility.quote;
        notification["like_via_repost"] = item.type_visibility.like_via_repost;
        notification["repost_via_repost"] = item.type_visibility.repost_via_repost;
        notification["reply_to_unfollowed_users"] = item.type_visibility.reply_to_unfollowed_users;
        notification["repost_of_own"] = item.type_visibility.repost_of_own;
        notification["repost_of_following_users"] = item.type_visibility.repost_of_following_users;
        notification["repost_of_unfollowing_users"] =
                item.type_visibility.repost_of_unfollowing_users;
        notification["repost_of_mine"] = item.type_visibility.repost_of_mine;
        notification["repost_by_me"] = item.type_visibility.repost_by_me;
        notification["subscribed_post"] = item.type_visibility.subscribed_post;
        column_item["type_visibility"] = notification;

        column_array.append(column_item);
    }

    Common::saveJsonDocument(QJsonDocument(column_array), QStringLiteral("column.json"));
}

void ColumnListModel::load()
{
    if (!m_columnList.isEmpty()) {
        beginRemoveRows(QModelIndex(), 0, rowCount() - 1);
        m_columnList.clear();
        endRemoveRows();
    }

    QJsonDocument doc = Common::loadJsonDocument(QStringLiteral("column.json"));

    if (doc.isArray() && !doc.array().isEmpty()) {
        bool skipped = false;
        bool linked = false;
        for (int i = 0; i < doc.array().count(); i++) {
            if (doc.array().at(i).isObject()) {
                QJsonObject obj = doc.array().at(i).toObject();
                ColumnItem item;
                item.position = obj.value("position").toInt(-1);
                item.key = obj.value("key").toString();
                item.account_uuid = obj.value("account_uuid").toString();
                item.component_type =
                        static_cast<FeedComponentType>(obj.value("component_type").toInt());
                item.auto_loading = obj.value("auto_loading").toBool(false);
                item.loading_interval = obj.value("interval").toInt(300000);
                item.width = obj.value("width").toInt(400);
                item.image_layout_type =
                        static_cast<ImageLayoutType>(obj.value("image_layout_type").toInt(1));
                item.name = obj.value("name").toString();
                item.value = obj.value("value").toString();
                for (const auto &v : obj.value("value_list").toArray()) {
                    item.value_list.append(v.toString());
                }
                item.rule_id = obj.value("rule_id").toString();
                item.aggregate_reactions = obj.value("aggregate_reactions").toBool(true);
                item.realtime = obj.value("realtime").toBool(false);

                item.type_visibility.like =
                        obj.value("type_visibility").toObject().value("like").toBool(true);
                item.type_visibility.repost =
                        obj.value("type_visibility").toObject().value("repost").toBool(true);
                item.type_visibility.follow =
                        obj.value("type_visibility").toObject().value("follow").toBool(true);
                item.type_visibility.mention =
                        obj.value("type_visibility").toObject().value("mention").toBool(true);
                item.type_visibility.reply =
                        obj.value("type_visibility").toObject().value("reply").toBool(true);
                item.type_visibility.quote =
                        obj.value("type_visibility").toObject().value("quote").toBool(true);
                item.type_visibility.like_via_repost = obj.value("type_visibility")
                                                               .toObject()
                                                               .value("like_via_repost")
                                                               .toBool(true);
                item.type_visibility.repost_via_repost = obj.value("type_visibility")
                                                                 .toObject()
                                                                 .value("repost_via_repost")
                                                                 .toBool(true);
                item.type_visibility.reply_to_unfollowed_users =
                        obj.value("type_visibility")
                                .toObject()
                                .value("reply_to_unfollowed_users")
                                .toBool(true);

                item.type_visibility.repost_of_own =
                        obj.value("type_visibility").toObject().value("repost_of_own").toBool(true);
                item.type_visibility.repost_of_following_users =
                        obj.value("type_visibility")
                                .toObject()
                                .value("repost_of_following_users")
                                .toBool(true);
                item.type_visibility.repost_of_unfollowing_users =
                        obj.value("type_visibility")
                                .toObject()
                                .value("repost_of_unfollowing_users")
                                .toBool(true);
                item.type_visibility.repost_of_mine = obj.value("type_visibility")
                                                              .toObject()
                                                              .value("repost_of_mine")
                                                              .toBool(true);
                item.type_visibility.repost_by_me =
                        obj.value("type_visibility").toObject().value("repost_by_me").toBool(true);
                item.type_visibility.subscribed_post = obj.value("type_visibility")
                                                               .toObject()
                                                               .value("subscribed_post")
                                                               .toBool(true);

                if (item.name.isEmpty()) {
                    // version 0.2.0以前との互換性のため
                    switch (item.component_type) {
                    case FeedComponentType::Timeline:
                        item.name = tr("Following");
                        break;
                    case FeedComponentType::Notification:
                        item.name = tr("Notification");
                        break;
                    case FeedComponentType::SearchPosts:
                        item.name = tr("Search posts");
                        break;
                    case FeedComponentType::SearchProfiles:
                        item.name = tr("Search users");
                        break;
                    default:
                        break;
                    }
                }

                if (AccountManager::getInstance()->indexAt(item.account_uuid) >= 0) {
                    if (linkRealtimeFeedRule(item)) {
                        linked = true;
                    }
                    beginInsertRows(QModelIndex(), rowCount(), rowCount());
                    m_columnList.append(item);
                    endInsertRows();
                } else {
                    skipped = true;
                }
            }
        }
        m_selectedPosition = 0;
        bool valid_index = validateIndex();
        if (skipped || linked || !valid_index) {
            save();
        }
    }
}

QHash<int, QByteArray> ColumnListModel::roleNames() const
{
    QHash<int, QByteArray> roles;

    roles[KeyRole] = "key";
    roles[AccountUuidRole] = "accountUuid";
    roles[ComponentTypeRole] = "componentType";
    roles[AutoLoadingRole] = "autoLoading";
    roles[LoadingIntervalRole] = "loadingInterval";
    roles[WidthRole] = "column_width";
    roles[ImageLayoutTypeRole] = "imageLayoutType";
    roles[NameRole] = "name";
    roles[ValueRole] = "value";
    roles[ValueListRole] = "valueList";

    roles[SelectedRole] = "selected";

    roles[VisibleLikeRole] = "visibleLike";
    roles[VisibleRepostRole] = "visibleRepost";
    roles[VisibleFollowRole] = "visibleFollow";
    roles[VisibleMentionRole] = "visibleMention";
    roles[VisibleReplyRole] = "visibleReply";
    roles[VisibleQuoteRole] = "visibleQuote";
    roles[VisibleLikeViaRepostRole] = "visibleLikeViaRepost";
    roles[VisibleRepostViaRepostRole] = "visibleRepostViaRepost";
    roles[VisibleReplyToUnfollowedUsersRole] = "visibleReplyToUnfollowedUsers";
    roles[VisibleRepostOfOwnRole] = "visibleRepostOfOwn";
    roles[VisibleRepostOfFollowingUsersRole] = "visibleRepostOfFollowingUsers";
    roles[VisibleRepostOfUnfollowingUsersRole] = "visibleRepostOfUnfollowingUsers";
    roles[VisibleRepostOfMineRole] = "visibleRepostOfMine";
    roles[VisibleRepostByMeRole] = "visibleRepostByMe";
    roles[VisibleSubscribedPostRole] = "visibleSubscribedPost";

    roles[AggregateReactionsRole] = "aggregateReactions";
    roles[RealtimeRole] = "realtime";
    roles[RuleIdRole] = "ruleId";

    return roles;
}

bool ColumnListModel::validateIndex()
{
    QList<int> values;
    for (const auto &item : std::as_const(m_columnList)) {
        if (!values.contains(item.position)) {
            values.append(item.position);
        }
    }
    bool valid = true;
    if (values.length() != m_columnList.length()) {
        valid = false;
    } else {
        for (int i = 0; i < values.length() - 1; i++) {
            for (int j = i + 1; j < values.length(); j++) {
                if (values[i] > values[j]) {
                    values.swapItemsAt(i, j);
                }
            }
        }
        for (int i = 0; i < values.length() - 1; i++) {
            if (values[i] + 1 != values[i + 1]) {
                valid = false;
                break;
            }
        }
    }
    if (!valid) {
        for (int i = 0; i < m_columnList.length(); i++) {
            m_columnList[i].position = i;
        }
        emit dataChanged(index(0), index(m_columnList.count() - 1));
        emit positionChanged();
    }
    return valid;
}
