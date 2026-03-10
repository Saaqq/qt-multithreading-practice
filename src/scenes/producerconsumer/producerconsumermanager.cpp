#include "producerconsumermanager.h"

#include <QCoreApplication>
#include <QMetaObject>
#include <QThread>

#include <algorithm>
#include <chrono>

namespace {

constexpr int kRecentTaskLimit = 24;

} // namespace

ProducerConsumerManager::ProducerConsumerManager(QObject *parent)
    : QObject(parent)
    , m_timer(std::make_unique<Utils::CalcTimer>(this, 100))
{
    // 对外转发计时器更新，供 UI 实时刷新耗时。
    connect(m_timer.get(), &Utils::CalcTimer::elapsedUpdated,
            this, &ProducerConsumerManager::timeElapsedUpdated, Qt::QueuedConnection);
    // 缓存当前耗时，工作线程读取该值以避免跨线程同步阻塞。
    connect(m_timer.get(), &Utils::CalcTimer::elapsedUpdated,
            this, [this](qint64 ms) { m_cachedElapsedMs.store(ms, std::memory_order_relaxed); },
            Qt::DirectConnection);
}

ProducerConsumerManager::~ProducerConsumerManager()
{
    cleanup();
}

bool ProducerConsumerManager::initialize(const ProducerConsumerConfig &config)
{
    // 启动前统一做参数兜底，避免运行期出现无意义线程和非法队列容量。
    if (config.producerCount <= 0 || config.consumerCount <= 0 ||
        config.queueCapacity <= 0 || config.totalTasks <= 0) {
        emit errorOccurred("Invalid producer-consumer configuration");
        return false;
    }

    cleanup();

    m_config = config;
    m_queue = std::make_unique<BoundedQueue<TaskItem>>(static_cast<size_t>(m_config.queueCapacity));

    std::lock_guard<std::mutex> lock(m_stateMutex);
    resetStateLocked();
    m_producerStates.resize(m_config.producerCount);
    m_consumerStates.resize(m_config.consumerCount);
    for (int i = 0; i < m_producerStates.size(); ++i) {
        m_producerStates[i].workerId = i;
        m_producerStates[i].role = WorkerRole::Producer;
    }
    for (int i = 0; i < m_consumerStates.size(); ++i) {
        m_consumerStates[i].workerId = i;
        m_consumerStates[i].role = WorkerRole::Consumer;
    }
    m_taskTimeline.resize(m_config.totalTasks);
    for (int i = 0; i < m_taskTimeline.size(); ++i) {
        m_taskTimeline[i].taskId = i;
    }

    return true;
}

bool ProducerConsumerManager::start()
{
    if (m_isRunning.load()) {
        return false;
    }
    if (!m_queue) {
        emit errorOccurred("ProducerConsumerManager is not initialized");
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        // 每次启动都重置统计和线程快照，保证 UI 展示来自本次运行。
        resetStateLocked();
        for (auto &worker : m_producerStates) {
            worker.state = WorkerStateKind::Idle;
            worker.processedCount = 0;
            worker.currentTaskId = -1;
        }
        for (auto &worker : m_consumerStates) {
            worker.state = WorkerStateKind::Idle;
            worker.processedCount = 0;
            worker.currentTaskId = -1;
        }
    }

    m_queue->reset();
    m_isRunning.store(true);
    m_isPaused.store(false);
    m_stopRequested.store(false);
    m_completionSignaled.store(false);
    m_nextTaskId.store(0);
    m_finishedProducers.store(0);
    m_finishedConsumers.store(0);
    m_cachedElapsedMs.store(0, std::memory_order_relaxed);

    m_producers.clear();
    m_consumers.clear();
    m_producers.reserve(static_cast<size_t>(m_config.producerCount));
    m_consumers.reserve(static_cast<size_t>(m_config.consumerCount));

    for (int i = 0; i < m_config.producerCount; ++i) {
        m_producers.emplace_back([this, i]() { producerLoop(i); });
    }
    for (int i = 0; i < m_config.consumerCount; ++i) {
        m_consumers.emplace_back([this, i]() { consumerLoop(i); });
    }

    m_timer->start();
    emit taskStarted();
    return true;
}

