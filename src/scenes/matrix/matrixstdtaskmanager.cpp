#include "matrixstdtaskmanager.h"

#include <QCoreApplication>
#include <QDebug>
#include <QThread>

#include <algorithm>
#include <chrono>

#include "matrixmultiply.h"

MatrixStdTaskManager::MatrixStdTaskManager(QObject *parent)
    : QObject(parent)
    , m_timer(std::make_unique<Utils::CalcTimer>(this, 100))
{
    connect(m_timer.get(), &Utils::CalcTimer::elapsedUpdated,
            this, &MatrixStdTaskManager::timeElapsedUpdated, Qt::QueuedConnection);
}

MatrixStdTaskManager::~MatrixStdTaskManager()
{
    cleanup();
}

bool MatrixStdTaskManager::initialize(int threadCount)
{
    if (threadCount <= 0) {
        qWarning() << "[MatrixStdTaskManager] Invalid thread count:" << threadCount;
        return false;
    }

    // 初始化前先回收旧线程与状态，确保每轮参数生效且无残留。
    cleanup();

    m_threadCount.store(threadCount);
    m_ranges.assign(static_cast<size_t>(threadCount), WorkerRange{});
    m_workerPausedByUser.assign(static_cast<size_t>(threadCount), false);
    return true;
}

void MatrixStdTaskManager::distributeWork(int matrixSize, int threadCount,
                                          int &rowsPerThread, int &remainder)
{
    rowsPerThread = matrixSize / threadCount;
    remainder = matrixSize % threadCount;
}

bool MatrixStdTaskManager::startTask(const MatrixPtr &matrixA,
                                     const MatrixPtr &matrixB,
                                     const MatrixPtr &matrixC,
                                     int delayMs)
{
    // 启动流程：检查输入 -> 分片 -> 启线程 -> 汇总收尾。
    if (m_isRunning.load()) {
        qWarning() << "[MatrixStdTaskManager] Task already running";
        return false;
    }

    if (!matrixA || !matrixB || !matrixC || matrixA->empty()) {
        emit errorOccurred("Invalid matrix data");
        return false;
    }

    const int configuredThreads = m_threadCount.load();
    if (configuredThreads <= 0) {
        qWarning() << "[MatrixStdTaskManager] Not initialized";
        return false;
    }

    // 确保上一轮线程已完全退出，再复用同一管理器启动新任务。
    joinThreads();

    m_matrixA = matrixA;
    m_matrixB = matrixB;
    m_matrixC = matrixC;

    const int matrixSize = static_cast<int>(matrixA->size());
    int rowsPerThread = 0;
    int remainder = 0;
    distributeWork(matrixSize, configuredThreads, rowsPerThread, remainder);

    m_stopRequested.store(false);
    m_anyCancelled.store(false);
    m_isPaused.store(false);
    m_isRunning.store(true);
    m_completedWorkers.store(0);
    m_activeWorkers.store(configuredThreads);
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_workerPausedByUser.assign(static_cast<size_t>(configuredThreads), false);
    }

    // 预先计算每个 worker 的行范围，线程体只读取自己的切片区间。
    int startRow = 0;
    for (int i = 0; i < configuredThreads; ++i) {
        const int endRow = startRow + rowsPerThread + (i < remainder ? 1 : 0);
        m_ranges[static_cast<size_t>(i)] = WorkerRange{startRow, endRow};
        startRow = endRow;
    }

    const int colsB = matrixSize;
    const int commonDim = matrixSize;
    const int safeDelay = std::max(0, delayMs);

    // 计时仅用于展示，不参与线程同步控制。
    m_timer->start();
    emit taskStarted();

    m_threads.clear();
    m_threads.reserve(static_cast<size_t>(configuredThreads));

    for (int workerId = 0; workerId < configuredThreads; ++workerId) {
        m_threads.emplace_back([this, workerId, colsB, commonDim, safeDelay]() {
            const WorkerRange range = m_ranges[static_cast<size_t>(workerId)];
            const int totalRows = range.endRow - range.startRow;
            int processed = 0;

            if (range.startRow == range.endRow) {
                emit progressUpdated(workerId, 0, 0);
                finishWorker(workerId, false);
                return;
            }

            bool cancelled = false;

            for (int row = range.startRow; row < range.endRow; ++row) {
                if (m_stopRequested.load()) {
                    cancelled = true;
                    break;
                }

                {
                    // 全局暂停与单 worker 暂停共用同一条件变量，统一在这里收敛。
                    std::unique_lock<std::mutex> lock(m_mutex);
                    m_pauseCv.wait(lock, [this, workerId]() {
                        const bool pausedByUser = (workerId >= 0
                                                   && workerId < static_cast<int>(m_workerPausedByUser.size())
                                                   && m_workerPausedByUser[static_cast<size_t>(workerId)]);
                        return (!m_isPaused.load() && !pausedByUser) || m_stopRequested.load();
                    });
                }

                if (m_stopRequested.load()) {
                    cancelled = true;
                    break;
                }

                std::string error;
                if (!MatrixOps::multiplyRowSafe(*m_matrixA, *m_matrixB, *m_matrixC,
                                                row, colsB, commonDim, &error)) {
                    emit errorOccurred(QString::fromUtf8(error.c_str()));
                    m_stopRequested.store(true);
                    m_anyCancelled.store(true);
                    cancelled = true;
                    break;
                }

                if (safeDelay > 0) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(safeDelay));
                }

                ++processed;
                // 待检查点：当前按“每行”上报进度，任务规模大时可能造成 UI 刷新频繁。
                // 保持现状不改逻辑。
                emit progressUpdated(workerId, processed, totalRows);
            }

            // 每个 worker 退出前都上报一次完成状态，由管理器负责最终收尾。
            finishWorker(workerId, cancelled);
        });
    }

    return true;
}

