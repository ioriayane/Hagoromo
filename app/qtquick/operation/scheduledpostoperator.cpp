#include "operation/scheduledpostoperator.h"
#include "account/accountmanager.h"
#include "atprotocol/app/chronosky/plan/appchronoskyplangetusage.h"
#include "atprotocol/lexicons_func.h"
#include "extension/app/chronosky/appchronoskymediauploadblob.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QUrl>

using AtProtocolInterface::AppChronoskyMediaUploadBlob;
using AtProtocolInterface::AppChronoskyPlanGetUsage;
using AtProtocolInterface::AppChronoskyScheduleCreatePost;
using AtProtocolInterface::ChronoskyThreadPostData;

ScheduledPostOperator::ScheduledPostOperator(QObject *parent)
    : QObject { parent },
      m_embedImagesTotal(0),
      m_disableQuotePosts(false),
      m_usageLoaded(false),
      m_schedulerAuthorizationKnown(false),
      m_running(false)
{
}

AtProtocolInterface::AccountData ScheduledPostOperator::account() const
{
    return AccountManager::getInstance()->getAccount(m_account.uuid);
}

void ScheduledPostOperator::setAccount(const QString &uuid)
{
    if (m_account.uuid != uuid) {
        // 利用状況はアカウントごとに異なる
        m_usageLoaded = false;
        emit usageChanged();
        setSchedulerAuthorization(
                false, AtProtocolType::AppChronoskyPlanGetUsage::SchedulerAuthorization());
    }
    m_account.uuid = uuid;
}

void ScheduledPostOperator::setText(const QString &text)
{
    m_text = text;
}

void ScheduledPostOperator::setReply(const QString &parent_cid, const QString &parent_uri,
                                     const QString &root_cid, const QString &root_uri)
{
    m_replyParent.cid = parent_cid;
    m_replyParent.uri = parent_uri;
    m_replyRoot.cid = root_cid;
    m_replyRoot.uri = root_uri;
}

void ScheduledPostOperator::setQuote(const QString &cid, const QString &uri)
{
    m_embedQuote.cid = cid;
    m_embedQuote.uri = uri;
}

void ScheduledPostOperator::setImages(const QStringList &images, const QStringList &alts)
{
    for (int i = 0; i < images.length(); i++) {
        EmbedImage e;
        e.path = images.at(i);
        if (i < alts.length()) {
            e.alt = alts.at(i);
        }
        m_embedImages.append(e);
    }
}

void ScheduledPostOperator::setPostLanguages(const QStringList &langs)
{
    m_postLanguages = langs;
}

void ScheduledPostOperator::setExternalLink(const QString &uri, const QString &title,
                                            const QString &description, const QString &thumb_url)
{
    m_externalLinkUri = uri;
    m_externalLinkTitle = title;
    m_externalLinkDescription = description;
    // Chronoskyが取得できるのはhttp(s)のURLだけ
    if (thumb_url.startsWith(QStringLiteral("https://"))
        || thumb_url.startsWith(QStringLiteral("http://"))) {
        m_externalLinkThumbUrl = thumb_url;
    } else {
        m_externalLinkThumbUrl.clear();
    }
}

void ScheduledPostOperator::setFeedGeneratorLink(const QString &uri, const QString &cid)
{
    if (m_embedQuote.uri.isEmpty() || m_embedQuote.cid.isEmpty()) {
        setQuote(cid, uri);
    }
}

void ScheduledPostOperator::setSelfLabels(const QStringList &labels)
{
    m_selfLabels = labels;
}

// type = everybody || nobody || choice
// rules = mentioned || followed || follower || at://uri
void ScheduledPostOperator::setThreadGate(const QString &type, const QStringList &rules)
{
    m_threadGateType = type;
    m_threadGateRules = rules;
}

// Chronoskyは引用の禁止だけに対応しているので、切り離した引用のURIは使わない
void ScheduledPostOperator::setPostGate(const bool quote_enabled, const QStringList &uris)
{
    Q_UNUSED(uris)
    m_disableQuotePosts = !quote_enabled;
}

void ScheduledPostOperator::setScheduledAt(const QDateTime &scheduled_at)
{
    m_scheduledAt = scheduled_at;
}

