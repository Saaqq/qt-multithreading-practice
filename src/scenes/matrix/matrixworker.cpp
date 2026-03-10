#include "matrixworker.h"
#include "matrixmultiply.h"

#include <QThread>
#include <QDebug>

// 明确 作用域: 当前 .cpp 文件内可见
namespace {

QString toQString(const std::string &s)
{
    return QString::fromUtf8(s.c_str());
}

} // namespace
MatrixWorker::MatrixWorker(int workerId, QObject *parent)
    : QObject(parent)
    , m_workerId(workerId)
{
    qDebug() << "[MatrixWorker" << m_workerId << "] Created on thread:"
             << QThread::currentThreadId();
}

MatrixWorker::~MatrixWorker()
{
    // 先标记无效再发销毁信号，管理器据此避免继续向该 worker 投递任务。
    qDebug() << "[MatrixWorker" << m_workerId << "] Destroying...";
    m_isValid.store(false);
    emit workerDestroyed(m_workerId);
}

void MatrixWorker::configure(const MatrixPtr &matrixA,
                             const MatrixPtr &matrixB,
                             const MatrixPtr &matrixC,
                             int startRow,
                             int endRow,
                             int colsB,
                             int commonDim,
                             int delayMs)
{
    if (!m_isValid.load()) {
        qWarning() << "[MatrixWorker" << m_workerId << "] Configure rejected, worker invalid";
        return;
    }

    // Accept empty ranges (e.g. threadCount > rows); treated as a no-op task.
    if (startRow > endRow) {
        qWarning() << "[MatrixWorker" << m_workerId << "] Invalid row range:"
                   << startRow << "-" << endRow;
        return;
    }

    // configure 只负责刷新本轮计算上下文，不触发计算动作。
    m_matrixA = matrixA;
    m_matrixB = matrixB;
    m_matrixC = matrixC;
    m_startRow = startRow;
    m_endRow = endRow;
    m_colsB = colsB;
    m_commonDim = commonDim;
    m_delayMs = delayMs;
    m_endRequested.store(false);

    qDebug() << "[MatrixWorker" << m_workerId << "] Configured for rows:"
              << startRow << "-" << endRow;
}

bool MatrixWorker::validateData() const
{
    if (!m_matrixA || !m_matrixB || !m_matrixC) {
        qWarning() << "[MatrixWorker" << m_workerId << "] Null matrix pointer";
        return false;
    }

    if (m_matrixA->empty() || m_matrixB->empty() || m_matrixC->empty()) {
        qWarning() << "[MatrixWorker" << m_workerId << "] Empty matrix";
        return false;
    }

    if (m_startRow < 0 || m_endRow > static_cast<int>(m_matrixA->size())) {
        qWarning() << "[MatrixWorker" << m_workerId << "] Row index out of bounds";
        return false;
    }

    return true;
}

void MatrixWorker::calculate()
{
    // 检查 Worker 有效性
    if (!m_isValid.load()) {
        qWarning() << "[MatrixWorker" << m_workerId << "] Calculate rejected, worker invalid";
        return;
    }

    // 标记为忙碌状态
    m_isBusy.store(true);

    qDebug() << "[MatrixWorker" << m_workerId << "] Starting calculation on thread:"
             << QThread::currentThreadId();

    // Empty range: nothing to do.
    if (m_startRow == m_endRow) {
        m_isBusy.store(false);
        emit progressUpdated(0, 0);
        emit calculationCompleted(m_workerId, m_startRow, m_endRow, false);
        return;
    }

    // 数据验证
    if (!validateData()) {
        emit errorOccurred("Invalid matrix data");
        m_isBusy.store(false);
        return;
    }

    // 初始化批次计算的状态变量
    m_currentRow = m_startRow;       // 从起始行开始
    m_processedRows = 0;             // 已处理行数清零

    // 异步启动第一批计算：把控制权交回事件循环，避免单次槽函数阻塞过久。
    QMetaObject::invokeMethod(this, "calculateBatch", Qt::QueuedConnection);
}

