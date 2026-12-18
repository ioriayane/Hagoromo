#include "posteditoperator.h"
#include "account/accountmanager.h"
#include "atprotocol/app/bsky/feed/appbskyfeedgetposts.h"
#include "atprotocol/lexicons_func_unknown.h"
#include "content/postedit.h"
#include "extension/com/atproto/repo/comatprotorepogetrecordex.h"
#include "extension/com/atproto/repo/comatprotorepoputrecordex.h"

#include <QDebug>
#include <QTimer>

using AtProtocolInterface::AppBskyFeedGetPosts;
using AtProtocolInterface::ComAtprotoRepoGetRecordEx;
using AtProtocolInterface::ComAtprotoRepoPutRecordEx;
using AtProtocolType::LexiconsTypeUnknown::extractRkey;

namespace {
const QString POST_COLLECTION = QStringLiteral("app.bsky.feed.post");
const int CONFIRM_INTERVAL_MSEC = 1000;
const int CONFIRM_EDITED_COUNT = 15;
const int CONFIRM_RESTORED_COUNT = 5;

// PDSに書き込まれていないことが確実なエラーか
bool isRejected(int status_code, const QString &error_code)
{
    if (status_code >= 400 && status_code < 500)
        return true;
    // リクエストを送る前のエラー
    return status_code == 0
            && QStringList({ QStringLiteral("IncompleteAuthenticationInformation"),
                             QStringLiteral("SessionUnavailable"),
                             QStringLiteral("SessionRefreshing") })
                       .contains(error_code);
}
}

PostEditOperator::PostEditOperator(QObject *parent)
    : QObject { parent },
      m_running(false),
      m_loaded(false),
      m_confirmInterval(CONFIRM_INTERVAL_MSEC)
{
}

void PostEditOperator::setAccount(const QString &uuid)
{
    if (running())
        return;
    m_uuid = uuid;
}

void PostEditOperator::load(const QString &uri, const QString &cid, const QString &indexed_at)
{
    if (running())
        return;
    clear();
    m_uri = uri;
    m_originalCid = cid;
    m_indexedAt = indexed_at;
    setRunning(true);

    getRecord([=](bool success, const QString &current_cid, const QJsonObject &record,
                  const QString &error_code, const QString &error_message) {
        if (success && current_cid == m_originalCid) {
            m_originalRecord = record;
            m_loaded = true;
            emit loadedChanged();
        }
        setRunning(false);
        if (!success) {
            emit errorOccurred(error_code, error_message);
        } else if (!m_loaded) {
            emit errorOccurred(PostEdit::ERROR_CHANGED, errorMessage(PostEdit::ERROR_CHANGED));
        }
    });
}

void PostEditOperator::clear()
{
    if (running())
        return;
    m_uri.clear();
    m_indexedAt.clear();
    m_originalCid.clear();
    m_originalRecord = QJsonObject();
    m_editedCid.clear();
    m_editedRecord = QJsonObject();
    m_loaded = false;
    emit loadedChanged();
}

void PostEditOperator::save(const QString &text, const QStringList &langs, const QStringList &alts)
{
    if (running() || !loaded())
        return;
    setRunning(true);

    if (PostEdit::isUnconfirmed(m_uri)) {
        finish(PostEdit::ERROR_UNCONFIRMED);
        return;
    }
    const PostEdit::EditedRecord edited = PostEdit::makeRecord(m_originalRecord, text, langs, alts);
    if (!edited.error_code.isEmpty()) {
        finish(edited.error_code);
        return;
    }
    if (remainingTime() <= 0) {
        finish(PostEdit::ERROR_EXPIRED);
        return;
    }

    m_editedRecord = edited.record;
    putRecord(m_editedRecord, m_originalCid, [=](const WriteResult &result) {
        if (result.state == WriteState::Written) {
            m_editedCid = result.cid;
            confirmEdited();
        } else if (result.state == WriteState::Unknown) {
            verifyWritten(result);
        } else if (result.error_code == QStringLiteral("InvalidSwap")) {
            finish(PostEdit::ERROR_CHANGED);
        } else {
            finish(result.error_code, result.error_message);
        }
    });
}