void ScheduledPostOperator::clear()
{
    m_text.clear();
    m_replyParent = AtProtocolType::ComAtprotoRepoStrongRef::Main();
    m_replyRoot = AtProtocolType::ComAtprotoRepoStrongRef::Main();
    m_embedQuote = AtProtocolType::ComAtprotoRepoStrongRef::Main();
    m_embedImages.clear();
    m_embedImageBlobs.clear();
    m_embedImagesTotal = 0;
    m_postLanguages.clear();
    m_externalLinkUri.clear();
    m_externalLinkTitle.clear();
    m_externalLinkDescription.clear();
    m_externalLinkThumbUrl.clear();
    m_selfLabels.clear();
    m_threadGateType = "everybody";
    m_threadGateRules.clear();
    m_disableQuotePosts = false;
    m_scheduledAt = QDateTime();
}

void ScheduledPostOperator::loadUsage()
{
    if (running())
        return;
    setRunning(true);

    AppChronoskyPlanGetUsage *usage = new AppChronoskyPlanGetUsage(this);
    connect(usage, &AppChronoskyPlanGetUsage::finished, this, [=](bool success) {
        if (success) {
            setUsage(usage->currentPlan(), usage->limits(), usage->usage());
            updateSchedulerAuthorization(usage->replyJson());
        } else {
            m_usageLoaded = false;
            emit usageChanged();
            setSchedulerAuthorization(
                    false, AtProtocolType::AppChronoskyPlanGetUsage::SchedulerAuthorization());
            emit errorOccurred(usage->errorCode(),
                               makeErrorMessage(usage->errorMessage(), usage->replyJson()));
        }
        setRunning(false);
        emit finishedLoadUsage(success);
        usage->deleteLater();
    });
    usage->setAccount(account());
    usage->getUsage();
}

void ScheduledPostOperator::schedule()
{
    if (running())
        return;
    if (m_text.isEmpty() && m_embedImages.isEmpty()) {
        failSchedule(QStringLiteral("EmptyScheduledPost"),
                     QStringLiteral("There is nothing to schedule."));
        return;
    }
    const QString code = checkSchedule(m_scheduledAt, m_embedImages.length());
    if (!code.isEmpty()) {
        failSchedule(code, checkMessage(code));
        return;
    }
    AtProtocolType::ThreadGateType thread_gate_type = AtProtocolType::ThreadGateType::Everybody;
    QList<AtProtocolType::ThreadGateAllow> thread_gate_rules;
    if (!makeThreadGateRules(thread_gate_type, thread_gate_rules)) {
        failSchedule(QStringLiteral("InvalidThreadGateSetting"),
                     QString("Invalid thread gate setting.\ntype:%1\nrules:%2")
                             .arg(m_threadGateType, m_threadGateRules.join(", ")));
        return;
    }

    setRunning(true);
    m_embedImageBlobs.clear();
    m_embedImagesTotal = 0;
    uploadBlob([=](bool success) {
        if (success) {
            createPost();
        } else {
            setProgressMessage(QString());
            emit finished(false, QString(), QDateTime());
            setRunning(false);
        }
    });
}

QString ScheduledPostOperator::checkSchedule(const QDateTime &scheduled_at, int image_count) const
{
    return checkScheduleAt(scheduled_at, image_count, QDateTime::currentDateTimeUtc());
}

QString ScheduledPostOperator::checkScheduleAt(const QDateTime &scheduled_at, int image_count,
                                               const QDateTime &now) const
{
    const QString code = checkScheduledTimeAt(scheduled_at, now);
    if (!code.isEmpty()) {
        return code;
    }
    const int post_count = threadPostCount(image_count);
    if (post_count > THREAD_POSTS_MAX) {
        return QStringLiteral("ThreadLimitExceeded");
    }
    if (!m_usageLoaded) {
        // 利用状況が分からないときはChronosky側の確認に任せる
        return QString();
    }
    if (m_limits.pendingPostsLimit > 0
        && (m_usage.pendingPostsCount + m_usage.pendingRepostsCount)
                >= m_limits.pendingPostsLimit) {
        return QStringLiteral("PendingPostsLimitExceeded");
    }
    if (m_limits.monthlyPostsLimit > 0 && m_usage.monthlyPostsCount >= m_limits.monthlyPostsLimit) {
        return QStringLiteral("MonthlyPostsLimitExceeded");
    }
    if (post_count > 1) {
        if (!m_limits.threadPosts) {
            return QStringLiteral("ThreadNotSupported");
        }
        if (m_limits.threadPostsLimit > 0 && post_count > m_limits.threadPostsLimit) {
            return QStringLiteral("ThreadLimitExceeded");
        }
    }
    return QString();
}

