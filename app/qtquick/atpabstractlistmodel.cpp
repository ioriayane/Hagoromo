#include "atpabstractlistmodel.h"
#include "atprotocol/com/atproto/sync/comatprotosyncgetblob.h"
#include "atprotocol/app/bsky/feed/appbskyfeedgetpostthread.h"
#include "atprotocol/lexicons_func_unknown.h"
#include "extension/com/atproto/repo/comatprotorepogetrecordex.h"
#include "extension/com/atproto/repo/comatprotorepoputrecordex.h"
#include "operation/mochottoperator.h"
#include "operation/skybluroperator.h"
#include "content/mochottlongpost.h"
#include "operation/tokimekipolloperator.h"
#include "account/accountmanager.h"
#include "moderation/labelerprovider.h"
#include "moderation/labelprovider.h"
#include "common.h"
#include "operation/translator.h"
#include "extension/site/standard/sitestandardutil.h"

#include <QDesktopServices>
#include <QUrlQuery>

using namespace AtProtocolType;
using AtProtocolInterface::AppBskyFeedGetPostThread;
using AtProtocolInterface::ComAtprotoRepoGetRecordEx;
using AtProtocolInterface::ComAtprotoRepoPutRecordEx;
using AtProtocolInterface::ComAtprotoSyncGetBlob;

AtpAbstractListModel::AtpAbstractListModel(QObject *parent, bool use_translator, bool use_skyblur)
    : QAbstractListModel { parent },
      m_contentFilterRefreshCounter(0),
      m_useTranslator(use_translator),
      m_useSkyblur(use_skyblur),
      m_running(false),
      m_loadingInterval(5 * 60 * 1000),
      m_displayInterval(400),
      m_visibleContainingMutedWord(true),
      m_displayPinnedPost(false),
      m_enableNotificationsForReactionsOnReposts(
              false) // 設定を反映したときはデフォルトONだけど内部的にはデフォルトOFF（通知が飛ばない方が安全側という判断）
{
    connect(&m_timer, &QTimer::timeout, this, &AtpAbstractListModel::getLatest);
    if (m_useTranslator) {
        Translator *translator = Translator::getInstance();
        connect(translator, &Translator::finished, this,
                &AtpAbstractListModel::finishedTransration);
    }
    if (m_useTranslator) {
        auto skyblur = SkyblurOperator::getInstance();
        connect(skyblur, &SkyblurOperator::finished, this,
                &AtpAbstractListModel::finishedRestoreBluredText);
        connect(MochottOperator::getInstance(), &MochottOperator::stateChanged, this,
                &AtpAbstractListModel::changedLongPostState);
    }
    connect(&m_tokimekiPoll, &TokimekiPollOperator::finished, this,
            &AtpAbstractListModel::finishedTokimekiPoll);
}

AtpAbstractListModel::~AtpAbstractListModel()
{
    qDebug().noquote() << "~AtpAbstractListModel()" << this;

    if (m_useTranslator) {
        Translator *translator = Translator::getInstance();
        disconnect(translator, &Translator::finished, this,
                   &AtpAbstractListModel::finishedTransration);
    }
    if (m_useTranslator) {
        auto skyblur = SkyblurOperator::getInstance();
        disconnect(skyblur, &SkyblurOperator::finished, this,
                   &AtpAbstractListModel::finishedRestoreBluredText);
        disconnect(MochottOperator::getInstance(), &MochottOperator::stateChanged, this,
                   &AtpAbstractListModel::changedLongPostState);
    }
    disconnect(&m_tokimekiPoll, &TokimekiPollOperator::finished, this,
               &AtpAbstractListModel::finishedTokimekiPoll);
}

void AtpAbstractListModel::clear()
{
    if (!m_cidList.isEmpty()) {
        beginRemoveRows(QModelIndex(), 0, m_cidList.count() - 1);
        m_cidList.clear();
        endRemoveRows();
    }
    m_originalCidList.clear();
    // m_translations.clear();
    m_mutedPosts.clear();
    m_cursor.clear();
    m_currentPinnedPost.clear();
    m_pinnedUriCid.clear();
    m_pinnedPost.clear();
}

AtProtocolInterface::AccountData AtpAbstractListModel::account() const
{
    return AccountManager::getInstance()->getAccount(m_account.uuid);
}

void AtpAbstractListModel::setAccount(const QString &uuid)
{
    m_account.uuid = uuid;
}

QString AtpAbstractListModel::getSkyblurPostUri(const QString &cid) const
{
    Q_UNUSED(cid)
    return QString();
}

bool AtpAbstractListModel::getLongPostSource(const QString &cid,
                                             AtProtocolType::AppBskyFeedPost::Main &record,
                                             QString &author_did) const
{
    Q_UNUSED(cid)
    Q_UNUSED(record)
    Q_UNUSED(author_did)
    return false;
}

QList<int> AtpAbstractListModel::indexsOf(const QString &cid) const
{
    int i = -1;
    QList<int> rows;
    while ((i = m_cidList.indexOf(cid, i + 1)) >= 0) {
        rows.append(i);
    }
    return rows;
}

QString AtpAbstractListModel::getTranslation(const QString &cid) const
{
    Translator *translator = Translator::getInstance();
    return translator->getTranslation(cid);
}

void AtpAbstractListModel::translate(const QString &cid)
{
    // indexで指定しないと同じcidが複数含まれる場合に正しく対応できない
    // indexにすると処理を始めてから追加の読み込みがあるとズレる

    QString record_text = getRecordText(cid);
    if (record_text.isEmpty())
        return;
    const auto rows = indexsOf(cid);
    if (rows.isEmpty())
        return;

    Translator *translator = Translator::getInstance();
    if (!translator->validSettings() || !m_useTranslator) {
        // 設定画無いときはGoogle翻訳へ飛ばす
        QUrl url("https://translate.google.com/");
        QUrlQuery query;
        query.addQueryItem("sl", "auto");
        if (!translator->targetLanguage().isEmpty()) {
            query.addQueryItem("tl", translator->targetLanguageBcp47().toLower());
        }
        query.addQueryItem("text", record_text);
        url.setQuery(query);
        QDesktopServices::openUrl(url);
    } else {
        translator->translate(cid, record_text);
        for (const auto row : rows) {
            emit dataChanged(index(row), index(row));
        }
    }
}

void AtpAbstractListModel::restoreBluredText(const QString &cid)
{
    if (!m_useTranslator)
        return;

    const auto rows = indexsOf(cid);
    for (const auto row : rows) {
        if (runningSkyblurPostText(row))
            return;
    }
    for (const auto row : rows) {
        setRunningSkyblurPostText(row, true);
    }

    auto skyblur = SkyblurOperator::getInstance();
    skyblur->setAccount(m_account.uuid);
    skyblur->restoreBluredText(cid, getSkyblurPostUri(cid));
}

void AtpAbstractListModel::getLongPostArticle(const QString &cid)
{
    if (!m_useTranslator)
        return;

    AppBskyFeedPost::Main record;
    QString author_did;
    if (!getLongPostSource(cid, record, author_did))
        return;
    MochottOperator::getInstance()->getArticle(
            cid, MochottLongPost::parseReference(record, author_did), record, author_did);
}

void AtpAbstractListModel::voteToPoll(const QString &post_cid, const QString &poll_uri,
                                      const QString &poll_cid, const QString &option_index)
{
    // m_tokimekiPoll
    qDebug() << "voteToPoll" << post_cid << poll_uri << poll_cid << option_index;
    const auto rows = indexsOf(post_cid);
    for (const auto row : rows) {
        if (runningVoteToPoll(row))
            return;
    }
    for (const auto row : rows) {
        setRunningVoteToPoll(row, true);
    }
    m_tokimekiPoll.setAccount(account().uuid);
    m_tokimekiPoll.vote(post_cid, poll_uri, option_index);
}

void AtpAbstractListModel::finishedTransration(const QString &cid, const QString text)
{
    qDebug().noquote() << "finishedTransration" << this << cid << text;
    const auto rows = indexsOf(cid);
    for (const auto row : rows) {
        emit dataChanged(index(row), index(row));
    }
}

void AtpAbstractListModel::finishedRestoreBluredText(bool success, const QString &cid,
                                                     const QString text)
{
    qDebug().noquote() << "finishedRestoreBluredText" << this << success << cid << text;

    if (!success) {
        emit errorOccurred("", text);
    }

    const auto rows = indexsOf(cid);
    for (const auto row : rows) {
        setRunningSkyblurPostText(row, false);
        if (row >= 0 && success) {
            emit dataChanged(index(row), index(row));
        }
    }
}