int PostEditOperator::remainingTime() const
{
    return static_cast<int>(PostEdit::remainingTime(m_indexedAt, QDateTime::currentDateTimeUtc()));
}

bool PostEditOperator::isChanged(const QString &text, const QStringList &langs,
                                 const QStringList &alts) const
{
    return loaded() && (text != this->text() || langs != languages() || alts != this->alts());
}

QStringList PostEditOperator::missingTexts(const QString &text) const
{
    return PostEdit::updateFacets(this->text(), m_originalRecord.value("facets").toArray(), text)
            .missing;
}

QStringList PostEditOperator::unlinkedTexts(const QString &text) const
{
    return PostEdit::unlinkedTexts(this->text(), m_originalRecord.value("facets").toArray(), text);
}

void PostEditOperator::getRecord(
        std::function<void(bool success, const QString &cid, const QJsonObject &record,
                           const QString &error_code, const QString &error_message)>
                callback)
{
    ComAtprotoRepoGetRecordEx *record = new ComAtprotoRepoGetRecordEx(this);
    connect(record, &ComAtprotoRepoGetRecordEx::finished, this, [=](bool success) {
        callback(success, record->cid(), record->rawValue(), record->errorCode(),
                 record->errorMessage());
        record->deleteLater();
    });
    record->setAccount(account());
    record->getRecord(account().did, POST_COLLECTION, extractRkey(m_uri), QString());
}

void PostEditOperator::putRecord(const QJsonObject &record, const QString &swap_cid,
                                 std::function<void(const WriteResult &result)> callback)
{
    ComAtprotoRepoPutRecordEx *put = new ComAtprotoRepoPutRecordEx(this);
    connect(put, &ComAtprotoRepoPutRecordEx::finished, this, [=](bool success) {
        WriteResult result;
        result.cid = put->cid();
        result.error_code = put->errorCode();
        result.error_message = put->errorMessage();
        if (success && !result.cid.isEmpty()) {
            result.state = WriteState::Written;
        } else if (!success && isRejected(put->httpStatusCode(), result.error_code)) {
            result.state = WriteState::Rejected;
        } else {
            result.state = WriteState::Unknown;
        }
        callback(result);
        put->deleteLater();
    });
    put->setAccount(account());
    put->putRecord(account().did, POST_COLLECTION, extractRkey(m_uri), true, record, swap_cid,
                   QString());
}

void PostEditOperator::verifyWritten(const WriteResult &result)
{
    getRecord([=](bool success, const QString &cid, const QJsonObject &record, const QString &,
                  const QString &) {
        if (!success || cid.isEmpty()) {
            finishUnconfirmed();
        } else if (cid == m_originalCid) {
            finish(result.error_code.isEmpty() ? QStringLiteral("Unknown") : result.error_code,
                   result.error_message);
        } else if (record == m_editedRecord) {
            m_editedCid = cid;
            confirmEdited();
        } else {
            finish(PostEdit::ERROR_CHANGED);
        }
    });
}

void PostEditOperator::pollAppView(int remaining_count, AppViewState last_state,
                                   std::function<void(AppViewState state)> callback)
{
    if (remaining_count <= 0) {
        callback(last_state);
        return;
    }
    QTimer::singleShot(m_confirmInterval, this, [=]() {
        AppBskyFeedGetPosts *posts = new AppBskyFeedGetPosts(this);
        connect(posts, &AppBskyFeedGetPosts::finished, this, [=](bool success) {
            AppViewState state = last_state;
            if (success) {
                const QString cid =
                        posts->postsList().isEmpty() ? QString() : posts->postsList().first().cid;
                state = cid.isEmpty()          ? AppViewState::Other
                        : cid == m_editedCid   ? AppViewState::Edited
                        : cid == m_originalCid ? AppViewState::Original
                                               : AppViewState::Other;
            }
            if (state == AppViewState::Edited) {
                callback(state);
            } else {
                pollAppView(remaining_count - 1, state, callback);
            }
            posts->deleteLater();
        });
        posts->setAccount(account());
        posts->getPosts(QStringList() << m_uri);
    });
}