QString ScheduledPostOperator::checkScheduledTime(const QDateTime &scheduled_at) const
{
    return checkScheduledTimeAt(scheduled_at, QDateTime::currentDateTimeUtc());
}

QString ScheduledPostOperator::checkScheduledTimeAt(const QDateTime &scheduled_at,
                                                    const QDateTime &now) const
{
    if (!scheduled_at.isValid()) {
        return QStringLiteral("ScheduleNotSet");
    }
    if (scheduled_at < now.addSecs(SCHEDULE_MIN_SECONDS)) {
        return QStringLiteral("ScheduleTooSoon");
    }
    if (m_usageLoaded && m_limits.maxScheduleDays > 0
        && scheduled_at > now.addDays(m_limits.maxScheduleDays)) {
        return QStringLiteral("ScheduleDaysExceeded");
    }
    return QString();
}

QString ScheduledPostOperator::checkSchedulerAuthorization(const QDateTime &scheduled_at) const
{
    if (!m_schedulerAuthorizationKnown) {
        // 状態を取得できていないときは未認可とみなさない
        return QString();
    }
    if (!m_schedulerAuthorization.isAuthorized) {
        return QStringLiteral("SchedulerNotAuthorized");
    }
    const QDateTime expires_at = schedulerAuthorizationExpiresAt();
    if (scheduled_at.isValid() && expires_at.isValid() && expires_at < scheduled_at) {
        return QStringLiteral("SchedulerAuthorizationExpiresBeforeSchedule");
    }
    return QString();
}

QString ScheduledPostOperator::checkMessage(const QString &code) const
{
    if (code == QStringLiteral("ScheduleNotSet")) {
        return tr("Please set the scheduled date and time.");
    } else if (code == QStringLiteral("ScheduleTooSoon")) {
        return tr("Please set the scheduled time at least 5 minutes from now.");
    } else if (code == QStringLiteral("ScheduleDaysExceeded")) {
        return tr("You can schedule posts up to %1 days ahead on your plan.")
                .arg(m_limits.maxScheduleDays);
    } else if (code == QStringLiteral("PendingPostsLimitExceeded")) {
        return tr("You have reached the limit of scheduled posts on your plan. (%1/%2)")
                .arg(m_usage.pendingPostsCount + m_usage.pendingRepostsCount)
                .arg(m_limits.pendingPostsLimit);
    } else if (code == QStringLiteral("MonthlyPostsLimitExceeded")) {
        return tr("You have reached the monthly limit of posts on your plan. (%1/%2)")
                .arg(m_usage.monthlyPostsCount)
                .arg(m_limits.monthlyPostsLimit);
    } else if (code == QStringLiteral("ThreadNotSupported")) {
        return tr("Your plan does not support scheduling threads. Please attach up to %1 images.")
                .arg(imagesPerPost());
    } else if (code == QStringLiteral("ThreadLimitExceeded")) {
        const int limit = (m_usageLoaded && m_limits.threadPostsLimit > 0)
                ? qMin(m_limits.threadPostsLimit, static_cast<int>(THREAD_POSTS_MAX))
                : static_cast<int>(THREAD_POSTS_MAX);
        return tr("Too many images. Up to %1 images can be scheduled.")
                .arg(limit * imagesPerPost());
    } else if (code == QStringLiteral("SchedulerNotAuthorized")) {
        return tr("Chronosky's scheduler is not authorized. Scheduled posts will fail unless you "
                  "authorize it before the scheduled time.");
    } else if (code == QStringLiteral("SchedulerAuthorizationExpiresBeforeSchedule")) {
        return tr("The scheduler authorization expires on %1, before the scheduled time. Please "
                  "renew it on Chronosky.")
                .arg(QLocale().toString(schedulerAuthorizationExpiresAt(), QLocale::ShortFormat));
    }
    return QString();
}

