#include "matrixtaskmanager.h"
#include <QDebug>
#include <QThread>
#include <QCoreApplication>

MatrixTaskManager::MatrixTaskManager(QObject *parent)
    : QObject(parent)
    , m_timer(std::make_unique<Utils::CalcTimer>(this, 100)) // 100ms刷新
{
    // 计时器信号只用于 UI 展示，不参与任务结束判定。
    qDebug() << "[TaskManager] Created on thread:" << QThread::currentThreadId();

    connect(m_timer.get(), &Utils::CalcTimer::elapsedUpdated,
            this, &MatrixTaskManager::timeElapsedUpdated, Qt::QueuedConnection);
}

MatrixTaskManager::~MatrixTaskManager()
{
    qDebug() << "[TaskManager] Destroying...";
    cleanup();
}

bool MatrixTaskManager::initialize(int threadCount)
{
    if (threadCount <= 0) {
        qWarning() << "[TaskManager] Invalid thread count:" << threadCount;
        return false;
    }

    // 先清理旧资源，避免重复初始化导致悬挂线程或旧 worker 残留。
    cleanup();

    m_workers.reserve(threadCount);
    m_workerPausedByUser = QVector<bool>(threadCount, false);

    // 创建 worker 线程与 worker 对象，并建立完整信号链路。
    for (int i = 0; i < threadCount; ++i) {
        WorkerContext ctx;
        ctx.workerId = i;

        ctx.thread = new QThread(this);
        ctx.thread->setObjectName(QString("MatrixWorker-%1").arg(i));

        ctx.worker = new MatrixWorker(i);

        // 先 moveToThread 再 start，确保后续槽函数在目标线程执行。
        ctx.worker->moveToThread(ctx.thread);

        // 统一使用 QueuedConnection，跨线程信号由事件队列串行投递。
        connect(ctx.worker.data(), &MatrixWorker::progressUpdated,
                this, &MatrixTaskManager::onWorkerProgress,
                Qt::QueuedConnection);

        connect(ctx.worker.data(), &MatrixWorker::calculationCompleted,
                this, &MatrixTaskManager::onWorkerCompleted,
                Qt::QueuedConnection);

        connect(ctx.worker.data(), &MatrixWorker::errorOccurred,
                this, &MatrixTaskManager::onWorkerError,
                Qt::QueuedConnection);

        connect(ctx.worker.data(), &MatrixWorker::workerDestroyed,
                this, &MatrixTaskManager::onWorkerDestroyed,
                Qt::QueuedConnection);

        connect(this, &MatrixTaskManager::pauseCalSignal,
                ctx.worker, &MatrixWorker::pause,
                Qt::QueuedConnection);

         connect(this, &MatrixTaskManager::stopCalSignal,
                 ctx.worker, &MatrixWorker::stop,
                 Qt::QueuedConnection);

         // 线程结束后延迟销毁 worker，避免正在处理事件时直接析构。
         connect(ctx.thread.data(), &QThread::finished,
                 ctx.worker.data(), &MatrixWorker::deleteLater);

        ctx.thread->start();
        m_workers.append(ctx);

        qDebug() << "[MatrixTaskManager] Worker" << i << "initialized";
    }

    return true;
}

bool MatrixTaskManager::validateWorkerContext(const WorkerContext &ctx) const
{
    // 检查 QPointer 是否有效
    if (ctx.thread.isNull() || ctx.worker.isNull()) {
        return false;
    }
    // 检查对象是否已被销毁
    if (!ctx.thread.data() || !ctx.worker.data()) {
        return false;
    }
    return true;
}

void MatrixTaskManager::distributeWork(int matrixSize, int threadCount,
                                       int &rowsPerThread, int &remainder)
{
    rowsPerThread = matrixSize / threadCount;
    remainder = matrixSize % threadCount;
}