void ProducerConsumerManager::pause()
{
    if (!m_isRunning.load() || m_isPaused.load()) {
        return;
    }
    m_isPaused.store(true);
    m_timer->pause();

    std::lock_guard<std::mutex> lock(m_stateMutex);
    // 暂停仅覆盖运行态线程，避免误改已结束线程状态。
    for (auto &worker : m_producerStates) {
        if (worker.state == WorkerStateKind::Running) {
            worker.state = WorkerStateKind::Paused;
        }
    }
    for (auto &worker : m_consumerStates) {
        if (worker.state == WorkerStateKind::Running) {
            worker.state = WorkerStateKind::Paused;
        }
    }
}

void ProducerConsumerManager::resume()
{
    if (!m_isPaused.load()) {
        return;
    }
    m_isPaused.store(false);
    m_timer->resume();
    m_pauseCv.notify_all();
}

void ProducerConsumerManager::stop()
{
    if (!m_isRunning.load()) {
        return;
    }
    m_stopRequested.store(true);
    m_isPaused.store(false);
    m_pauseCv.notify_all();
    if (m_queue) {
        m_queue->close();
    }
}

void ProducerConsumerManager::reset()
{
    cleanup();
}

void ProducerConsumerManager::cleanup()
{
    // 先停线程再清理状态，避免资源释放后仍有后台线程访问旧对象。
    stop();

    for (auto &thread : m_producers) {
        if (thread.joinable()) {
            thread.join();
        }
    }
    for (auto &thread : m_consumers) {
        if (thread.joinable()) {
            thread.join();
        }
    }
    m_producers.clear();
    m_consumers.clear();

    m_timer->reset();
    m_cachedElapsedMs.store(0, std::memory_order_relaxed);
    m_isRunning.store(false);
    m_isPaused.store(false);
    m_stopRequested.store(false);
    m_completionSignaled.store(false);

    std::lock_guard<std::mutex> lock(m_stateMutex);
    resetStateLocked();
}

bool ProducerConsumerManager::waitForCompletion(int timeoutMs)
{
    int elapsed = 0;
    while (m_isRunning.load() && elapsed < timeoutMs) {
        QThread::msleep(50);
        elapsed += 50;
        QCoreApplication::processEvents();
    }
    return !m_isRunning.load();
}

ProducerConsumerSnapshot ProducerConsumerManager::snapshot() const
{
    ProducerConsumerSnapshot snap;
    std::lock_guard<std::mutex> lock(m_stateMutex);
    snap.totalTasks = m_config.totalTasks;
    snap.producedCount = m_producedCount;
    snap.consumedCount = m_consumedCount;
    snap.blockedPushCount = m_blockedPushCount;
    snap.blockedPopCount = m_blockedPopCount;
    snap.queueSize = static_cast<int>(m_queue ? m_queue->size() : 0);
    snap.peakQueueSize = m_peakQueueSize;
    snap.running = m_isRunning.load();
    snap.paused = m_isPaused.load();
    snap.recentProduced = m_recentProduced;
    snap.recentConsumed = m_recentConsumed;
    snap.taskTimeline = m_taskTimeline;
    snap.producers = m_producerStates;
    snap.consumers = m_consumerStates;
    if (m_queue) {
        // 队列单独做一次只读快照，供 UI 侧展示“当前排队任务”。
        const auto queued = m_queue->snapshot();
        snap.queuedTasks = QVector<TaskItem>(queued.begin(), queued.end());
    }
    return snap;
}

qint64 ProducerConsumerManager::elapsedMsThreadSafe() const
{
    if (!m_timer) {
        return 0;
    }

    if (QThread::currentThread() == m_timer->thread()) {
        return m_timer->elapsedMs();
    }

    // 工作线程读取缓存值，避免使用 BlockingQueuedConnection 阻塞主线程。
    return m_cachedElapsedMs.load(std::memory_order_relaxed);
}