void AtpAbstractListModel::changedLongPostState(const QString &cid)
{
    const auto rows = indexsOf(cid);
    for (const auto row : rows) {
        emit dataChanged(index(row), index(row));
    }
}

void AtpAbstractListModel::finishedTokimekiPoll(bool success, const QString &cid,
                                                TokimekiPollOperator::FunctionType type)
{
    qDebug().noquote() << "finishedTokimekiPoll" << this << success << cid;
    const auto rows = indexsOf(cid);
    if (type == TokimekiPollOperator::FunctionType::Vote) {
        for (const auto row : rows) {
            setRunningVoteToPoll(row, false);
        }
    }
    if (success) {
        for (const auto row : rows) {
            if (row >= 0) {
                emit dataChanged(index(row), index(row));
            }
        }
    }
    if (type == TokimekiPollOperator::FunctionType::GetPoll) {
        QTimer::singleShot(0, this, &AtpAbstractListModel::getTokimekiPoll);
    }
}

void AtpAbstractListModel::reflectVisibility()
{
    int prev_row = -1;
    for (const auto &cid : std::as_const(m_originalCidList)) {
        if (checkVisibility(cid)) {
            // 表示させる
            if (m_cidList.contains(cid)) {
                prev_row = m_cidList.indexOf(cid);
            } else {
                if (aggregateQueuedPosts(cid, true)) {
                    prev_row++;
                    beginInsertRows(QModelIndex(), prev_row, prev_row);
                    m_cidList.insert(prev_row, cid);
                    endInsertRows();
                }
            }
        } else {
            // 消す
            if (m_cidList.contains(cid)) {
                int r = m_cidList.indexOf(cid);
                beginRemoveRows(QModelIndex(), r, r);
                m_cidList.removeAt(r);
                endRemoveRows();
                prev_row = r - 1;
            }
        }
    }
}

bool AtpAbstractListModel::running() const
{
    return m_running;
}

void AtpAbstractListModel::setRunning(bool newRunning)
{
    if (m_running == newRunning)
        return;
    m_running = newRunning;
    emit runningChanged();
}

void AtpAbstractListModel::displayQueuedPosts()
{
    int interval = m_displayInterval;
    bool batch_mode = (m_originalCidList.isEmpty() || interval == 0);
    int top_index = hasPinnedPost() ? 1 : 0;

    while (!m_cuePost.isEmpty()) {
        const PostCueItem &post = m_cuePost.front();
        bool visible = checkVisibility(post.cid);
        if (!visible)
            interval = 0;

        if (m_originalCidList.contains(post.cid)) {
            if (post.reason_type == AppBskyFeedDefs::FeedViewPostReasonType::reason_ReasonRepost
                && (QDateTime::fromString(post.indexed_at, Qt::ISODateWithMs)
                    > post.reference_time)) {
                // repostのときはいったん消す（上に持っていく）
                int r;
                if (visible) {
                    r = m_cidList.indexOf(post.cid);
                    if (r > top_index) {
                        beginMoveRows(QModelIndex(), r, r, QModelIndex(), top_index);
                        m_cidList.move(r, top_index);
                        endMoveRows();
                    }
                }
                r = m_originalCidList.indexOf(post.cid);
                if (r > top_index) {
                    m_originalCidList.move(r, top_index);
                }
            } else {
                // リストは更新しないでデータのみ入れ替える
                // 更新をUIに通知
                // （取得できた範囲でしか更新できないのだけど・・・）
                interval = 0;
                int r = m_cidList.indexOf(post.cid);
                if (r >= 0) {
                    do {
                        if (visible) {
                            emit dataChanged(index(r), index(r));
                        } else {
                            beginRemoveRows(QModelIndex(), r, r);
                            m_cidList.removeAt(r);
                            endRemoveRows();
                        }
                        r = m_cidList.indexOf(post.cid, ++r);
                    } while (r >= 0);
                } else {
                    int r = searchInsertPosition(post.cid);
                    if (visible && r >= 0) {
                        // 復活させる
                        beginInsertRows(QModelIndex(), r, r);
                        m_cidList.insert(r, post.cid);
                        endInsertRows();
                    }
                }
            }
        } else {
            if (visible) {
                beginInsertRows(QModelIndex(), top_index, top_index);
                m_cidList.insert(top_index, post.cid);
                endInsertRows();
            }
            m_originalCidList.insert(top_index, post.cid);
        }

        m_cuePost.pop_front();

        if (!batch_mode)
            break;
    }

    if (!m_cuePost.isEmpty()) {
        QTimer::singleShot(interval, this, &AtpAbstractListModel::displayQueuedPosts);
    } else {
        finishedDisplayingQueuedPosts();
    }
}

void AtpAbstractListModel::displayQueuedPostsNext()
{
    while (!m_cuePost.isEmpty()) {
        const PostCueItem &post = m_cuePost.back();
        bool visible = checkVisibility(post.cid);

        if (m_originalCidList.contains(post.cid)) {
            if (post.reason_type == AppBskyFeedDefs::FeedViewPostReasonType::reason_ReasonRepost) {
                // 通常、repostのときはいったん消して上へ移動だけど
                // 続きの読み込みの時は下へ入れることになるので無視
            } else {
                // リストは更新しないでデータのみ入れ替える
                // 更新をUIに通知
                // （取得できた範囲でしか更新できないのだけど・・・）
                int r = m_cidList.indexOf(post.cid);
                if (r >= 0) {
                    if (visible) {
                        emit dataChanged(index(r), index(r));
                    } else {
                        beginRemoveRows(QModelIndex(), r, r);
                        m_cidList.removeAt(r);
                        endRemoveRows();
                    }
                } else {
                    int r = searchInsertPosition(post.cid);
                    if (visible && r >= 0) {
                        // 復活させる
                        beginInsertRows(QModelIndex(), r, r);
                        m_cidList.insert(r, post.cid);
                        endInsertRows();
                    }
                }
            }
        } else {
            if (visible) {
                beginInsertRows(QModelIndex(), m_cidList.count(), m_cidList.count());
                m_cidList.append(post.cid);
                endInsertRows();
            }
            m_originalCidList.append(post.cid);
        }

        m_cuePost.pop_back();
    }

    finishedDisplayingQueuedPosts();
}

int AtpAbstractListModel::searchInsertPosition(const QString &cid)
{
    int basis_pos = m_originalCidList.indexOf(cid);
    if (basis_pos < 0)
        return -1;
    if (basis_pos == 0)
        return 0;
    for (int i = basis_pos - 1; i >= 0; i--) {
        int pos = m_cidList.indexOf(m_originalCidList.at(i));
        if (pos >= 0)
            return pos + 1;
    }
    return -1;
}

void AtpAbstractListModel::updateContentFilterLabels(std::function<void()> callback)
{
    LabelerProvider *provider = LabelerProvider::getInstance();
    LabelerConnector *connector = new LabelerConnector(this);

    connect(connector, &LabelerConnector::finished, this, [=](bool success) {
        if (success) { }
        callback();
        connector->deleteLater();
    });
    provider->setAccount(account());
    provider->update(account(), connector, LabelerProvider::RefleshAuto);
}

ConfigurableLabelStatus AtpAbstractListModel::getContentFilterStatus(
        const QList<AtProtocolType::ComAtprotoLabelDefs::Label> &labels, const bool for_media) const
{
    for (const auto &label : labels) {
        ConfigurableLabelStatus status = visibilityBylabeler(label.val, for_media, label.src);
        if (status != ConfigurableLabelStatus::Show) {
            return status;
        }
    }
    return ConfigurableLabelStatus::Show;
}

bool AtpAbstractListModel::getContentFilterMatched(
        const QList<AtProtocolType::ComAtprotoLabelDefs::Label> &labels, const bool for_media) const
{
    return (getContentFilterStatus(labels, for_media) != ConfigurableLabelStatus::Show);
}

QString AtpAbstractListModel::getContentFilterMessage(
        const QList<AtProtocolType::ComAtprotoLabelDefs::Label> &labels, const bool for_media) const
{
    QString message;
    for (const auto &label : labels) {
        message = contentFilterMessage(label.val, for_media, label.src);
        if (!message.isEmpty()) {
            break;
        }
    }
    return message;
}