bool MatrixTaskManager::startTask(const MatrixPtr &matrixA,
                                  const MatrixPtr &matrixB,
                                  const MatrixPtr &matrixC,
                                  int delayMs)
{
    // 启动流程：状态检查 -> 分片配置 -> 统一触发 worker 计算。
    if (m_isRunning.load()) {
        qWarning() << "[MatrixTaskManager] Task already running";
        return false;
    }

    if (m_workers.isEmpty()) {
        qWarning() << "[MatrixTaskManager] Not initialized";
        return false;
    }

    if (!matrixA || !matrixB || !matrixC) {
        emit errorOccurred("Invalid matrix data");
        return false;
    }

    const int matrixSize = static_cast<int>(matrixA->size());
    if (matrixSize <= 0) {
        emit errorOccurred("Matrix size is zero");
        return false;
    }
    const int threadCount = m_workers.size();

    // 启动前统一校验 worker 上下文，避免半初始化状态进入计算流程。
    for (const auto &ctx : m_workers) {
        if (!validateWorkerContext(ctx)) {
            qWarning() << "[MatrixTaskManager] Invalid worker context";
            return false;
        }
    }

    int rowsPerThread, remainder;
    distributeWork(matrixSize, threadCount, rowsPerThread, remainder);

    // 先完成任务分片和 worker 配置，再统一触发 calculate。
    int startRow = 0;
    m_activeWorkers.store(threadCount);
    m_anyCancelled.store(false);
    m_workerPausedByUser.fill(false);

    for (int i = 0; i < threadCount; ++i) {
        auto &ctx = m_workers[i];
        int endRow = startRow + rowsPerThread + (i < remainder ? 1 : 0);

        ctx.totalRows = endRow - startRow;
        ctx.completedRows = 0;

        // 在 worker 所属线程执行 configure，遵守 QObject 线程亲和性。
        // 使用 lambda 版本 invokeMethod，避免为 MatrixPtr 额外注册元类型。
        if (validateWorkerContext(ctx) && !ctx.thread.isNull() && ctx.thread.data() && ctx.thread->isRunning()) {
            MatrixPtr a = matrixA;
            MatrixPtr b = matrixB;
            MatrixPtr c = matrixC;
            const int sRow = startRow;
            const int eRow = endRow;
            const int colsB = matrixSize;
            const int commonDim = matrixSize;
            const int d = delayMs;
            QMetaObject::invokeMethod(ctx.worker.data(),
                                      [w = ctx.worker.data(), a, b, c, sRow, eRow, colsB, commonDim, d]() {
                                          if (w) {
                                              w->configure(a, b, c, sRow, eRow, colsB, commonDim, d);
                                          }
                                      },
                                      Qt::BlockingQueuedConnection);
        } else if (validateWorkerContext(ctx)) {
            // 兜底分支：线程未运行时直接配置，尽量保证当前任务可继续启动。
            ctx.worker->configure(matrixA, matrixB, matrixC,
                                  startRow, endRow,
                                  matrixSize, matrixSize,
                                  delayMs);
        }

        startRow = endRow;
    }

    // 所有配置成功后再进入运行态，避免 UI 提前显示“运行中”。
    m_isRunning.store(true);
    m_isPaused.store(false);
    m_completedWorkers.store(0);
    m_timer->start();

    for (auto &ctx : m_workers) {
        if (validateWorkerContext(ctx)) {
            QMetaObject::invokeMethod(ctx.worker.data(), "calculate",
                                      Qt::QueuedConnection);
        }
    }

    emit taskStarted();
    qDebug() << "[MatrixTaskManager] Task started with" << threadCount << "workers";
    return true;
}

void MatrixTaskManager::stopTask()
{
    if (!m_isRunning.load()) {
        return;
    }

    qDebug() << "[MatrixTaskManager] Stop requested";
    m_timer->reset();

    // 广播停止信号，由每个 worker 各自收敛并上报完成。
    emit stopCalSignal();
}

void MatrixTaskManager::resetTask()
{
    qDebug() << "[MatrixTaskManager] reset requested";
    m_timer->reset();
    cleanup();

}

void MatrixTaskManager::pauseTask()
{
    if (!m_isRunning.load() || m_isPaused.load()) {
        return;
    }

    m_isPaused.store(true);
    qDebug() << "[MatrixTaskManager] Pause requested";
    m_timer->pause();

    // 管理器级暂停：广播到所有 worker；单 worker 暂停由 setWorkerPaused 控制。
    emit pauseCalSignal();
}

void MatrixTaskManager::resumeTask()
{
    if (!m_isPaused.load()) {
        return;
    }

    m_isPaused.store(false);
    qDebug() << "[MatrixTaskManager] Resume requested";
    m_timer->resume();

    for (int i = 0; i < m_workers.size(); ++i) {
        if (!m_workerPausedByUser.value(i, false) && validateWorkerContext(m_workers[i])) {
            QMetaObject::invokeMethod(m_workers[i].worker.data(), "resume", Qt::QueuedConnection);
        }
    }
}

bool MatrixTaskManager::setWorkerPaused(int workerId, bool paused)
{
    if (workerId < 0 || workerId >= m_workers.size()) {
        return false;
    }
    auto &ctx = m_workers[workerId];
    if (!validateWorkerContext(ctx)) {
        return false;
    }

    m_workerPausedByUser[workerId] = paused;

    if (paused) {
        QMetaObject::invokeMethod(ctx.worker.data(), "pause", Qt::QueuedConnection);
    } else if (!m_isPaused.load()) {
        QMetaObject::invokeMethod(ctx.worker.data(), "resume", Qt::QueuedConnection);
    }
    return true;
}

bool MatrixTaskManager::isWorkerPaused(int workerId) const
{
    if (workerId < 0 || workerId >= m_workerPausedByUser.size()) {
        return false;
    }
    return m_workerPausedByUser[workerId];
}