void MatrixWorker::calculateBatch()
{
 // 1. 先检查停止请求（批次开始前优先判断）
    if (m_endRequested.load() || !m_isValid.load()) {
        qDebug() << "[MatrixWorker" << m_workerId << "] Stopped at row" << m_currentRow;
        emit progressUpdated(m_processedRows, m_endRow - m_startRow);
        emit calculationCompleted(m_workerId, m_startRow, m_currentRow, true);

        // 重置状态（彻底停止后清空）
        m_currentRow = m_startRow;
        m_processedRows = 0;
        m_isBusy.store(false);
        return;
    }

    // 检查暂停（暂停时直接返回，不继续计算）；恢复时由 resume() 重新投递批次。
    if (m_paused.load()) {
        qDebug() << "[MatrixWorker" << m_workerId << "] Calculation paused at row" << m_currentRow;
        return;
    }

    const int totalRows = m_endRow - m_startRow;

    // 2. 确定当前批次的结束行（不超过总结束行）
    int batchEnd = qMin(m_currentRow + m_batchSize, m_endRow);

    // 3. 执行当前批次的计算
    for (int i = m_currentRow; i < batchEnd; ++i) {
        // 双重检查：停止/暂停
        if (m_endRequested.load() || !m_isValid.load()) {
            qDebug() << "[MatrixWorker" << m_workerId << "] Stopped at row" << i;
            emit progressUpdated(m_processedRows, totalRows);
            emit calculationCompleted(m_workerId, m_startRow, i, true);
            m_currentRow = m_startRow;
            m_processedRows = 0;
            m_isBusy.store(false);
            return;
        }
        if (m_paused.load()) {
            qDebug() << "[MatrixWorker" << m_workerId << "] Paused at row" << i;
            // 保留当前状态（不重置）
            m_currentRow = i;
            emit progressUpdated(m_processedRows, totalRows);
            return;
        }

        std::string err;
        if (!MatrixOps::multiplyRowSafe(*m_matrixA, *m_matrixB, *m_matrixC, i, m_colsB, m_commonDim, &err)) {
            emit errorOccurred(toQString(err));
            m_isBusy.store(false);
            return;
        }


        // 模拟延迟 (用于演示)
        if (m_delayMs > 0) {
            QThread::msleep(static_cast<ulong>(m_delayMs));
        }

        // 待检查点：当前实现按“每行”发送进度，若矩阵很大可能增加 UI 刷新压力。
        // 保持现状不改逻辑。
        ++m_processedRows;

        emit progressUpdated(m_processedRows, totalRows); // 为了演示效果，每行都发送;

    }

    // 4. 更新当前行号为批次结束行
    m_currentRow = batchEnd;


    // 5. 判断是否需要继续计算下一批
    if (m_currentRow < m_endRow) {
        // 异步调用下一批（核心：交回事件循环）
        QMetaObject::invokeMethod(this, "calculateBatch", Qt::QueuedConnection);
    } else {
        // 6. 所有批次计算完成
        emit progressUpdated(totalRows, totalRows); // 100% 进度
        qDebug() << "[MatrixWorker" << m_workerId << "] Calculation completed";
        emit calculationCompleted(m_workerId, m_startRow, m_endRow, false);

        m_currentRow = m_startRow;
        m_processedRows = 0;
        m_isBusy.store(false);
    }

}

void MatrixWorker::stop()
{
    qDebug() << "[MatrixWorker" << m_workerId << "] begin stop requested";
    if (!m_isValid.load()) {
        return;
    }

    // 标记彻底停止，重置暂停状态
    m_endRequested.store(true);
    const bool wasPaused = m_paused.exchange(false);
 
    // 若当前处于暂停，可能不存在待执行批次；这里补投递一次，保证能走到完成回调。
    if (wasPaused && m_isBusy.load()) {
        QMetaObject::invokeMethod(this, "calculateBatch", Qt::QueuedConnection);
    }
    qDebug() << "[MatrixWorker" << m_workerId << "] end Stop requested";;
}

void MatrixWorker::reset()
{
    qDebug() << "[MatrixWorker" << m_workerId << "] begin reset requested";
    if (!m_isValid.load()) return;

    m_matrixA.reset();
    m_matrixB.reset();
    m_matrixC.reset();
    m_endRequested.store(false);
    m_isBusy.store(false);

    m_paused.store(false);
    qDebug() << "[MatrixWorker" << m_workerId << "] Reset completed";
}

void MatrixWorker::pause()
{
    if (!m_isValid.load() || !m_isBusy.load()) {
        qWarning() << "[MatrixWorker" << m_workerId << "] Pause rejected: worker not running";
        return;
    }
    m_paused.store(true);
    qDebug() << "[MatrixWorker" << m_workerId << "] Paused at row" << m_currentRow;
}


void MatrixWorker::resume()
{
    if (!m_isValid.load()) {
        qWarning() << "[MatrixWorker" << m_workerId << "] Resume rejected: worker invalid";
        return;
    }
    if (!m_isBusy.load()) {
        // qWarning() << "[MatrixWorker" << m_workerId << "] Resume rejected: worker not busy";
        return;
    }
    if (!m_paused.load()) {
        qDebug() << "[MatrixWorker" << m_workerId << "] Resume ignored: not paused";
        return;
    }

    m_paused.store(false);
    qDebug() << "[MatrixWorker" << m_workerId << "] Resuming from row" << m_currentRow;

    // 继续时仅投递一次批次任务，后续链式批次由 calculateBatch 内部驱动。
    QMetaObject::invokeMethod(this, "calculateBatch", Qt::QueuedConnection);
}
