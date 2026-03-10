#ifndef PRODUCERCONSUMERMANAGER_H
#define PRODUCERCONSUMERMANAGER_H

#include <QObject>

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "boundedqueue.h"
#include "producerconsumertypes.h"
#include "utils/calctimer.h"

// 生产者-消费者场景核心调度器：
// 负责线程创建、队列调度、状态统计和对 UI 的快照输出。
class ProducerConsumerManager : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(ProducerConsumerManager)

public:
    explicit ProducerConsumerManager(QObject *parent = nullptr);
    ~ProducerConsumerManager() override;

    bool initialize(const ProducerConsumerConfig &config);
    bool start();
    void pause();
    void resume();
    void stop();
    void reset();
    void cleanup();
    bool waitForCompletion(int timeoutMs = 5000);

    bool isRunning() const { return m_isRunning.load(); }
    bool isPaused() const { return m_isPaused.load(); }
    ProducerConsumerSnapshot snapshot() const;

signals:
    void taskStarted();
    void taskCompleted();
    void taskStopped();
    void errorOccurred(const QString &message);
    void timeElapsedUpdated(qint64 elapsedMs);

private:
    // 统一获取运行时间戳。非主线程场景使用缓存值，避免同步阻塞 UI 线程。
    qint64 elapsedMsThreadSafe() const;
    void producerLoop(int producerId);
    void consumerLoop(int consumerId);
    void waitIfPaused();
    void setWorkerState(WorkerRole role, int workerId, WorkerStateKind state, int currentTaskId = -1);
    void incrementWorkerProcessed(WorkerRole role, int workerId);
    void upsertTaskTraceOnCreate(const TaskItem &item);
    void updateTaskTraceQueued(int taskId, qint64 queuedAtMs);
    void updateTaskTraceProcessing(int taskId, int consumerId, qint64 processingAtMs);
    void updateTaskTraceDone(int taskId, int consumerId, qint64 doneAtMs);
    void recordProduced(const TaskItem &item, bool waited);
    void recordConsumed(const TaskItem &item, bool waited);
    void finalizeOnMainThread(bool cancelled);
    void resetStateLocked();

    ProducerConsumerConfig m_config;
    std::unique_ptr<BoundedQueue<TaskItem>> m_queue;
    std::unique_ptr<Utils::CalcTimer> m_timer;

    mutable std::mutex m_stateMutex;
    std::mutex m_pauseMutex;
    std::condition_variable m_pauseCv;

    std::vector<std::thread> m_producers;
    std::vector<std::thread> m_consumers;

    QVector<WorkerSnapshot> m_producerStates;
    QVector<WorkerSnapshot> m_consumerStates;
    QVector<TaskItem> m_recentProduced;
    QVector<TaskItem> m_recentConsumed;
    // 全量任务生命周期缓存，用于生命周期矩阵展示。
    QVector<TaskTraceSnapshot> m_taskTimeline;

    std::atomic<bool> m_isRunning{false};
    std::atomic<bool> m_isPaused{false};
    std::atomic<bool> m_stopRequested{false};
    std::atomic<bool> m_completionSignaled{false};
    // 由定时器信号持续更新，供工作线程无锁读取当前耗时。
    std::atomic<qint64> m_cachedElapsedMs{0};
    std::atomic<int> m_nextTaskId{0};
    std::atomic<int> m_finishedProducers{0};
    std::atomic<int> m_finishedConsumers{0};

    int m_producedCount = 0;
    int m_consumedCount = 0;
    int m_blockedPushCount = 0;
    int m_blockedPopCount = 0;
    int m_peakQueueSize = 0;
};

#endif // PRODUCERCONSUMERMANAGER_H