bool MatrixTaskManager::waitForCompletion(int timeout)
{
    if (!m_isRunning.load()) {
        return true;
    }

    int elapsed = 0;
    while (m_isRunning.load() && elapsed < timeout) {
        QThread::msleep(100);
        elapsed += 100;
        QCoreApplication::processEvents();
    }

    if (m_isRunning.load()) {
        qWarning() << "[MatrixTaskManager] WaitForCompletion timeout after" << timeout << "ms";
        return false;
    }

    return true;
}

void MatrixTaskManager::cleanup()
{
    qDebug() << "[MatrixTaskManager] Cleanup started, running:" << m_isRunning.load();

    // 先尝试停止运行中任务，避免清理阶段仍有并发写入。
    bool stoppedCleanly = true;
    if (m_isRunning.load()) {
        stopTask();
        stoppedCleanly = waitForCompletion(3000);
    }

    // 在 worker 线程中销毁 worker，再退出并回收线程对象。
    // 若 worker 仍忙，改用异步 deleteLater，避免清理阶段长时间阻塞。
    for (auto &ctx : m_workers) {
        if (validateWorkerContext(ctx) && !ctx.thread.isNull() && ctx.thread.data() && ctx.thread->isRunning()) {
            QPointer<MatrixWorker> w = ctx.worker;

            const bool workerLikelyIdle = stoppedCleanly || (ctx.worker && !ctx.worker->isBusy());
            if (workerLikelyIdle) {
                QMetaObject::invokeMethod(ctx.worker.data(),
                                          [w]() {
                                              if (w) {
                                                  delete w.data();
                                              }
                                          },
                                          Qt::BlockingQueuedConnection);
            } else {
                // Best-effort async delete; the thread shutdown below will also
                // be blocked until the worker returns to the event loop.
                QMetaObject::invokeMethod(ctx.worker.data(), "deleteLater", Qt::QueuedConnection);
            }
        }

        if (!ctx.thread.isNull() && ctx.thread.data()) {
            if (ctx.thread->isRunning()) {
                ctx.thread->quit();
                if (!ctx.thread->wait(1000)) {
                    qWarning() << "[MatrixTaskManager] Thread" << ctx.workerId << "did not finish";
                }
            }
            delete ctx.thread.data();
        }
    }

    // 清空上下文并复位状态，供下一轮 initialize/startTask 复用。
    m_workers.clear();
    m_workerPausedByUser.clear();
    m_timer->reset();
    m_isRunning.store(false);
    m_isPaused.store(false);
    qDebug() << "[MatrixTaskManager] Cleanup completed";
}

void MatrixTaskManager::onWorkerProgress(int currentRow, int totalRows)
{
    auto *sender = qobject_cast<MatrixWorker *>(QObject::sender());
    if (!sender) {
        qWarning() << "[MatrixTaskManager] Progress sender is null";
        return;
    }

    // Allow the very last progress update even if stopping.
    const bool isLast = (currentRow == totalRows && totalRows > 0);
    if (!m_isRunning.load() && !isLast) {
        qDebug() << "[MatrixTaskManager] Progress ignored, not running";
        return;
    }
    emit progressUpdated(sender->workerId(), currentRow, totalRows);
}

void MatrixTaskManager::onWorkerCompleted(int workerID, int startRow, int endRow, bool cancelled)
{
    Q_UNUSED(startRow);
    Q_UNUSED(endRow);


    if (cancelled) {
        m_anyCancelled.store(true);
    }
    const int completed = ++m_completedWorkers;
    const int total = m_activeWorkers.load();

    qDebug() << "[MatrixTaskManager] Worker " << workerID <<" completed:" << completed << "/" << total;

    if (completed >= total) {
        // 仅最后一个 worker 负责收敛任务状态并发送最终信号。
        m_isRunning.store(false);
        m_isPaused.store(false);

        // Stop timer only if it was a normal completion; stopTask() already reset it.
        if (!m_anyCancelled.load()) {
            m_timer->stop();
            emit taskCompleted(/*elapsed*/);
            qDebug() << "[MatrixTaskManager] All workers completed in" << m_timer->elapsedMs() << "ms";
        } else {
            emit taskStopped();
            qDebug() << "[MatrixTaskManager] Task stopped (cancelled workers)";
        }
    }
}

void MatrixTaskManager::onWorkerError(const QString &message)
{
    qWarning() << "[MatrixTaskManager] Error:" << message;
    emit errorOccurred(message);
    m_anyCancelled.store(true);
    // 错误即触发全局停止，由 stopTask() 统一走收尾路径。
    stopTask();
}

void MatrixTaskManager::onWorkerDestroyed(int workerId)
{
    qDebug() << "[MatrixTaskManager] Worker" << workerId << "destroyed";
    // 可以从 m_workers 中移除该 Worker
}
