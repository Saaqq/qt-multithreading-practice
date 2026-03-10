#ifndef MATRIXTASKMANAGER_H
#define MATRIXTASKMANAGER_H

#include <QObject>
#include <QVector>
#include <QThread>
#include <QPointer>  // 【关键】安全指针
#include <memory>
#include <atomic>
#include <QElapsedTimer>
#include "matrixworker.h"
#include "utils/calctimer.h"

// Qt QThread 后端矩阵任务调度器：
// 负责 worker 生命周期、任务分片、状态控制与进度汇总。
class MatrixTaskManager : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(MatrixTaskManager)

public:
    explicit MatrixTaskManager(QObject *parent = nullptr);
    ~MatrixTaskManager() override;

    bool initialize(int threadCount);
    bool startTask(const MatrixPtr &matrixA,
                   const MatrixPtr &matrixB,
                   const MatrixPtr &matrixC,
                   int delayMs = 0);
    void stopTask();
    bool waitForCompletion(int timeout = 5000);
    bool isRunning() const { return m_isRunning.load(); }
    int threadCount() const { return m_workers.size(); }
    bool isPaused() const { return m_isPaused.load(); }
    void cleanup();
    void pauseTask();
    void resumeTask();
    void resetTask();
    bool setWorkerPaused(int workerId, bool paused);
    bool isWorkerPaused(int workerId) const;

signals:
    void taskStarted();
    void taskCompleted(/*qint64 elapsedMs*/);
    void taskStopped();
    void progressUpdated(int workerId, int currentRow, int totalRows);
    void errorOccurred(const QString &message);
    void pauseCalSignal();
    void stopCalSignal();

    void timeElapsedUpdated(qint64 elapsedMs);

private slots:
    void onWorkerProgress(int currentRow, int totalRows);
    void onWorkerCompleted(int workerID, int startRow, int endRow, bool cancelled);
    void onWorkerError(const QString &message);
    void onWorkerDestroyed(int workerId);  // 处理 Worker 销毁

private:
    struct WorkerContext {
        int workerId;
        QPointer<QThread> thread;
        QPointer<MatrixWorker> worker;
        int totalRows = 0;
        int completedRows = 0;
    };

    // 每个 worker 的线程与对象上下文。
    QVector<WorkerContext> m_workers;
    std::atomic<bool> m_isRunning{false}; // 正在运行
    std::atomic<bool> m_isPaused{false}; // 暂停状态
    std::atomic<bool> m_anyCancelled{false};
    std::atomic<int> m_completedWorkers{0};
    std::atomic<int> m_activeWorkers{0};  // 当前任务批次中实际参与的 Worker 数
    QVector<bool> m_workerPausedByUser;


    std::unique_ptr<Utils::CalcTimer> m_timer;

    void distributeWork(int matrixSize, int threadCount,
                        int &rowsPerThread, int &remainder);
    bool validateWorkerContext(const WorkerContext &ctx) const;
};

#endif // MATRIXTASKMANAGER_H