bool AtpAbstractListModel::getQuoteFilterMatched(
        const AtProtocolType::AppBskyFeedDefs::PostView &post) const
{
    if (post.embed_AppBskyEmbedRecord_View.record_type
        == AppBskyEmbedRecord::ViewRecordType::record_ViewRecord) {
        if (post.embed_AppBskyEmbedRecord_View.record_ViewRecord.author.viewer.muted)
            return true;

        if (post.embed_AppBskyEmbedRecord_View.record_ViewRecord.author.did != account().did) {
            // 引用されているポストが他人のポストのみ判断する（自分のものの場合は隠さない）
            if (getContentFilterStatus(post.embed_AppBskyEmbedRecord_View.record_ViewRecord.labels,
                                       false)
                == ConfigurableLabelStatus::Warning)
                return true;
            if (getContentFilterStatus(post.embed_AppBskyEmbedRecord_View.record_ViewRecord.labels,
                                       true)
                == ConfigurableLabelStatus::Warning)
                return true;
        }
    }
    if (!post.embed_AppBskyEmbedRecordWithMedia_View.record.isNull()
        && post.embed_AppBskyEmbedRecordWithMedia_View.record->record_type
                == AppBskyEmbedRecord::ViewRecordType::record_ViewRecord) {
        if (post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord.author.viewer
                    .muted)
            return true;
        if (post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord.author.did
            != account().did) {
            // 引用されているポストが他人のポストのみ判断する（自分のものの場合は隠さない）
            if (getContentFilterStatus(post.embed_AppBskyEmbedRecordWithMedia_View.record
                                               ->record_ViewRecord.labels,
                                       false)
                == ConfigurableLabelStatus::Warning)
                return true;
            if (getContentFilterStatus(post.embed_AppBskyEmbedRecordWithMedia_View.record
                                               ->record_ViewRecord.labels,
                                       true)
                == ConfigurableLabelStatus::Warning)
                return true;
        }
    }

    return false;
}

QStringList
AtpAbstractListModel::getLabels(const QList<AtProtocolType::ComAtprotoLabelDefs::Label> &labels,
                                bool exclude_no_unauth) const
{
    LabelProvider *provider = LabelProvider::getInstance();
    LabelData label_data;
    QStringList ret;
    for (const auto &label : labels) {
        if (exclude_no_unauth && label.val == "!no-unauthenticated")
            continue;
        label_data = provider->getLabel(label.src, label.val);
        ret.append(label_data.name);
    }
    return ret;
}

QStringList
AtpAbstractListModel::getLabelIcons(const QList<AtProtocolType::ComAtprotoLabelDefs::Label> &labels,
                                    bool exclude_no_unauth) const
{
    LabelProvider *provider = LabelProvider::getInstance();
    LabelData label_data;
    QStringList ret;
    for (const auto &label : labels) {
        if (exclude_no_unauth && label.val == "!no-unauthenticated")
            continue;
        label_data = provider->getLabel(label.src, label.val);
        ret.append(label_data.avatar);
    }
    return ret;
}

QStringList AtpAbstractListModel::getLaunguages(const QVariant &record) const
{
    return LexiconsTypeUnknown::fromQVariant<AppBskyFeedPost::Main>(record).langs;
}

QString AtpAbstractListModel::getVia(const QVariant &record) const
{
    AppBskyFeedPost::Main post = LexiconsTypeUnknown::fromQVariant<AppBskyFeedPost::Main>(record);
    if (!post.space_aoisora_post_via.isEmpty()) {
        return post.space_aoisora_post_via;
    } else {
        return post.via;
    }
}

QVariant AtpAbstractListModel::getLongPostItem(const QString &cid, const QVariant &record,
                                               const QString &author_did,
                                               const QString &author_handle,
                                               const AtpAbstractListModel::LongPostRoles role) const
{
    const auto post = LexiconsTypeUnknown::fromQVariant<AppBskyFeedPost::Main>(record);
    const auto reference = MochottLongPost::parseReference(post, author_did);
    const bool has_long_post = reference.isValid();
    const auto mochott = MochottOperator::getInstance();

    if (role == HasLongPostRole) {
        return has_long_post;
    } else if (!has_long_post) {
        if (role == LongPostRunningRole || role == LongPostFailedRole
            || role == LongPostEditedRole) {
            return false;
        } else if (role == LongPostImagesRole || role == LongPostImagesAltRole
                   || role == LongPostImagesRatioRole) {
            return QStringList();
        }
        return QString();
    } else if (role == LongPostRunningRole) {
        return mochott->running(cid);
    } else if (role == LongPostFailedRole) {
        return mochott->failed(cid);
    } else if (role == LongPostArticleUrlRole) {
        const auto opening = MochottLongPost::parseOpening(post, reference.rkey);
        return opening.article_url.isEmpty()
                ? MochottLongPost::makeArticleUrl(author_handle, reference.rkey)
                : opening.article_url;
    }

    const auto article = mochott->article(cid);
    if (role == LongPostTextRole) {
        return article.text;
    } else if (role == LongPostEditedRole) {
        return article.edited;
    } else if (role == LongPostImagesRole) {
        return article.images;
    } else if (role == LongPostImagesAltRole) {
        return article.images_alt;
    } else if (role == LongPostImagesRatioRole) {
        return article.images_ratio;
    }
    return QVariant();
}

QString AtpAbstractListModel::getLongPostRecordText(const QVariant &record,
                                                    const QString &author_did) const
{
    const auto post = LexiconsTypeUnknown::fromQVariant<AppBskyFeedPost::Main>(record);
    const auto reference = MochottLongPost::parseReference(post, author_did);
    if (!reference.isValid())
        return LexiconsTypeUnknown::copyRecordText(record);
    const auto opening = MochottLongPost::parseOpening(post, reference.rkey);
    return LexiconsTypeUnknown::applyFacetsTo(opening.text, opening.facets);
}

QString AtpAbstractListModel::getLongPostRecordTextPlain(const QString &cid, const QVariant &record,
                                                         const QString &author_did) const
{
    const auto post = LexiconsTypeUnknown::fromQVariant<AppBskyFeedPost::Main>(record);
    const auto reference = MochottLongPost::parseReference(post, author_did);
    if (!reference.isValid())
        return post.text;
    const auto article = MochottOperator::getInstance()->article(cid);
    return article.valid ? article.text_plain
                         : MochottLongPost::parseOpening(post, reference.rkey).text;
}