void MatrixStdTaskManager::finishWorker(int workerId, bool cancelled)
{
    if (cancelled) {
        m_anyCancelled.store(true);
    }

    const int completed = ++m_completedWorkers;
    const int total = m_activeWorkers.load();

    qDebug() << "[MatrixStdTaskManager] Worker" << workerId << "completed:" << completed << "/" << total;

    if (completed >= total) {
        // 收尾逻辑统一切回 Qt 主线程，保证 UI 信号发送线程一致。
        QMetaObject::invokeMethod(this, [this]() {
            finalizeTaskOnMainThread();
        }, Qt::QueuedConnection);
    }
}

void MatrixStdTaskManager::finalizeTaskOnMainThread()
{
    if (!m_isRunning.exchange(false)) {
        return;
    }

    m_isPaused.store(false);

    // 统一在主线程发最终状态信号，避免跨线程直接操作 UI。
    if (m_anyCancelled.load()) {
        m_timer->reset();
        emit taskStopped();
    } else {
        m_timer->stop();
        emit taskCompleted();
    }
}

void MatrixStdTaskManager::stopTask()
{
    if (!m_isRunning.load()) {
        return;
    }

    m_stopRequested.store(true);
    m_isPaused.store(false);
    m_anyCancelled.store(true);
    // 唤醒所有可能阻塞在 pause 条件变量上的 worker，保证能及时退出。
    m_pauseCv.notify_all();
}

void MatrixStdTaskManager::pauseTask()
{
    if (!m_isRunning.load() || m_isPaused.load()) {
        return;
    }

    m_isPaused.store(true);
    m_timer->pause();
}

void MatrixStdTaskManager::resumeTask()
{
    if (!m_isPaused.load()) {
        return;
    }

    m_isPaused.store(false);
    m_timer->resume();
    m_pauseCv.notify_all();
}

bool MatrixStdTaskManager::setWorkerPaused(int workerId, bool paused)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (workerId < 0 || workerId >= static_cast<int>(m_workerPausedByUser.size())) {
        return false;
    }

    m_workerPausedByUser[static_cast<size_t>(workerId)] = paused;
    if (!paused) {
        m_pauseCv.notify_all();
    }
    return true;
}

bool MatrixStdTaskManager::isWorkerPaused(int workerId) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (workerId < 0 || workerId >= static_cast<int>(m_workerPausedByUser.size())) {
        return false;
    }
    return m_workerPausedByUser[static_cast<size_t>(workerId)];
}

void MatrixStdTaskManager::joinThreads()
{
    for (std::thread &t : m_threads) {
        if (t.joinable()) {
            t.join();
        }
    }
    m_threads.clear();
}

void MatrixStdTaskManager::cleanup()
{
    // 清理顺序：先停任务，再 join 线程，最后重置状态与数据。
    stopTask();
    joinThreads();

    m_timer->reset();
    m_isRunning.store(false);
    m_isPaused.store(false);
    m_stopRequested.store(false);
    m_anyCancelled.store(false);
    m_completedWorkers.store(0);
    m_activeWorkers.store(0);

    m_matrixA.reset();
    m_matrixB.reset();
    m_matrixC.reset();
    m_workerPausedByUser.clear();
}

void MatrixStdTaskManager::resetTask()
{
    stopTask();
    waitForCompletion(5000);
    joinThreads();
    m_timer->reset();
}

bool MatrixStdTaskManager::waitForCompletion(int timeoutMs)
{
    int elapsed = 0;
    while (m_isRunning.load() && elapsed < timeoutMs) {
        QThread::msleep(50);
        elapsed += 50;
        QCoreApplication::processEvents();
    }
    return !m_isRunning.load();
}
