#ifndef SCHEDULEDPOSTLISTMODEL_H
#define SCHEDULEDPOSTLISTMODEL_H

#include "atprotocol/accessatprotocol.h"
#include "atprotocol/lexicons.h"

#include <QAbstractListModel>
#include <QDateTime>

// Chronoskyで予約した投稿の一覧
class ScheduledPostListModel : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(bool running READ running WRITE setRunning NOTIFY runningChanged)
    // PENDING / EXECUTING / COMPLETED / FAILED / CANCELLED
    Q_PROPERTY(QString status READ status WRITE setStatus NOTIFY statusChanged)
    Q_PROPERTY(bool hasMore READ hasMore NOTIFY hasMoreChanged)

public:
    explicit ScheduledPostListModel(QObject *parent = nullptr);

    // 予約時刻の2分前を過ぎるとChronosky側で編集できなくなる
    static const int EDIT_DEADLINE_SECONDS = 2 * 60;
    static const int PAGE_SIZE = 20;

    enum ScheduledPostListModelRoles {
        ModelData = Qt::UserRole + 1,
        IdRole,
        TextRole,
        ScheduledAtRole, // 表示用のローカル時刻
        ScheduledAtDateTimeRole, // 編集用
        StatusRole,
        ErrorMsgRole,
        ImageThumbsRole,
        ImageCountRole,
        ThreadCountRole,
        LangsRole,
        EditableRole,
    };
    Q_ENUM(ScheduledPostListModelRoles)

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    Q_INVOKABLE QVariant item(int row, ScheduledPostListModelRoles role) const;
    Q_INVOKABLE int indexOf(const QString &id) const;

    AtProtocolInterface::AccountData account() const;
    Q_INVOKABLE void setAccount(const QString &uuid);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void getLatest();
    Q_INVOKABLE void getNext();
    // 本文が空、または予約日時が無効なときは、その項目を変更しない
    Q_INVOKABLE void update(const QString &id, const QString &text, const QDateTime &scheduled_at);
    Q_INVOKABLE void remove(const QString &id);

    static bool isEditable(const QString &status, const QString &scheduled_at,
                           const QDateTime &now);

    bool running() const;
    void setRunning(bool newRunning);
    QString status() const;
    void setStatus(const QString &newStatus);
    bool hasMore() const;

signals:
    void errorOccurred(const QString &code, const QString &message);
    void finished(bool success);
    void finishedUpdate(bool success);
    void finishedRemove(bool success);
    void runningChanged();
    void statusChanged();
    void hasMoreChanged();

protected:
    QHash<int, QByteArray> roleNames() const override;

private:
    void requestItems(int page);
    void setHasMore(bool newHasMore);
    QStringList
    imageThumbs(const AtProtocolType::AppChronoskyScheduleListItems::ScheduleItem &item) const;
    int imageCount(const AtProtocolType::AppChronoskyScheduleListItems::ScheduleItem &item) const;

    AtProtocolInterface::AccountData m_account;
    QList<AtProtocolType::AppChronoskyScheduleListItems::ScheduleItem> m_items;
    int m_page;
    bool m_hasMore;
    bool m_running;
    QString m_status;
};

#endif // SCHEDULEDPOSTLISTMODEL_H