QVariant AtpAbstractListModel::getQuoteItem(const AtProtocolType::AppBskyFeedDefs::PostView &post,
                                            const QuoteRecordRoles role) const
{
    bool has_record =
            (post.embed_type == AppBskyFeedDefs::PostViewEmbedType::embed_AppBskyEmbedRecord_View);
    bool has_with_image = !post.embed_AppBskyEmbedRecordWithMedia_View.record.isNull();

    if (role == HasQuoteRecordRole) {
        if (has_record)
            return post.embed_type
                    == AppBskyFeedDefs::PostViewEmbedType::embed_AppBskyEmbedRecord_View
                    && post.embed_AppBskyEmbedRecord_View.record_type
                    == AppBskyEmbedRecord::ViewRecordType::record_ViewRecord;
        else if (has_with_image)
            return post.embed_type
                    == AppBskyFeedDefs::PostViewEmbedType::embed_AppBskyEmbedRecordWithMedia_View
                    && post.embed_AppBskyEmbedRecordWithMedia_View.record->record_type
                    == AppBskyEmbedRecord::ViewRecordType::record_ViewRecord;
        else
            return false;
    } else if (role == QuoteRecordIsMineRole) {
        if (has_record) {
            if (post.embed_AppBskyEmbedRecord_View.record_type
                == AppBskyEmbedRecord::ViewRecordType::record_ViewDetached) {
                // デタッチされている場合はauthorがないので。
                return post.embed_AppBskyEmbedRecord_View.record_ViewDetached.uri.contains(
                        account().did);
            } else {
                return (post.embed_AppBskyEmbedRecord_View.record_ViewRecord.author.did
                        == account().did);
            }
        } else if (has_with_image) {
            if (post.embed_AppBskyEmbedRecordWithMedia_View.record->record_type
                == AppBskyEmbedRecord::ViewRecordType::record_ViewDetached) {
                // デタッチされている場合はauthorがないので。
                return post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewDetached.uri
                        .contains(account().did);
            } else {
                return (post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord.author
                                .did
                        == account().did);
            }
        } else {
            return false;
        }
    } else if (role == QuoteRecordCidRole) {
        if (has_record)
            return post.embed_AppBskyEmbedRecord_View.record_ViewRecord.cid;
        else if (has_with_image)
            return post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord.cid;
        else
            return QString();
    } else if (role == QuoteRecordUriRole) {
        if (has_record) {
            if (post.embed_AppBskyEmbedRecord_View.record_type
                == AppBskyEmbedRecord::ViewRecordType::record_ViewDetached) {
                return post.embed_AppBskyEmbedRecord_View.record_ViewDetached.uri;
            } else {

                return post.embed_AppBskyEmbedRecord_View.record_ViewRecord.uri;
            }
        } else if (has_with_image) {
            if (post.embed_AppBskyEmbedRecordWithMedia_View.record->record_type
                == AppBskyEmbedRecord::ViewRecordType::record_ViewDetached) {
                return post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewDetached.uri;
            } else {
                return post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord.uri;
            }
        } else {
            return QString();
        }
    } else if (role == QuoteRecordDisplayNameRole) {
        if (has_record)
            return post.embed_AppBskyEmbedRecord_View.record_ViewRecord.author.displayName;
        else if (has_with_image)
            return post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord.author
                    .displayName;
        else
            return QString();
    } else if (role == QuoteRecordHandleRole) {
        if (has_record)
            return post.embed_AppBskyEmbedRecord_View.record_ViewRecord.author.handle;
        else if (has_with_image)
            return post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord.author
                    .handle;
        else
            return QString();
    } else if (role == QuoteRecordAvatarRole) {
        if (has_record)
            return post.embed_AppBskyEmbedRecord_View.record_ViewRecord.author.avatar;
        else if (has_with_image)
            return post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord.author
                    .avatar;
        else
            return QString();
    } else if (role == QuoteRecordRecordTextRole) {
        if (has_record)
            return LexiconsTypeUnknown::copyRecordText(
                    post.embed_AppBskyEmbedRecord_View.record_ViewRecord.value);
        else if (has_with_image)
            return LexiconsTypeUnknown::copyRecordText(
                    post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord.value);
        else
            return QString();
    } else if (role == QuoteRecordIndexedAtRole) {
        if (has_record)
            return LexiconsTypeUnknown::formatDateTime(
                    post.embed_AppBskyEmbedRecord_View.record_ViewRecord.indexedAt);
        else if (has_with_image)
            return LexiconsTypeUnknown::formatDateTime(
                    post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord
                            .indexedAt);
        else
            return QString();
    } else if (role == QuoteRecordIsEditedRole) {
        if (has_record)
            return !post.embed_AppBskyEmbedRecord_View.record_ViewRecord.editedAt.isEmpty();
        else if (has_with_image)
            return !post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord.editedAt
                            .isEmpty();
        else
            return false;
    } else if (role == QuoteRecordEmbedImagesRole) {
        // unionの配列で読み込んでない
        if (has_record)
            return LexiconsTypeUnknown::copyImagesFromRecord(
                    post.embed_AppBskyEmbedRecord_View.record_ViewRecord,
                    LexiconsTypeUnknown::CopyImageType::Thumb);
        else if (has_with_image)
            return LexiconsTypeUnknown::copyImagesFromRecord(
                    post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord,
                    LexiconsTypeUnknown::CopyImageType::Thumb);
        else
            return QStringList();
    } else if (role == QuoteRecordEmbedImagesFullRole) {
        // unionの配列で読み込んでない
        if (has_record)
            return LexiconsTypeUnknown::copyImagesFromRecord(
                    post.embed_AppBskyEmbedRecord_View.record_ViewRecord,
                    LexiconsTypeUnknown::CopyImageType::FullSize);
        else if (has_with_image)
            return LexiconsTypeUnknown::copyImagesFromRecord(
                    post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord,
                    LexiconsTypeUnknown::CopyImageType::FullSize);
        else
            return QStringList();
    } else if (role == QuoteRecordEmbedImagesAltRole) {
        if (has_record)
            return LexiconsTypeUnknown::copyImagesFromRecord(
                    post.embed_AppBskyEmbedRecord_View.record_ViewRecord,
                    LexiconsTypeUnknown::CopyImageType::Alt);
        else if (has_with_image)
            return LexiconsTypeUnknown::copyImagesFromRecord(
                    post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord,
                    LexiconsTypeUnknown::CopyImageType::Alt);
        else
            return QStringList();
    } else if (role == QuoteRecordDetatchedRole) {
        if (has_record) {
            return (post.embed_AppBskyEmbedRecord_View.record_type
                    == AppBskyEmbedRecord::ViewRecordType::record_ViewDetached);
        } else if (has_with_image) {
            return (post.embed_AppBskyEmbedRecordWithMedia_View.record->record_type
                    == AppBskyEmbedRecord::ViewRecordType::record_ViewDetached);
        }
        return false;
    } else if (role == QuoteRecordBlockedRole) {
        // 引用しているポストがブロックしているユーザーのモノか
        // 付与されているラベルがHide設定の場合block表示をする
        if (has_record) {
            if (post.embed_AppBskyEmbedRecord_View.record_type
                        == AppBskyEmbedRecord::ViewRecordType::record_ViewBlocked
                || post.embed_AppBskyEmbedRecord_View.record_type
                        == AppBskyEmbedRecord::ViewRecordType::record_ViewDetached)
                return true;

            if (post.embed_AppBskyEmbedRecord_View.record_ViewRecord.author.did != account().did) {
                // 引用されているポストが他人のポストのみ判断する（自分のものの場合は隠さない）
                if (getContentFilterStatus(
                            post.embed_AppBskyEmbedRecord_View.record_ViewRecord.labels, false)
                    == ConfigurableLabelStatus::Hide)
                    return true;
                if (getContentFilterStatus(
                            post.embed_AppBskyEmbedRecord_View.record_ViewRecord.labels, true)
                    == ConfigurableLabelStatus::Hide)
                    return true;
            }
        } else if (has_with_image) {
            if (post.embed_AppBskyEmbedRecordWithMedia_View.record->record_type
                        == AppBskyEmbedRecord::ViewRecordType::record_ViewBlocked
                || post.embed_AppBskyEmbedRecordWithMedia_View.record->record_type
                        == AppBskyEmbedRecord::ViewRecordType::record_ViewDetached)
                return true;
            if (post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord.author.did
                != account().did) {
                // 引用されているポストが他人のポストのみ判断する（自分のものの場合は隠さない）
                if (getContentFilterStatus(post.embed_AppBskyEmbedRecordWithMedia_View.record
                                                   ->record_ViewRecord.labels,
                                           false)
                    == ConfigurableLabelStatus::Hide)
                    return true;
                if (getContentFilterStatus(post.embed_AppBskyEmbedRecordWithMedia_View.record
                                                   ->record_ViewRecord.labels,
                                           true)
                    == ConfigurableLabelStatus::Hide)
                    return true;
            }
        }
        return false;
    } else if (role == QuoteRecordBlockedStatusRole) {
        if (has_record) {
            if (post.embed_AppBskyEmbedRecord_View.record_type
                == AppBskyEmbedRecord::ViewRecordType::record_ViewBlocked)
                return tr("Blocked");
            else if (post.embed_AppBskyEmbedRecord_View.record_type
                     == AppBskyEmbedRecord::ViewRecordType::record_ViewDetached)
                return tr("Detached by author");
        } else if (has_with_image) {
            if (post.embed_AppBskyEmbedRecordWithMedia_View.record->record_type
                == AppBskyEmbedRecord::ViewRecordType::record_ViewBlocked)
                return tr("Blocked");
            else if (post.embed_AppBskyEmbedRecordWithMedia_View.record->record_type
                     == AppBskyEmbedRecord::ViewRecordType::record_ViewDetached)
                return tr("Detached by author");
        }
        return QString();

    } else if (role == QuoteRecordHasVideoRole) {
        if (has_record) {
            return !post.embed_AppBskyEmbedRecord_View.record_ViewRecord
                            .embeds_AppBskyEmbedVideo_View.isEmpty();
        } else if (has_with_image) {
            if (post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord
                        .embeds_AppBskyEmbedRecordWithMedia_View.isEmpty()) {
                return !post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord
                                .embeds_AppBskyEmbedVideo_View.isEmpty();
            } else {
                return post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord
                               .embeds_AppBskyEmbedRecordWithMedia_View.first()
                               .media_type
                        == AppBskyEmbedRecordWithMedia::ViewMediaType::media_AppBskyEmbedVideo_View;
            }
        } else {
            return false;
        }
    } else if (role == QuoteRecordVideoPlaylistRole) {
        if (has_record
            && !post.embed_AppBskyEmbedRecord_View.record_ViewRecord.embeds_AppBskyEmbedVideo_View
                        .isEmpty()) {
            return post.embed_AppBskyEmbedRecord_View.record_ViewRecord
                    .embeds_AppBskyEmbedVideo_View.first()
                    .playlist;
        } else if (has_with_image) {
            if (!post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord
                         .embeds_AppBskyEmbedVideo_View.isEmpty()) {
                return post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord
                        .embeds_AppBskyEmbedVideo_View.first()
                        .playlist;
            } else if (!post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord
                                .embeds_AppBskyEmbedRecordWithMedia_View.isEmpty()) {
                return post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord
                        .embeds_AppBskyEmbedRecordWithMedia_View.first()
                        .media_AppBskyEmbedVideo_View.playlist;
            } else {
                return QString();
            }
        } else {
            return QString();
        }
    } else if (role == QuoteRecordVideoThumbRole) {
        if (has_record
            && !post.embed_AppBskyEmbedRecord_View.record_ViewRecord.embeds_AppBskyEmbedVideo_View
                        .isEmpty()) {
            return AtProtocolType::LexiconsTypeUnknown::convertVideoThumb(
                    post.embed_AppBskyEmbedRecord_View.record_ViewRecord
                            .embeds_AppBskyEmbedVideo_View.first()
                            .thumbnail);
        } else if (has_with_image) {
            if (!post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord
                         .embeds_AppBskyEmbedVideo_View.isEmpty()) {
                return post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord
                        .embeds_AppBskyEmbedVideo_View.first()
                        .thumbnail;
            } else if (!post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord
                                .embeds_AppBskyEmbedRecordWithMedia_View.isEmpty()) {
                return post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord
                        .embeds_AppBskyEmbedRecordWithMedia_View.first()
                        .media_AppBskyEmbedVideo_View.thumbnail;
            } else {
                return QString();
            }
        } else {
            return QString();
        }
    } else if (role == QuoteRecordVideoAltRole) {
        if (has_record
            && !post.embed_AppBskyEmbedRecord_View.record_ViewRecord.embeds_AppBskyEmbedVideo_View
                        .isEmpty()) {
            return post.embed_AppBskyEmbedRecord_View.record_ViewRecord
                    .embeds_AppBskyEmbedVideo_View.first()
                    .alt;
        } else if (has_with_image) {
            if (!post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord
                         .embeds_AppBskyEmbedVideo_View.isEmpty()) {
                return post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord
                        .embeds_AppBskyEmbedVideo_View.first()
                        .alt;
            } else if (!post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord
                                .embeds_AppBskyEmbedRecordWithMedia_View.isEmpty()) {
                return post.embed_AppBskyEmbedRecordWithMedia_View.record->record_ViewRecord
                        .embeds_AppBskyEmbedRecordWithMedia_View.first()
                        .media_AppBskyEmbedVideo_View.alt;
            } else {
                return QString();
            }
        } else {
            return QString();
        }
    }

    return QVariant();
}

