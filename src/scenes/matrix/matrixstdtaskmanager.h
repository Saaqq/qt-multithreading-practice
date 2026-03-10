#ifndef MATRIXSTDTASKMANAGER_H
#define MATRIXSTDTASKMANAGER_H

#include <QObject>

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "matrixtypes.h"
#include "utils/calctimer.h"

// std::thread 后端矩阵任务调度器：
// 负责线程分片执行、暂停恢复协作和主线程状态回收。
class MatrixStdTaskManager : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(MatrixStdTaskManager)

public:
    explicit MatrixStdTaskManager(QObject *parent = nullptr);
    ~MatrixStdTaskManager() override;

    bool initialize(int threadCount);
    bool startTask(const MatrixPtr &matrixA,
                   const MatrixPtr &matrixB,
                   const MatrixPtr &matrixC,
                   int delayMs = 0);

    void stopTask();
    void pauseTask();
    void resumeTask();
    void resetTask();
    void cleanup();
    bool waitForCompletion(int timeoutMs = 5000);
    bool setWorkerPaused(int workerId, bool paused);
    bool isWorkerPaused(int workerId) const;

    bool isRunning() const { return m_isRunning.load(); }
    bool isPaused() const { return m_isPaused.load(); }
    int threadCount() const { return m_threadCount.load(); }

signals:
    void taskStarted();
    void taskCompleted();
    void taskStopped();
    void progressUpdated(int workerId, int currentRow, int totalRows);
    void errorOccurred(const QString &message);
    void timeElapsedUpdated(qint64 elapsedMs);

private:
    struct WorkerRange {
        int startRow = 0;
        int endRow = 0;
    };

    // join 所有工作线程，确保资源可安全复位。
    void joinThreads();
    // 单个 worker 完成时做计数汇总，必要时触发全局收尾。
    void finishWorker(int workerId, bool cancelled);
    // 统一在主线程结束任务并发出完成/停止信号。
    void finalizeTaskOnMainThread();
    static void distributeWork(int matrixSize, int threadCount,
                               int &rowsPerThread, int &remainder);

    std::vector<std::thread> m_threads;
    std::vector<WorkerRange> m_ranges;
    std::vector<bool> m_workerPausedByUser;

    MatrixPtr m_matrixA;
    MatrixPtr m_matrixB;
    MatrixPtr m_matrixC;

    std::unique_ptr<Utils::CalcTimer> m_timer;

    mutable std::mutex m_mutex;
    std::condition_variable m_pauseCv;

    std::atomic<int> m_threadCount{0};
    std::atomic<bool> m_isRunning{false};
    std::atomic<bool> m_isPaused{false};
    std::atomic<bool> m_stopRequested{false};
    std::atomic<bool> m_anyCancelled{false};
    std::atomic<int> m_activeWorkers{0};
    std::atomic<int> m_completedWorkers{0};
};

#endif // MATRIXSTDTASKMANAGER_H