int ScheduledPostOperator::imagesPerPost() const
{
    if (m_usageLoaded && m_limits.maxImagesPerPost > 0) {
        return qMin(static_cast<int>(EMBED_IMAGES_MAX), m_limits.maxImagesPerPost);
    }
    return EMBED_IMAGES_MAX;
}

int ScheduledPostOperator::threadPostCount(int image_count) const
{
    if (image_count <= 0) {
        return 1;
    }
    const int per_post = imagesPerPost();
    return (image_count / per_post) + ((image_count % per_post) > 0 ? 1 : 0);
}

QList<ChronoskyThreadPostData>
ScheduledPostOperator::makeThreadPosts(const QList<AtProtocolType::Blob> &blobs) const
{
    QList<ChronoskyThreadPostData> posts;
    const int total = threadPostCount(blobs.length());
    const int per_post = imagesPerPost();

    for (int i = 0; i < total; i++) {
        ChronoskyThreadPostData data;
        // 通常の投稿で画像が多いときと同じ書式で番号を付ける
        if (total == 1) {
            data.text = m_text;
        } else if (i == 0) {
            data.text = QString("%1\n(%2/%3)").arg(m_text).arg(i + 1).arg(total);
        } else {
            data.text = QString("(%1/%2)").arg(i + 1).arg(total);
        }
        data.langs = m_postLanguages;
        data.self_labels = m_selfLabels;
        data.images = blobs.mid(i * per_post, per_post);
        if (i == 0) {
            // 引用とリンクカードは先頭のポストだけに付ける
            data.quote = m_embedQuote;
            if (data.images.isEmpty()) {
                data.external_uri = m_externalLinkUri;
                data.external_title = m_externalLinkTitle;
                data.external_description = m_externalLinkDescription;
                data.external_thumb_url = m_externalLinkThumbUrl;
            }
        }
        posts.append(data);
    }
    return posts;
}

QString ScheduledPostOperator::makeErrorMessage(const QString &message, const QString &reply_json)
{
    const QJsonObject json = QJsonDocument::fromJson(reply_json.toUtf8()).object();
    if (json.contains(QStringLiteral("limit")) && json.contains(QStringLiteral("current"))) {
        return QString("%1 (%2/%3)")
                .arg(message)
                .arg(json.value(QStringLiteral("current")).toInt())
                .arg(json.value(QStringLiteral("limit")).toInt());
    }
    return message;
}

void ScheduledPostOperator::setUsage(
        const AtProtocolType::AppChronoskyPlanGetUsage::CurrentPlan &plan,
        const AtProtocolType::AppChronoskyPlanGetUsage::PlanLimits &limits,
        const AtProtocolType::AppChronoskyPlanGetUsage::UsageStats &usage)
{
    m_plan = plan;
    m_limits = limits;
    m_usage = usage;
    m_usageLoaded = true;
    emit usageChanged();
}

void ScheduledPostOperator::setSchedulerAuthorization(
        bool known,
        const AtProtocolType::AppChronoskyPlanGetUsage::SchedulerAuthorization &authorization)
{
    m_schedulerAuthorizationKnown = known;
    m_schedulerAuthorization = authorization;
    emit schedulerAuthorizationChanged();
}

