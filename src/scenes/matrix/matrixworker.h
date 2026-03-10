#ifndef MATRIXWORKER_H
#define MATRIXWORKER_H

/**
 * @brief 矩阵计算工作单元 (无状态，可复用)
 *
 * 设计原则
 * - 无状态：不持有长期数据，每次任务前重新配置
 * - 线程安全：所有成员变量在任务开始前设置，计算期间只读
 * - 可复用：同一个 Worker 实例可执行多次任务
 */


#include <QObject>
#include <QString>
#include <atomic>

#include "matrixtypes.h"

class MatrixWorker : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(MatrixWorker)


public:

    explicit MatrixWorker(int workerId, QObject *parent = nullptr);
    ~MatrixWorker() override  ;

    // 配置计算任务参数
    void configure(const MatrixPtr &matrixA,
                   const MatrixPtr &matrixB,
                   const MatrixPtr &matrixC,
                   int startRow,
                   int endRow,
                   int colsB,
                   int commonDim,
                   int delayMs = 0);

    int workerId() const { return m_workerId; }


    bool isBusy() const { return m_isBusy.load(); }

private slots:
    // 批次计算的槽函数
    void calculateBatch();

public slots:
    // 核心计算槽函数，将在子线程中执行
    void calculate();

    void stop();

    void reset();               // 重置

    void pause();               // 暂停（保留状态）

    void resume();              // 继续计算（从中断行开始）


signals:

    /// 进度更新 (当前行，总行数)
    void progressUpdated(int currentRow, int totalRows);

    /// 计算完成 (起始行，结束行，是否被取消)
    void calculationCompleted(int workerId, int startRow, int endRow, bool cancelled);

    /// 发生错误
    void errorOccurred(const QString &message);

    /// 通知管理器 Worker 已销毁
    void workerDestroyed(int workerId);

private:

    const int m_workerId;

    // 任务配置
    MatrixPtr m_matrixA;
    MatrixPtr m_matrixB;
    MatrixPtr m_matrixC;
    int m_startRow = 0;
    int m_endRow = 0;
    int m_colsB = 0;
    int m_commonDim = 0;
    int m_delayMs = 0;

    // 状态标志 (原子操作，线程安全)
    std::atomic<bool> m_paused{false};
    std::atomic<bool> m_endRequested{false};
    std::atomic<bool> m_isBusy{false};
    std::atomic<bool> m_isValid{true};  // 有效性标志

    // 边界检查辅助函数
    bool validateData() const;

    int m_currentRow = 0;       // 当前计算到的行号
    int m_processedRows = 0;    // 已处理的总行数
    int m_batchSize = 10;       // 每批计算的行数（可根据需求调整，比如20、50）
};

#endif // MATRIXWORKER_H
