#include "firehosereceiver.h"
#include "firehoseworker.h"

#include <QCoreApplication>
#include <QDebug>

using AtProtocolInterface::ComAtprotoSyncSubscribeReposEx;

namespace {
// 受信用のスレッドで実行させる(依頼した順に実行される)
template<typename Functor>
void post(RealtimeFeed::FirehoseWorker *worker, Functor functor)
{
    if (worker == nullptr) {
        qDebug().noquote() << "FirehoseWorker has already been stopped";
        return;
    }
    QMetaObject::invokeMethod(worker, functor, Qt::QueuedConnection);
}
}

namespace RealtimeFeed {

FirehoseReceiver::FirehoseReceiver(QObject *parent)
    : QObject(parent)
#ifdef QT_DEBUG // HAGOROMO_UNIT_TEST
      ,
      forUnittest(false)
#endif
      ,
      m_worker(nullptr),
      m_serviceEndpoint("wss://jetstream.us-west.bsky.network"),
      m_initialLookbackMinutes(10),
      m_status(FirehoseReceiverStatus::Disconnected),
      m_receiving(false),
      m_catchingUp(false)
{
    m_worker = new FirehoseWorker(m_serviceEndpoint, m_initialLookbackMinutes);
    m_worker->moveToThread(&m_workerThread);

    connect(m_worker, &FirehoseWorker::errorOccurred, this, &FirehoseReceiver::errorOccurred);
    connect(m_worker, &FirehoseWorker::connectedToService, this,
            &FirehoseReceiver::connectedToService);
    connect(m_worker, &FirehoseWorker::disconnectFromService, this,
            &FirehoseReceiver::disconnectFromService);
    connect(m_worker, &FirehoseWorker::receivingChanged, this, [this](bool receiving) {
        m_receiving = receiving;
        emit receivingChanged(m_receiving);
    });
    connect(m_worker, &FirehoseWorker::statusChanged, this,
            [this](FirehoseReceiverStatus newStatus) {
                m_status = newStatus;
                emit statusChanged(m_status);
            });
    connect(m_worker, &FirehoseWorker::analysisChanged, this,
            [this](const QHash<QString, QString> &nsidsReceivePerSecond) {
                m_nsidsReceivePerSecond = nsidsReceivePerSecond;
                emit analysisChanged();
            });
    connect(m_worker, &FirehoseWorker::catchingUpChanged, this, [this](bool catchingUp) {
        m_catchingUp = catchingUp;
        emit catchingUpChanged(m_catchingUp);
    });

    // スレッドが終了した後のdeleteLater()は実行されないので、終了するときに破棄させる
    connect(&m_workerThread, &QThread::finished, m_worker, &QObject::deleteLater);
    m_workerThread.setObjectName("FirehoseWorker");
    m_workerThread.start();
    FirehoseWorker *worker = m_worker;
    post(m_worker, [worker]() { worker->initialize(); });

    // このクラスはQCoreApplicationより後に破棄されるので、通信はその前に終了させる
    qAddPostRoutine([]() { FirehoseReceiver::getInstance()->shutdown(); });
}

FirehoseReceiver::~FirehoseReceiver()
{
    qDebug() << this << "~FirehoseReceiver()";
    shutdown();
}

void FirehoseReceiver::shutdown()
{
    if (m_worker == nullptr)
        return;
    // 残っているセレクターはFirehoseWorkerと一緒に破棄される
    m_selectorHash.clear();
    m_activatedSelectors.clear();
    m_workerThread.quit();
    m_workerThread.wait();
    m_worker = nullptr;
}

FirehoseReceiver *FirehoseReceiver::getInstance()
{
    static FirehoseReceiver instance;
    return &instance;
}

void FirehoseReceiver::start()
{
    if (m_selectorHash.isEmpty())
        return;

#ifdef QT_DEBUG // HAGOROMO_UNIT_TEST
    if (forUnittest) {
        qDebug().noquote() << "Connect to dummy --- no start on unit test mode";
        emit connectedToService();
        return;
    }
#endif
    FirehoseWorker *worker = m_worker;
    post(m_worker, [worker]() { worker->start(); });
}

void FirehoseReceiver::stop()
{
    FirehoseWorker *worker = m_worker;
    post(m_worker, [worker]() { worker->stop(); });
}

void FirehoseReceiver::appendSelector(AbstractPostSelector *selector)
{
    if (selector == nullptr || m_worker == nullptr)
        return;
    qDebug().quote() << "appendSelector" << selector << selector->type();
    FirehoseWorker *worker = m_worker;
    AbstractPostSelector *previous = m_selectorHash.value(selector->key(), nullptr);
    if (previous == selector)
        return;
    if (previous != nullptr) {
        // 同じキーのセレクターは置き換える
        post(m_worker, [worker, previous]() { worker->removeSelector(previous); });
    }
    m_activatedSelectors.remove(selector->key());
    m_selectorHash[selector->key()] = selector;
    selector->moveToThread(&m_workerThread);
    post(m_worker, [worker, selector]() { worker->appendSelector(selector); });
}

void FirehoseReceiver::removeSelector(QObject *parent)
{
    if (parent == nullptr)
        return;
    AbstractPostSelector *selector = m_selectorHash.take(parent);
    m_activatedSelectors.remove(parent);
    if (selector != nullptr) {
        qDebug().quote() << "removeSelector" << selector << selector->type();
        FirehoseWorker *worker = m_worker;
        post(m_worker, [worker, selector]() { worker->removeSelector(selector); });
        qDebug().quote() << "remain count" << m_selectorHash.count();
    }
    if (m_selectorHash.isEmpty()) {
        qDebug().quote() << "stop";
        stop();
    }
}

void FirehoseReceiver::removeAllSelector()
{
    FirehoseWorker *worker = m_worker;
    for (auto selector : std::as_const(m_selectorHash)) {
        post(m_worker, [worker, selector]() { worker->removeSelector(selector); });
    }
    m_selectorHash.clear();
    m_activatedSelectors.clear();
    stop();
}

AbstractPostSelector *FirehoseReceiver::getSelector(QObject *parent) const
{
    if (parent == nullptr)
        return nullptr;
    return m_selectorHash.value(parent, nullptr);
}

bool FirehoseReceiver::containsSelector(QObject *parent) const
{
    return m_selectorHash.contains(parent);
}

int FirehoseReceiver::countSelector() const
{
    return m_selectorHash.count();
}

bool FirehoseReceiver::selectorIsReady(QObject *parent) const
{
    return getSelector(parent) != nullptr && m_activatedSelectors.contains(parent);
}

void FirehoseReceiver::activateSelector(QObject *parent, int max_backfill)
{
    AbstractPostSelector *selector = getSelector(parent);
    if (selector == nullptr) {
        return;
    }
    m_activatedSelectors.insert(parent);
    FirehoseWorker *worker = m_worker;
    post(m_worker,
         [worker, selector, max_backfill]() { worker->activateSelector(selector, max_backfill); });
}

#ifdef QT_DEBUG // HAGOROMO_UNIT_TEST
namespace {
// 受信用のスレッドで実行させて、終わるまで待つ
// (状態の変化の通知も処理するので、直後にFirehoseReceiverの状態を確認できる)
template<typename Functor>
void runAndWait(QObject *receiver, FirehoseWorker *worker, Functor functor)
{
    QMetaObject::invokeMethod(worker, functor, Qt::BlockingQueuedConnection);
    QCoreApplication::sendPostedEvents(receiver);
}
}

void FirehoseReceiver::testReceived(const QJsonObject &json)
{
    runAndWait(this, m_worker, [=]() { m_worker->testReceived(json); });
}

void FirehoseReceiver::testJudgeReceivedData(const QJsonObject &json)
{
    runAndWait(this, m_worker, [=]() { m_worker->judgeReceivedData(json); });
}

void FirehoseReceiver::testUpdateReceivedCursorState(const QJsonObject &json)
{
    runAndWait(this, m_worker, [=]() { m_worker->updateReceivedCursorState(json); });
}

QString FirehoseReceiver::testTakeCursor()
{
    QString cursor;
    runAndWait(this, m_worker, [&]() { cursor = m_worker->takeCursor(); });
    return cursor;
}

void FirehoseReceiver::testResetCursorState()
{
    runAndWait(this, m_worker, [=]() { m_worker->testResetCursorState(); });
}

void FirehoseReceiver::testUpdateCatchingUpState(const QJsonObject &json)
{
    runAndWait(this, m_worker, [=]() { m_worker->updateCatchingUpState(json); });
}

void FirehoseReceiver::testSetCatchingUp(bool newCatchingUp)
{
    runAndWait(this, m_worker, [=]() { m_worker->setCatchingUp(newCatchingUp); });
}

QStringList FirehoseReceiver::testSubscribeCollections() const
{
    QStringList collections;
    QMetaObject::invokeMethod(
            m_worker, [&]() { collections = m_worker->subscribeCollections(); },
            Qt::BlockingQueuedConnection);
    return collections;
}

void FirehoseReceiver::testRetainReceivedData(const QByteArray &message)
{
    runAndWait(this, m_worker, [=]() {
        m_worker->retainReceivedData(
                ComAtprotoSyncSubscribeReposEx::convertJetStreamMessage(message), message);
    });
}

int FirehoseReceiver::testRetainedEventCount() const
{
    int count = 0;
    QMetaObject::invokeMethod(
            m_worker, [&]() { count = m_worker->testRetainedEventCount(); },
            Qt::BlockingQueuedConnection);
    return count;
}

void FirehoseReceiver::testClearRetainedEvents()
{
    runAndWait(this, m_worker, [=]() { m_worker->testClearRetainedEvents(); });
}
#endif

QString FirehoseReceiver::serviceEndpoint() const
{
    return m_serviceEndpoint;
}

void FirehoseReceiver::setServiceEndpoint(const QString &newServiceEndpoint)
{
    if (m_serviceEndpoint == newServiceEndpoint)
        return;
    m_serviceEndpoint = newServiceEndpoint;
    FirehoseWorker *worker = m_worker;
    post(m_worker,
         [worker, newServiceEndpoint]() { worker->setServiceEndpoint(newServiceEndpoint); });

    emit serviceEndpointChanged(m_serviceEndpoint);
}

void FirehoseReceiver::changeServiceEndpoint(const QString &newServiceEndpoint)
{
    if (m_serviceEndpoint == newServiceEndpoint)
        return;
    m_serviceEndpoint = newServiceEndpoint;
    FirehoseWorker *worker = m_worker;
    post(m_worker,
         [worker, newServiceEndpoint]() { worker->changeServiceEndpoint(newServiceEndpoint); });

    emit serviceEndpointChanged(m_serviceEndpoint);
}

FirehoseReceiver::FirehoseReceiverStatus FirehoseReceiver::status() const
{
    return m_status;
}

bool FirehoseReceiver::receiving() const
{
    return m_receiving;
}

QHash<QString, QString> FirehoseReceiver::nsidsReceivePerSecond() const
{
    return m_nsidsReceivePerSecond;
}

bool FirehoseReceiver::catchingUp() const
{
    return m_catchingUp;
}

int FirehoseReceiver::initialLookbackMinutes() const
{
    return m_initialLookbackMinutes;
}

void FirehoseReceiver::setInitialLookbackMinutes(int newInitialLookbackMinutes)
{
    m_initialLookbackMinutes = newInitialLookbackMinutes < 0 ? 0 : newInitialLookbackMinutes;
    FirehoseWorker *worker = m_worker;
    const int minutes = m_initialLookbackMinutes;
    post(m_worker, [worker, minutes]() { worker->setInitialLookbackMinutes(minutes); });
}
}