void ScheduledPostOperator::uploadBlob(std::function<void(bool)> callback)
{
    if (m_embedImages.isEmpty()) {
        callback(true);
        return;
    }

    if (m_embedImagesTotal == 0) {
        m_embedImagesTotal = m_embedImages.count();
    }
    setProgressMessage(tr("Uploading images ... (%1/%2)")
                               .arg(m_embedImagesTotal - m_embedImages.count() + 1)
                               .arg(m_embedImagesTotal));
    const QString path = QUrl(m_embedImages.first().path).toLocalFile();
    const QString alt = m_embedImages.first().alt;
    int size_limit = AppChronoskyMediaUploadBlob::IMAGE_SIZE_LIMIT;
    if (m_usageLoaded && m_limits.maxImageSizeMb > 0) {
        size_limit = qMin(size_limit, m_limits.maxImageSizeMb * 1000 * 1000);
    }
    m_embedImages.removeFirst();

    AppChronoskyMediaUploadBlob *upload_blob = new AppChronoskyMediaUploadBlob(this);
    connect(upload_blob, &AppChronoskyMediaUploadBlob::finished, this, [=](bool success) {
        if (success) {
            AtProtocolType::Blob blob;
            blob.cid = upload_blob->cid();
            blob.mimeType = upload_blob->mimeType();
            blob.size = upload_blob->size();
            blob.alt = alt;
            blob.aspect_ratio = upload_blob->aspectRatio();
            m_embedImageBlobs.append(blob);

            if (m_embedImages.isEmpty()) {
                callback(true);
            } else {
                uploadBlob(callback);
            }
        } else {
            emit errorOccurred(
                    upload_blob->errorCode(),
                    makeErrorMessage(upload_blob->errorMessage(), upload_blob->replyJson()));
            callback(false);
        }
        upload_blob->deleteLater();
    });
    upload_blob->setAccount(account());
    upload_blob->uploadBlob(path, size_limit);
}

void ScheduledPostOperator::createPost()
{
    AtProtocolType::ThreadGateType thread_gate_type = AtProtocolType::ThreadGateType::Everybody;
    QList<AtProtocolType::ThreadGateAllow> thread_gate_rules;
    makeThreadGateRules(thread_gate_type, thread_gate_rules);

    setProgressMessage(tr("Scheduling ..."));

    const QDateTime scheduled_at = m_scheduledAt;
    AppChronoskyScheduleCreatePost *create_post = new AppChronoskyScheduleCreatePost(this);
    connect(create_post, &AppChronoskyScheduleCreatePost::finished, this, [=](bool success) {
        setProgressMessage(QString());
        if (success) {
            // 未認可でも予約は作成される。finishedを受けた側が警告を出せるよう先に更新する
            updateSchedulerAuthorization(create_post->replyJson());
            emit finished(true, create_post->id(), scheduled_at);
        } else {
            emit errorOccurred(
                    create_post->errorCode(),
                    makeErrorMessage(create_post->errorMessage(), create_post->replyJson()));
            emit finished(false, QString(), QDateTime());
        }
        setRunning(false);
        create_post->deleteLater();
    });
    create_post->setAccount(account());
    create_post->createPost(makeThreadPosts(m_embedImageBlobs), scheduled_at, m_replyParent,
                            m_replyRoot, thread_gate_type, thread_gate_rules, m_disableQuotePosts);
}

void ScheduledPostOperator::updateSchedulerAuthorization(const QString &reply_json)
{
    const QJsonObject json = QJsonDocument::fromJson(reply_json.toUtf8()).object();
    AtProtocolType::AppChronoskyPlanGetUsage::SchedulerAuthorization authorization;
    const bool known = json.value(QStringLiteral("schedulerAuthorization")).isObject();
    if (known) {
        AtProtocolType::AppChronoskyPlanGetUsage::copySchedulerAuthorization(
                json.value(QStringLiteral("schedulerAuthorization")).toObject(), authorization);
    }
    setSchedulerAuthorization(known, authorization);
}

void ScheduledPostOperator::failSchedule(const QString &code, const QString &message)
{
    setProgressMessage(QString());
    emit errorOccurred(code, message);
    emit finished(false, QString(), QDateTime());
    setRunning(false);
}

// RecordOperator::makeThreadGateRulesと同じ変換
bool ScheduledPostOperator::makeThreadGateRules(AtProtocolType::ThreadGateType &type,
                                                QList<AtProtocolType::ThreadGateAllow> &rules) const
{
    AtProtocolType::ThreadGateAllow rule;

    type = AtProtocolType::ThreadGateType::Everybody;
    rules.clear();

    if (m_threadGateType.isEmpty() || m_threadGateType == "everybody") {
        return true;
    } else if (m_threadGateType == "nobody") {
        type = AtProtocolType::ThreadGateType::Nobody;
        return true;
    }

    for (const auto &cmd : m_threadGateRules) {
        if (cmd == "mentioned") {
            rule.type = AtProtocolType::ThreadGateAllowType::Mentioned;
            rule.uri.clear();
        } else if (cmd == "followed") {
            rule.type = AtProtocolType::ThreadGateAllowType::Followed;
            rule.uri.clear();
        } else if (cmd == "follower") {
            rule.type = AtProtocolType::ThreadGateAllowType::Follower;
            rule.uri.clear();
        } else if (cmd.startsWith("at://")) {
            rule.type = AtProtocolType::ThreadGateAllowType::List;
            rule.uri = cmd;
        } else {
            continue;
        }
        rules.append(rule);
    }
    if (rules.isEmpty()) {
        return false;
    }
    type = AtProtocolType::ThreadGateType::Choice;
    return true;
}