QVariant
AtpAbstractListModel::getEmbedVideoItem(const AtProtocolType::AppBskyFeedDefs::PostView &post,
                                        const EmbedVideoRoles role) const
{
    if (role == HasVideoRole) {
        return (post.embed_type == AppBskyFeedDefs::PostViewEmbedType::embed_AppBskyEmbedVideo_View)
                || (post.embed_type
                            == AppBskyFeedDefs::PostViewEmbedType::
                                    embed_AppBskyEmbedRecordWithMedia_View
                    && post.embed_AppBskyEmbedRecordWithMedia_View.media_type
                            == AppBskyEmbedRecordWithMedia::ViewMediaType::
                                    media_AppBskyEmbedVideo_View);
    } else if (role == VideoPlaylistRole) {
        return LexiconsTypeUnknown::copyVideoFromPostView(
                post, LexiconsTypeUnknown::CopyImageType::FullSize);
    } else if (role == VideoThumbRole) {
        return LexiconsTypeUnknown::copyVideoFromPostView(
                post, LexiconsTypeUnknown::CopyImageType::Thumb);
    } else if (role == VideoAltRole) {
        return LexiconsTypeUnknown::copyVideoFromPostView(post,
                                                          LexiconsTypeUnknown::CopyImageType::Alt);
    }
    return QVariant();
}

QVariant
AtpAbstractListModel::getExternalLinkItem(const AtProtocolType::AppBskyFeedDefs::PostView &post,
                                          const ExternalLinkRoles role) const
{
    bool is_external =
            post.embed_type == AppBskyFeedDefs::PostViewEmbedType::embed_AppBskyEmbedExternal_View;
    bool with_image = post.embed_AppBskyEmbedRecordWithMedia_View.media_type
            == AppBskyEmbedRecordWithMedia::ViewMediaType::media_AppBskyEmbedExternal_View;

    if (role == HasExternalLinkRole) {
        if (is_external) {
            return true;
        } else if (with_image) {
            return true;
        } else {
            return false;
        }
    } else if (role == ExternalLinkUriRole) {
        if (is_external) {
            return post.embed_AppBskyEmbedExternal_View.external.uri;
        } else if (with_image) {
            return post.embed_AppBskyEmbedRecordWithMedia_View.media_AppBskyEmbedExternal_View
                    .external.uri;
        } else {
            return QString();
        }
    } else if (role == ExternalLinkTitleRole) {
        if (is_external) {
            return post.embed_AppBskyEmbedExternal_View.external.title;
        } else if (with_image) {
            return post.embed_AppBskyEmbedRecordWithMedia_View.media_AppBskyEmbedExternal_View
                    .external.title;
        } else {
            return QString();
        }
    } else if (role == ExternalLinkDescriptionRole) {
        QString description;
        if (is_external) {
            description = post.embed_AppBskyEmbedExternal_View.external.description;
        } else if (with_image) {
            description = post.embed_AppBskyEmbedRecordWithMedia_View
                                  .media_AppBskyEmbedExternal_View.external.description;
        }
        return Common::truncateTo3lines(description);
    } else if (role == ExternalLinkThumbRole) {
        if (is_external) {
            return post.embed_AppBskyEmbedExternal_View.external.thumb;
        } else if (with_image) {
            return post.embed_AppBskyEmbedRecordWithMedia_View.media_AppBskyEmbedExternal_View
                    .external.thumb;
        } else {
            return QString();
        }
    } else if (role == ExternalLinkStandardDocumentUriRole) {
        // AppViewのビューにあればそれを使い、なければポストのレコードを確認する
        QString uri;
        if (is_external) {
            uri = SiteStandardUtil::findDocumentUri(
                    post.embed_AppBskyEmbedExternal_View.external.associatedRefs);
        } else if (with_image) {
            uri = SiteStandardUtil::findDocumentUri(
                    post.embed_AppBskyEmbedRecordWithMedia_View.media_AppBskyEmbedExternal_View
                            .external.associatedRefs);
        } else {
            return QString();
        }
        if (uri.isEmpty()) {
            const AppBskyFeedPost::Main record =
                    LexiconsTypeUnknown::fromQVariant<AppBskyFeedPost::Main>(post.record);
            if (record.embed_type
                == AppBskyFeedPost::MainEmbedType::embed_AppBskyEmbedExternal_Main) {
                uri = SiteStandardUtil::findDocumentUri(
                        record.embed_AppBskyEmbedExternal_Main.external.associatedRefs);
            } else if (record.embed_type
                               == AppBskyFeedPost::MainEmbedType::
                                       embed_AppBskyEmbedRecordWithMedia_Main
                       && record.embed_AppBskyEmbedRecordWithMedia_Main.media_type
                               == AppBskyEmbedRecordWithMedia::MainMediaType::
                                       media_AppBskyEmbedExternal_Main) {
                uri = SiteStandardUtil::findDocumentUri(
                        record.embed_AppBskyEmbedRecordWithMedia_Main
                                .media_AppBskyEmbedExternal_Main.external.associatedRefs);
            }
        }
        return uri;
    }

    return QVariant();
}

QVariant
AtpAbstractListModel::getFeedGeneratorItem(const AtProtocolType::AppBskyFeedDefs::PostView &post,
                                           const FeedGeneratorRoles role) const
{
    const auto view = post.embed_AppBskyEmbedRecord_View.record_AppBskyFeedDefs_GeneratorView;

    if (role == HasFeedGeneratorRole) {
        return post.embed_type == AppBskyFeedDefs::PostViewEmbedType::embed_AppBskyEmbedRecord_View
                && post.embed_AppBskyEmbedRecord_View.record_type
                == AppBskyEmbedRecord::ViewRecordType::record_AppBskyFeedDefs_GeneratorView;
    } else if (role == FeedGeneratorUriRole) {
        if (view)
            return view->uri;
        else
            return QString();
    } else if (role == FeedGeneratorCreatorHandleRole) {
        if (view)
            return view->creator.handle;
        else
            return QString();
    } else if (role == FeedGeneratorDisplayNameRole) {
        if (view)
            return view->displayName;
        else
            return QString();
    } else if (role == FeedGeneratorLikeCountRole) {
        if (view)
            return view->likeCount;
        else
            return QString();
    } else if (role == FeedGeneratorAvatarRole) {
        if (view)
            return view->avatar;
        else
            return QString();
    }
    return QVariant();
}