void PostEditOperator::confirmEdited()
{
    pollAppView(CONFIRM_EDITED_COUNT, AppViewState::NotFetched, [=](AppViewState state) {
        if (state == AppViewState::Edited) {
            finish();
        } else if (state == AppViewState::Original) {
            restore();
        } else {
            finishUnconfirmed();
        }
    });
}

void PostEditOperator::restore()
{
    qDebug().noquote() << "The edit was not accepted. Restore the post:" << m_uri;

    putRecord(m_originalRecord, m_editedCid, [=](const WriteResult &result) {
        if (result.state != WriteState::Written || result.cid != m_originalCid) {
            finishUnconfirmed();
            return;
        }
        pollAppView(CONFIRM_RESTORED_COUNT, AppViewState::NotFetched, [=](AppViewState state) {
            if (state == AppViewState::Edited) {
                // 取り込みの遅れで、書き戻しより先に編集が反映された
                rewriteEdited();
            } else if (state == AppViewState::Original) {
                finish(PostEdit::ERROR_NOT_ACCEPTED);
            } else {
                finishUnconfirmed();
            }
        });
    });
}

void PostEditOperator::rewriteEdited()
{
    putRecord(m_editedRecord, m_originalCid, [=](const WriteResult &result) {
        if (result.state == WriteState::Written && result.cid == m_editedCid) {
            finish();
        } else {
            finishUnconfirmed();
        }
    });
}

void PostEditOperator::finishUnconfirmed()
{
    PostEdit::addUnconfirmed(m_uri);
    finish(PostEdit::ERROR_UNCONFIRMED);
}

void PostEditOperator::finish(const QString &error_code, const QString &error_message)
{
    const bool success = error_code.isEmpty();
    setRunning(false);
    if (!success) {
        emit errorOccurred(error_code,
                           error_message.isEmpty() ? errorMessage(error_code) : error_message);
    }
    emit finished(success);
}

QString PostEditOperator::errorMessage(const QString &error_code) const
{
    if (error_code == PostEdit::ERROR_EXPIRED)
        return tr("The time limit for editing this post has passed.");
    if (error_code == PostEdit::ERROR_CHANGED)
        return tr("This post was changed elsewhere. Please reopen the edit screen.");
    if (error_code == PostEdit::ERROR_FACET_CHANGED)
        return tr("Links, mentions and tags cannot be changed or removed.");
    if (error_code == PostEdit::ERROR_NOT_ACCEPTED)
        return tr("The edit was not accepted by the server. The post was restored.");
    if (error_code == PostEdit::ERROR_UNCONFIRMED)
        return tr("The result of the edit could not be confirmed. Please check the post later.");
    if (error_code == PostEdit::ERROR_INVALID)
        return tr("This content cannot be saved.");
    return QString();
}

AtProtocolInterface::AccountData PostEditOperator::account() const
{
    return AccountManager::getInstance()->getAccount(m_uuid);
}

bool PostEditOperator::running() const
{
    return m_running;
}

void PostEditOperator::setRunning(bool running)
{
    if (m_running == running)
        return;
    m_running = running;
    emit runningChanged();
}

bool PostEditOperator::loaded() const
{
    return m_loaded;
}

QString PostEditOperator::text() const
{
    return m_originalRecord.value("text").toString();
}

QStringList PostEditOperator::languages() const
{
    return PostEdit::languages(m_originalRecord);
}

QStringList PostEditOperator::alts() const
{
    return PostEdit::imageAlts(m_originalRecord);
}

bool PostEditOperator::hasEmbed() const
{
    return m_originalRecord.contains("embed");
}

void PostEditOperator::setConfirmInterval(int msec)
{
    m_confirmInterval = msec;
}