bool ScheduledPostOperator::running() const
{
    return m_running;
}

void ScheduledPostOperator::setRunning(bool newRunning)
{
    if (m_running == newRunning)
        return;
    m_running = newRunning;
    emit runningChanged();
}

QString ScheduledPostOperator::progressMessage() const
{
    return m_progressMessage;
}

void ScheduledPostOperator::setProgressMessage(const QString &newProgressMessage)
{
    if (m_progressMessage == newProgressMessage)
        return;
    m_progressMessage = newProgressMessage;
    emit progressMessageChanged();
}

bool ScheduledPostOperator::usageLoaded() const
{
    return m_usageLoaded;
}

QString ScheduledPostOperator::planName() const
{
    // displayNameは言語ごとの名前({"ja": "...", "en": "..."})
    const QVariantMap names = m_plan.displayName.toMap();
    const QString lang = QLocale().name().left(2);
    if (names.contains(lang)) {
        return names.value(lang).toString();
    } else if (names.contains(QStringLiteral("en"))) {
        return names.value(QStringLiteral("en")).toString();
    }
    return m_plan.tier;
}

int ScheduledPostOperator::pendingPostsCount() const
{
    return m_usage.pendingPostsCount + m_usage.pendingRepostsCount;
}

int ScheduledPostOperator::pendingPostsLimit() const
{
    return m_limits.pendingPostsLimit;
}

int ScheduledPostOperator::monthlyPostsCount() const
{
    return m_usage.monthlyPostsCount;
}

int ScheduledPostOperator::monthlyPostsLimit() const
{
    return m_limits.monthlyPostsLimit;
}

int ScheduledPostOperator::maxScheduleDays() const
{
    return m_limits.maxScheduleDays;
}

int ScheduledPostOperator::maxImagesPerPost() const
{
    return imagesPerPost();
}

bool ScheduledPostOperator::threadPosts() const
{
    return m_limits.threadPosts;
}

int ScheduledPostOperator::threadPostsLimit() const
{
    return m_limits.threadPostsLimit;
}

bool ScheduledPostOperator::schedulerAuthorizationKnown() const
{
    return m_schedulerAuthorizationKnown;
}

bool ScheduledPostOperator::schedulerAuthorized() const
{
    // 状態が分からないときは未認可とみなさない
    return !m_schedulerAuthorizationKnown || m_schedulerAuthorization.isAuthorized;
}

QDateTime ScheduledPostOperator::schedulerAuthorizationExpiresAt() const
{
    if (!m_schedulerAuthorizationKnown || m_schedulerAuthorization.expiresAt.isEmpty()) {
        return QDateTime();
    }
    QDateTime expires_at =
            QDateTime::fromString(m_schedulerAuthorization.expiresAt, Qt::ISODateWithMs);
    if (!expires_at.isValid()) {
        expires_at = QDateTime::fromString(m_schedulerAuthorization.expiresAt, Qt::ISODate);
    }
    return expires_at.isValid() ? expires_at.toLocalTime() : QDateTime();
}

QString ScheduledPostOperator::schedulerAuthorizationUrl() const
{
    // 応答のURLはhttpsのときだけ使い、それ以外はChronoskyのトップページを案内する
    const QUrl url(m_schedulerAuthorization.authorizationUrl);
    if (m_schedulerAuthorizationKnown && url.isValid() && url.scheme() == QStringLiteral("https")
        && !url.host().isEmpty()) {
        return m_schedulerAuthorization.authorizationUrl;
    }
    return QStringLiteral("https://chronosky.app/");
}