void ProducerConsumerManager::producerLoop(int producerId)
{
    setWorkerState(WorkerRole::Producer, producerId, WorkerStateKind::Running);

    for (;;) {
        waitIfPaused();
        if (m_stopRequested.load()) {
            break;
        }

        const int taskId = m_nextTaskId.fetch_add(1);
        if (taskId >= m_config.totalTasks) {
            break;
        }

        TaskItem item;
        item.taskId = taskId;
        item.producerId = producerId;
        item.createdAtMs = elapsedMsThreadSafe();
        item.status = TaskStatus::Queued;

        upsertTaskTraceOnCreate(item);

        setWorkerState(WorkerRole::Producer, producerId, WorkerStateKind::Running, taskId);

        bool waited = false;
        if (m_queue->size() >= static_cast<size_t>(m_config.queueCapacity)) {
            setWorkerState(WorkerRole::Producer, producerId, WorkerStateKind::Waiting, taskId);
        }
        if (!m_queue->push(item, &waited)) {
            break;
        }

        // 入队成功后再更新排队阶段，保证生命周期轨迹和真实队列一致。
        updateTaskTraceQueued(item.taskId, item.createdAtMs);
        recordProduced(item, waited);
        incrementWorkerProcessed(WorkerRole::Producer, producerId);
        setWorkerState(WorkerRole::Producer, producerId, WorkerStateKind::Running, -1);

        if (m_config.produceDelayMs > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(m_config.produceDelayMs));
        }
    }

    setWorkerState(WorkerRole::Producer, producerId,
                   m_stopRequested.load() ? WorkerStateKind::Stopped : WorkerStateKind::Finished);

    if (++m_finishedProducers == m_config.producerCount && m_queue) {
        // 最后一个生产者结束时关闭队列，通知消费者可自然退出。
        m_queue->close();
    }
}

void ProducerConsumerManager::consumerLoop(int consumerId)
{
    setWorkerState(WorkerRole::Consumer, consumerId, WorkerStateKind::Running);

    for (;;) {
        waitIfPaused();

        TaskItem item;
        bool waited = false;
        if (m_queue->size() == 0 && !m_stopRequested.load()) {
            setWorkerState(WorkerRole::Consumer, consumerId, WorkerStateKind::Waiting);
        }
        if (!m_queue->pop(item, &waited)) {
            break;
        }

        item.consumerId = consumerId;
        item.status = TaskStatus::Processing;
        updateTaskTraceProcessing(item.taskId, consumerId, elapsedMsThreadSafe());
        setWorkerState(WorkerRole::Consumer, consumerId, WorkerStateKind::Running, item.taskId);

        if (m_config.consumeDelayMs > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(m_config.consumeDelayMs));
        }

        item.status = TaskStatus::Done;
        updateTaskTraceDone(item.taskId, consumerId, elapsedMsThreadSafe());
        recordConsumed(item, waited);
        incrementWorkerProcessed(WorkerRole::Consumer, consumerId);
        setWorkerState(WorkerRole::Consumer, consumerId, WorkerStateKind::Running, -1);
    }

    setWorkerState(WorkerRole::Consumer, consumerId,
                   m_stopRequested.load() ? WorkerStateKind::Stopped : WorkerStateKind::Finished);

    if (++m_finishedConsumers == m_config.consumerCount) {
        // 仅由最后一个消费者触发收尾，避免重复发完成信号。
        finalizeOnMainThread(m_stopRequested.load());
    }
}

void ProducerConsumerManager::waitIfPaused()
{
    std::unique_lock<std::mutex> lock(m_pauseMutex);
    m_pauseCv.wait(lock, [this]() {
        return !m_isPaused.load() || m_stopRequested.load();
    });
}

void ProducerConsumerManager::setWorkerState(WorkerRole role, int workerId, WorkerStateKind state, int currentTaskId)
{
    std::lock_guard<std::mutex> lock(m_stateMutex);
    QVector<WorkerSnapshot> &target = (role == WorkerRole::Producer) ? m_producerStates : m_consumerStates;
    if (workerId < 0 || workerId >= target.size()) {
        return;
    }
    target[workerId].state = state;
    target[workerId].currentTaskId = currentTaskId;
}

void ProducerConsumerManager::incrementWorkerProcessed(WorkerRole role, int workerId)
{
    std::lock_guard<std::mutex> lock(m_stateMutex);
    QVector<WorkerSnapshot> &target = (role == WorkerRole::Producer) ? m_producerStates : m_consumerStates;
    if (workerId < 0 || workerId >= target.size()) {
        return;
    }
    ++target[workerId].processedCount;
}