QVariant
AtpAbstractListModel::getListLinkItem(const AtProtocolType::AppBskyFeedDefs::PostView &post,
                                      const ListLinkRoles role) const
{
    if (role == HasListLinkRole) {
        return post.embed_type == AppBskyFeedDefs::PostViewEmbedType::embed_AppBskyEmbedRecord_View
                && post.embed_AppBskyEmbedRecord_View.record_type
                == AppBskyEmbedRecord::ViewRecordType::record_AppBskyGraphDefs_ListView;
    } else if (role == ListLinkUriRole) {
        return post.embed_AppBskyEmbedRecord_View.record_AppBskyGraphDefs_ListView.uri;
    } else if (role == ListLinkCreatorHandleRole) {
        if (!post.embed_AppBskyEmbedRecord_View.record_AppBskyGraphDefs_ListView.creator.isNull())
            return post.embed_AppBskyEmbedRecord_View.record_AppBskyGraphDefs_ListView.creator
                    ->handle;
        else
            return QString();
    } else if (role == ListLinkDisplayNameRole) {
        return post.embed_AppBskyEmbedRecord_View.record_AppBskyGraphDefs_ListView.name;
    } else if (role == ListLinkDescriptionRole) {
        return Common::truncateTo3lines(
                post.embed_AppBskyEmbedRecord_View.record_AppBskyGraphDefs_ListView.description);
    } else if (role == ListLinkAvatarRole) {
        return post.embed_AppBskyEmbedRecord_View.record_AppBskyGraphDefs_ListView.avatar;
    }
    return QVariant();
}

QVariant
AtpAbstractListModel::getTokimekiPollItem(const AtProtocolType::AppBskyFeedDefs::PostView &post,
                                          const TokimekiPollRoles role) const
{
    QString uri = m_tokimekiPoll.convertUrlToUri(post.embed_AppBskyEmbedExternal_View.external.uri);

    if (role == HasPollRole) {
        return m_tokimekiPoll.item(uri, TokimekiPollOperator::Roles::HasPollRole);
    } else if (role == PollUriRole) {
        return m_tokimekiPoll.item(uri, TokimekiPollOperator::Roles::PollUriRole);
    } else if (role == PollCidRole) {
        return m_tokimekiPoll.item(uri, TokimekiPollOperator::Roles::PollCidRole);
    } else if (role == PollOptionsRole) {
        return m_tokimekiPoll.item(uri, TokimekiPollOperator::Roles::PollOptionsRole);
    } else if (role == PollCountOfOptionsRole) {
        return m_tokimekiPoll.item(uri, TokimekiPollOperator::Roles::PollCountOfOptionsRole);
    } else if (role == PollIndexOfOptionsRole) {
        return m_tokimekiPoll.item(uri, TokimekiPollOperator::Roles::PollIndexOfOptionsRole);
    } else if (role == PollIsMineRole) {
        const auto tmp =
                m_tokimekiPoll.item(uri, TokimekiPollOperator::Roles::PollUriRole).toString();
        return (!tmp.isEmpty() && tmp.split("/").contains(account().did));
    } else if (role == PollMyVoteRole) {
        return m_tokimekiPoll.item(uri, TokimekiPollOperator::Roles::PollMyVoteRole);
    } else if (role == PollTotalVotesRole) {
        return m_tokimekiPoll.item(uri, TokimekiPollOperator::Roles::PollTotalVotesRole);
    } else if (role == PollIsEndedRole) {
        return m_tokimekiPoll.item(uri, TokimekiPollOperator::Roles::PollIsEndedRole);
    } else if (role == PollRemainTimeRole) {
        return m_tokimekiPoll.item(uri, TokimekiPollOperator::Roles::PollRemainTimeRole);
    }
    return QVariant();
}

QVariant
AtpAbstractListModel::getThreadGateItem(const AtProtocolType::AppBskyFeedDefs::PostView &post,
                                        const ThreadGateRoles role) const
{
    AppBskyFeedThreadgate::Main record =
            LexiconsTypeUnknown::fromQVariant<AppBskyFeedThreadgate::Main>(post.threadgate.record);

    QString type;
    QStringList rules;
    if (post.threadgate.uri.isEmpty()) {
        type = "everybody";
    } else {
        if (!record.allow_MentionRule.isEmpty()) {
            rules.append("mentioned");
        }
        if (!record.allow_FollowingRule.isEmpty()) {
            rules.append("followed");
        }
        if (!record.allow_FollowerRule.isEmpty()) {
            rules.append("follower");
        }
        for (const auto &item : record.allow_ListRule) {
            rules.append(item.list);
        }
        if (rules.isEmpty()) {
            type = "nobody";
        } else {
            type = "choice";
        }
    }

    if (role == ThreadGateUriRole) {
        return post.threadgate.uri;
    } else if (role == ThreadGateTypeRole) {
        return type;
    } else if (role == ThreadGateRulesRole) {
        return rules;
    }
    return QVariant();
}

void AtpAbstractListModel::updateThreadGateItem(AtProtocolType::AppBskyFeedDefs::PostView &post,
                                                const ThreadGateRoles role, const QVariant &value)
{
    if (role == ThreadGateUriRole) {
        post.threadgate.uri = value.toString();
    } else if (role == ThreadGateTypeRole) {
    } else if (role == ThreadGateRulesRole) {
        AppBskyFeedThreadgate::Main record =
                LexiconsTypeUnknown::fromQVariant<AppBskyFeedThreadgate::Main>(
                        post.threadgate.record);
        QStringList rules = value.toStringList();
        record.allow_MentionRule.clear();
        record.allow_FollowingRule.clear();
        record.allow_ListRule.clear();
        for (const auto &rule : std::as_const(rules)) {
            if (rule == "mentioned") {
                record.allow_MentionRule.append(AppBskyFeedThreadgate::MentionRule());
            } else if (rule == "followed") {
                record.allow_FollowingRule.append(AppBskyFeedThreadgate::FollowingRule());
            } else if (rule.startsWith("at://")) {
                AppBskyFeedThreadgate::ListRule list;
                list.list = rule;
                record.allow_ListRule.append(list);
            }
        }
        post.threadgate.record.setValue(record);
    }
}

bool AtpAbstractListModel::hideByMutedWords(const QString &cid, const QString &author_did) const
{
    if (author_did == account().did)
        return false;

    return m_mutedPosts.contains(cid);
}

bool AtpAbstractListModel::cachePostsContainingMutedWords(
        const QString &cid, const AtProtocolType::AppBskyFeedPost::Main &record)
{
    if (cid.isEmpty())
        return false;

    QStringList targets = LexiconsTypeUnknown::copyTagsFromFacets(record.facets);
    targets.append(record.tags);

    bool contains = containsMutedWords(
            record.text, targets, LexiconsTypeUnknown::checkPartialMatchLanguage(record.langs));
    if (contains) {
        qDebug() << "Contains muted words" << cid << record.text << targets << record.langs;
        m_mutedPosts[cid] = cid;
    } else {
        if (m_mutedPosts.contains(cid)) {
            m_mutedPosts.remove(cid);
        }
        return contains;
    }
    return contains;
}

void AtpAbstractListModel::appendExtendMediaFileToClue(const QString &did, const QString &cid,
                                                       const QString &parent_cid)
{
    if (did.isEmpty() || cid.isEmpty() || parent_cid.isEmpty()) {
        return;
    } else {
        m_cueExtendMedia.append(BlobCueItem(did, cid, parent_cid));
    }
}