void ProducerConsumerManager::upsertTaskTraceOnCreate(const TaskItem &item)
{
    std::lock_guard<std::mutex> lock(m_stateMutex);
    if (item.taskId < 0 || item.taskId >= m_taskTimeline.size()) {
        return;
    }
    TaskTraceSnapshot &trace = m_taskTimeline[item.taskId];
    trace.taskId = item.taskId;
    trace.producerId = item.producerId;
    trace.status = TaskStatus::Created;
    trace.createdAtMs = item.createdAtMs;
}

void ProducerConsumerManager::updateTaskTraceQueued(int taskId, qint64 queuedAtMs)
{
    std::lock_guard<std::mutex> lock(m_stateMutex);
    if (taskId < 0 || taskId >= m_taskTimeline.size()) {
        return;
    }
    TaskTraceSnapshot &trace = m_taskTimeline[taskId];
    trace.status = TaskStatus::Queued;
    trace.queuedAtMs = queuedAtMs;
}

void ProducerConsumerManager::updateTaskTraceProcessing(int taskId, int consumerId, qint64 processingAtMs)
{
    std::lock_guard<std::mutex> lock(m_stateMutex);
    if (taskId < 0 || taskId >= m_taskTimeline.size()) {
        return;
    }
    TaskTraceSnapshot &trace = m_taskTimeline[taskId];
    trace.consumerId = consumerId;
    trace.status = TaskStatus::Processing;
    trace.processingAtMs = processingAtMs;
}

void ProducerConsumerManager::updateTaskTraceDone(int taskId, int consumerId, qint64 doneAtMs)
{
    std::lock_guard<std::mutex> lock(m_stateMutex);
    if (taskId < 0 || taskId >= m_taskTimeline.size()) {
        return;
    }
    TaskTraceSnapshot &trace = m_taskTimeline[taskId];
    trace.consumerId = consumerId;
    trace.status = TaskStatus::Done;
    trace.doneAtMs = doneAtMs;
}

void ProducerConsumerManager::recordProduced(const TaskItem &item, bool waited)
{
    std::lock_guard<std::mutex> lock(m_stateMutex);
    ++m_producedCount;
    if (waited) {
        ++m_blockedPushCount;
    }
    m_peakQueueSize = std::max(m_peakQueueSize, static_cast<int>(m_queue->peakSize()));
    m_recentProduced.prepend(item);
    while (m_recentProduced.size() > kRecentTaskLimit) {
        m_recentProduced.removeLast();
    }

}

void ProducerConsumerManager::recordConsumed(const TaskItem &item, bool waited)
{
    std::lock_guard<std::mutex> lock(m_stateMutex);
    ++m_consumedCount;
    if (waited) {
        ++m_blockedPopCount;
    }
    m_recentConsumed.prepend(item);
    while (m_recentConsumed.size() > kRecentTaskLimit) {
        m_recentConsumed.removeLast();
    }

}

void ProducerConsumerManager::finalizeOnMainThread(bool cancelled)
{
    if (m_completionSignaled.exchange(true)) {
        return;
    }

    // 统一回到 Qt 主线程发状态信号，保证 UI 更新线程安全。
    QMetaObject::invokeMethod(this, [this, cancelled]() {
        if (!m_isRunning.exchange(false)) {
            return;
        }
        m_isPaused.store(false);

        if (cancelled) {
            m_timer->reset();
            m_cachedElapsedMs.store(0, std::memory_order_relaxed);
            emit taskStopped();
        } else {
            m_timer->stop();
            m_cachedElapsedMs.store(m_timer->elapsedMs(), std::memory_order_relaxed);
            emit taskCompleted();
        }
    }, Qt::QueuedConnection);
}

void ProducerConsumerManager::resetStateLocked()
{
    m_recentProduced.clear();
    m_recentConsumed.clear();
    m_producedCount = 0;
    m_consumedCount = 0;
    m_blockedPushCount = 0;
    m_blockedPopCount = 0;
    m_peakQueueSize = 0;

    m_taskTimeline.resize(m_config.totalTasks);
    for (int i = 0; i < m_taskTimeline.size(); ++i) {
        m_taskTimeline[i] = TaskTraceSnapshot{};
        m_taskTimeline[i].taskId = i;
    }
}