void AtpAbstractListModel::getExtendMediaFiles()
{
    BlobCueItem blob_item;
    if (m_cueExtendMedia.isEmpty()) {
        return;
    } else {
        blob_item = m_cueExtendMedia.front();
        m_cueExtendMedia.pop_front();
    }

    ComAtprotoSyncGetBlob *blob = new ComAtprotoSyncGetBlob(this);
    connect(blob, &ComAtprotoSyncGetBlob::finished, this, [=](bool success) {
        if (success) {
            QString path = saveMediaFile(blob->blobData(), blob_item.cid, blob->extension());
            if (!path.isEmpty()) {
                updateExtendMediaFile(blob_item.parent_cid);
            }
        }
        QTimer::singleShot(10, this, &AtpAbstractListModel::getExtendMediaFiles);
        blob->deleteLater();
    });
    blob->setAccount(account());
    blob->getBlob(blob_item.did, blob_item.cid);
}

QString AtpAbstractListModel::getMediaFilePath(const QString &cid, const QString &ext) const
{
    QString folder = Common::appTempFolder("ext_images");
    return QString("%1/%2.%3").arg(folder, cid, ext);
}

QString AtpAbstractListModel::saveMediaFile(const QByteArray &data, const QString &cid,
                                            const QString &ext)
{
    QString path = getMediaFilePath(cid, ext);
    QFile out(path);
    if (out.open(QFile::WriteOnly)) {
        qDebug().noquote().nospace() << "Save extend media file : " << path;
        out.write(data);
        out.close();
        return path;
    }
    return QString();
}

void AtpAbstractListModel::updateExtendMediaFile(const QString &parent_cid)
{
    Q_UNUSED(parent_cid)
}

bool AtpAbstractListModel::hasPinnedPost() const
{
    return false;
}

void AtpAbstractListModel::removePinnedPost() { }

bool AtpAbstractListModel::isPinnedPost(const QString &cid) const
{
    return (displayPinnedPost() && !m_currentPinnedPost.isEmpty() && cid == m_currentPinnedPost);
}

void AtpAbstractListModel::getPostThreadCids(const QString &root_uri,
                                             std::function<void(const QStringList &cids)> callback)
{
    if (root_uri.isEmpty()) {
        callback(QStringList());
        return;
    }

    AppBskyFeedGetPostThread *thread = new AppBskyFeedGetPostThread(this);
    connect(thread, &AppBskyFeedGetPostThread::finished, this, [=](bool success) {
        if (success) {
            QStringList cids;
            cids << thread->threadViewPost().post.cid;
            cids << copyPostThreadCids(thread->threadViewPost().replies_ThreadViewPost);
            callback(cids);
        } else {
            emit errorOccurred(thread->errorCode(), thread->errorMessage());
        }
        thread->deleteLater();
    });
    thread->setAccount(account());
    thread->getPostThread(root_uri, 0, 0);
}

QStringList AtpAbstractListModel::copyPostThreadCids(
        const QList<QSharedPointer<AtProtocolType::AppBskyFeedDefs::ThreadViewPost>> &replies)
{
    QStringList cids;
    for (const auto &post : replies) {
        if (!post)
            continue;
        cids << post.data()->post.cid;
        cids << copyPostThreadCids(post.data()->replies_ThreadViewPost);
    }
    return cids;
}

// 画像URLを取得する
// recordのembed/blobにgifがある場合はローカルに保存されているファイルパスを返す
// 無ければ通常のサムネ画像のURLを返す
QStringList AtpAbstractListModel::copyImagesFromPostView(
        const AtProtocolType::AppBskyFeedDefs::PostView &post,
        const AtProtocolType::LexiconsTypeUnknown::CopyImageType type) const
{
    QStringList ret = LexiconsTypeUnknown::copyImagesFromPostView(post, type);

    const AppBskyFeedPost::Main record =
            LexiconsTypeUnknown::fromQVariant<AppBskyFeedPost::Main>(post.record);
    if (post.embed_type == AppBskyFeedDefs::PostViewEmbedType::embed_AppBskyEmbedImages_View) {
        for (int i = 0; i < record.embed_AppBskyEmbedImages_Main.images.length(); i++) {
            const auto &image = record.embed_AppBskyEmbedImages_Main.images.at(i);
            if (image.image.mimeType != "image/gif")
                continue;
            QString path = getMediaFilePath(image.image.cid,
                                            Common::mimeTypeToExtension(image.image.mimeType));
            if (QFile::exists(path)) {
                path = QUrl::fromLocalFile(path).toString();
                if (i < ret.length()) {
                    ret[i] = path;
                } else {
                    ret.append(path);
                }
            }
        }
    } else if (post.embed_type
               == AppBskyFeedDefs::PostViewEmbedType::embed_AppBskyEmbedRecordWithMedia_View) {
        if (post.embed_AppBskyEmbedRecordWithMedia_View.media_type
            == AppBskyEmbedRecordWithMedia::ViewMediaType::media_AppBskyEmbedImages_View) {
            for (int i = 0; i < record.embed_AppBskyEmbedRecordWithMedia_Main
                                        .media_AppBskyEmbedImages_Main.images.length();
                 i++) {
                const auto &image = record.embed_AppBskyEmbedRecordWithMedia_Main
                                            .media_AppBskyEmbedImages_Main.images.at(i);
                if (image.image.mimeType != "image/gif")
                    continue;
                QString path = getMediaFilePath(image.image.cid,
                                                Common::mimeTypeToExtension(image.image.mimeType));
                if (QFile::exists(path)) {
                    path = QUrl::fromLocalFile(path).toString();
                    if (i < ret.length()) {
                        ret[i] = path;
                    } else {
                        ret.append(path);
                    }
                }
            }
        } else if (post.embed_AppBskyEmbedRecordWithMedia_View.media_type
                   == AppBskyEmbedRecordWithMedia::ViewMediaType::media_AppBskyEmbedGallery_View) {
            for (int i = 0; i < record.embed_AppBskyEmbedRecordWithMedia_Main
                                        .media_AppBskyEmbedGallery_Main.items_Image.length();
                 i++) {
                const auto &image = record.embed_AppBskyEmbedRecordWithMedia_Main
                                            .media_AppBskyEmbedGallery_Main.items_Image.at(i);
                if (image.image.mimeType != "image/gif")
                    continue;
                QString path = getMediaFilePath(image.image.cid,
                                                Common::mimeTypeToExtension(image.image.mimeType));
                if (QFile::exists(path)) {
                    path = QUrl::fromLocalFile(path).toString();
                    if (i < ret.length()) {
                        ret[i] = path;
                    } else {
                        ret.append(path);
                    }
                }
            }
        }
    } else if (post.embed_type
               == AppBskyFeedDefs::PostViewEmbedType::embed_AppBskyEmbedGallery_View) {
        for (int i = 0; i < record.embed_AppBskyEmbedGallery_Main.items_Image.length(); i++) {
            const auto &image = record.embed_AppBskyEmbedGallery_Main.items_Image.at(i);
            if (image.image.mimeType != "image/gif")
                continue;
            QString path = getMediaFilePath(image.image.cid,
                                            Common::mimeTypeToExtension(image.image.mimeType));
            if (QFile::exists(path)) {
                path = QUrl::fromLocalFile(path).toString();
                if (i < ret.length()) {
                    ret[i] = path;
                } else {
                    ret.append(path);
                }
            }
        }
    }
    return ret;
}

// recordのembed/blobにgifがあればgetBlobするためのキューに入れる
void AtpAbstractListModel::copyImagesFromPostViewToCue(
        const AtProtocolType::AppBskyFeedDefs::PostView &post)
{
    const AppBskyFeedPost::Main record =
            LexiconsTypeUnknown::fromQVariant<AppBskyFeedPost::Main>(post.record);

    if (post.embed_type == AppBskyFeedDefs::PostViewEmbedType::embed_AppBskyEmbedImages_View) {
        for (int i = 0; i < record.embed_AppBskyEmbedImages_Main.images.length(); i++) {
            const auto &image = record.embed_AppBskyEmbedImages_Main.images.at(i);
            if (image.image.mimeType != "image/gif")
                continue;
            QString path = getMediaFilePath(image.image.cid,
                                            Common::mimeTypeToExtension(image.image.mimeType));
            if (!QFile::exists(path)) {
                appendExtendMediaFileToClue(post.author.did, image.image.cid, post.cid);
            }
        }
    } else if (post.embed_type
               == AppBskyFeedDefs::PostViewEmbedType::embed_AppBskyEmbedRecordWithMedia_View) {
        if (post.embed_AppBskyEmbedRecordWithMedia_View.media_type
            == AppBskyEmbedRecordWithMedia::ViewMediaType::media_AppBskyEmbedImages_View) {
            for (int i = 0; i < record.embed_AppBskyEmbedRecordWithMedia_Main
                                        .media_AppBskyEmbedImages_Main.images.length();
                 i++) {
                const auto &image = record.embed_AppBskyEmbedRecordWithMedia_Main
                                            .media_AppBskyEmbedImages_Main.images.at(i);
                if (image.image.mimeType != "image/gif")
                    continue;
                QString path = getMediaFilePath(image.image.cid,
                                                Common::mimeTypeToExtension(image.image.mimeType));
                if (!QFile::exists(path)) {
                    appendExtendMediaFileToClue(post.author.did, image.image.cid, post.cid);
                }
            }
        } else if (post.embed_AppBskyEmbedRecordWithMedia_View.media_type
                   == AppBskyEmbedRecordWithMedia::ViewMediaType::media_AppBskyEmbedGallery_View) {
            for (int i = 0; i < record.embed_AppBskyEmbedRecordWithMedia_Main
                                        .media_AppBskyEmbedGallery_Main.items_Image.length();
                 i++) {
                const auto &image = record.embed_AppBskyEmbedRecordWithMedia_Main
                                            .media_AppBskyEmbedGallery_Main.items_Image.at(i);
                if (image.image.mimeType != "image/gif")
                    continue;
                QString path = getMediaFilePath(image.image.cid,
                                                Common::mimeTypeToExtension(image.image.mimeType));
                if (!QFile::exists(path)) {
                    appendExtendMediaFileToClue(post.author.did, image.image.cid, post.cid);
                }
            }
        }
    } else if (post.embed_type
               == AppBskyFeedDefs::PostViewEmbedType::embed_AppBskyEmbedGallery_View) {
        for (int i = 0; i < record.embed_AppBskyEmbedGallery_Main.items_Image.length(); i++) {
            const auto &image = record.embed_AppBskyEmbedGallery_Main.items_Image.at(i);
            if (image.image.mimeType != "image/gif")
                continue;
            QString path = getMediaFilePath(image.image.cid,
                                            Common::mimeTypeToExtension(image.image.mimeType));
            if (!QFile::exists(path)) {
                appendExtendMediaFileToClue(post.author.did, image.image.cid, post.cid);
            }
        }
    }
}

void AtpAbstractListModel::appendTokimekiPollToCue(const QString &cid,
                                                   const AppBskyEmbedExternal::View &view)
{
    QString uri = m_tokimekiPoll.convertUrlToUri(view.external.uri);
    if (cid.isEmpty() || uri.isEmpty())
        return;
    m_cueTokimekiPoll.append(TokimekiPollChueItem(cid, uri, account().did));
}

void AtpAbstractListModel::getTokimekiPoll()
{
    TokimekiPollChueItem poll_item;

    if (m_cueTokimekiPoll.isEmpty()) {
        return;
    } else {
        poll_item = m_cueTokimekiPoll.back();
        m_cueTokimekiPoll.pop_back();
    }

    m_tokimekiPoll.getPoll(poll_item.cid, poll_item.uri, poll_item.viewer);
    // 完了はfinishedTokimekiPoll()にて。
}

QString AtpAbstractListModel::atUriToOfficialUrl(const QString &uri, const QString &name) const
{
    QStringList items = uri.split("/");
    if (items.length() == 5) {
        return QString("https://bsky.app/profile/%1/%2/%3").arg(items.at(2), name, items.at(4));
    } else {
        return QString();
    }
}

QStringList AtpAbstractListModel::labelerDids() const
{
    return LabelerProvider::getInstance()->labelerDids(account());
}

ConfigurableLabelStatus AtpAbstractListModel::visibilityBylabeler(const QString &label,
                                                                  const bool for_image,
                                                                  const QString &labeler_did) const
{
    return LabelerProvider::getInstance()->visibility(account(), label, for_image, labeler_did);
}

bool AtpAbstractListModel::containsMutedWords(const QString &text, const QStringList &tags,
                                              const bool partial_match) const
{
    return LabelerProvider::getInstance()->containsMutedWords(account(), text, tags, partial_match);
}

QString AtpAbstractListModel::contentFilterMessage(const QString &label, const bool for_image,
                                                   const QString &labeler_did) const
{
    return LabelerProvider::getInstance()->message(account(), label, for_image, labeler_did);
}

bool AtpAbstractListModel::hasSkyblurLink(const AtProtocolType::AppBskyFeedPost::Main &record) const
{
    return record.uk_skyblur_post_visibility == QStringLiteral("public")
            && record.uk_skyblur_post_uri.startsWith("at://")
            && record.uk_skyblur_post_uri.split("/").contains("uk.skyblur.post");
}

bool AtpAbstractListModel::runningSkyblurPostText(int row) const
{
    Q_UNUSED(row)
    return false;
}

void AtpAbstractListModel::setRunningSkyblurPostText(int row, bool running)
{
    Q_UNUSED(row)
    Q_UNUSED(running)
}

bool AtpAbstractListModel::runningVoteToPoll(int row) const
{
    Q_UNUSED(row)
    return false;
}

void AtpAbstractListModel::setRunningVoteToPoll(int row, bool running)
{
    Q_UNUSED(row)
    Q_UNUSED(running)
}

QString AtpAbstractListModel::cursor() const
{
    return m_cursor;
}

void AtpAbstractListModel::setCursor(const QString &newCursor)
{
    m_cursor = newCursor;
}

int AtpAbstractListModel::displayInterval() const
{
    return m_displayInterval;
}

void AtpAbstractListModel::setDisplayInterval(int newDisplayInterval)
{
    if (m_displayInterval == newDisplayInterval)
        return;
    m_displayInterval = newDisplayInterval;
    emit displayIntervalChanged();
}

bool AtpAbstractListModel::autoLoading() const
{
    return m_timer.isActive();
}

void AtpAbstractListModel::setAutoLoading(bool newAutoLoading)
{
    if (newAutoLoading) {
        // Off -> On
        if (m_timer.isActive())
            return;
        m_timer.start(m_loadingInterval);
    } else {
        // * -> Off
        m_timer.stop();
    }
    emit autoLoadingChanged();
}

int AtpAbstractListModel::loadingInterval() const
{
    return m_loadingInterval;
}

void AtpAbstractListModel::setLoadingInterval(int newLoadingInterval)
{
    if (m_loadingInterval == newLoadingInterval)
        return;
    m_loadingInterval = newLoadingInterval;
    m_timer.setInterval(m_loadingInterval);
    emit loadingIntervalChanged();
}

QString AtpAbstractListModel::uuid() const
{
    return account().uuid;
}

QString AtpAbstractListModel::service() const
{
    return account().service;
}

QString AtpAbstractListModel::did() const
{
    return account().did;
}

QString AtpAbstractListModel::handle() const
{
    return account().handle;
}

QString AtpAbstractListModel::email() const
{
    return account().email;
}

bool AtpAbstractListModel::visibleContainingMutedWord() const
{
    return m_visibleContainingMutedWord;
}

void AtpAbstractListModel::setVisibleContainingMutedWord(bool newVisibleContainingMutedWord)
{
    if (m_visibleContainingMutedWord == newVisibleContainingMutedWord)
        return;
    m_visibleContainingMutedWord = newVisibleContainingMutedWord;
    emit visibleContainingMutedWordChanged();
}

QString AtpAbstractListModel::pinnedPost() const
{
    return m_pinnedPost;
}

void AtpAbstractListModel::setPinnedPost(const QString &newPinnedPost)
{
    if (m_pinnedPost == newPinnedPost)
        return;
    m_pinnedPost = newPinnedPost;
    emit pinnedPostChanged();

    qDebug() << "setPinnedPost" << m_pinnedPost;

    if (displayPinnedPost() && m_pinnedPost.isEmpty() && !running()) {
        removePinnedPost();
    }
}

bool AtpAbstractListModel::displayPinnedPost() const
{
    return m_displayPinnedPost;
}

void AtpAbstractListModel::setDisplayPinnedPost(bool newDisplayPinnedPost)
{
    if (m_displayPinnedPost == newDisplayPinnedPost)
        return;
    m_displayPinnedPost = newDisplayPinnedPost;
    emit displayPinnedPostChanged();
}

bool AtpAbstractListModel::enableNotificationsForReactionsOnReposts() const
{
    return m_enableNotificationsForReactionsOnReposts;
}

void AtpAbstractListModel::setEnableNotificationsForReactionsOnReposts(
        bool newEnableNotificationsForReactionsOnReposts)
{
    if (m_enableNotificationsForReactionsOnReposts == newEnableNotificationsForReactionsOnReposts)
        return;
    m_enableNotificationsForReactionsOnReposts = newEnableNotificationsForReactionsOnReposts;
    emit enableNotificationsForReactionsOnRepostsChanged();
}
