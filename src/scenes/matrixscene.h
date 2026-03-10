#ifndef MATRIXSCENE_H
#define MATRIXSCENE_H


/**
 * @brief 矩阵计算场景
 * 实现截图中的矩阵计算可视化界面
 *
 * - 仅负责 UI 显示和用户交互
 * - 不直接管理线程，委托给 MatrixTaskManager
 */

#include "core/iscene.h"
#include <QObject>
#include <QWidget>
#include <QVector>
#include <QComboBox>
#include <QFutureWatcher>

#include <cstddef>
#include <memory>

#include "matrix/matrixworker.h"
#include "matrix/matrixtaskmanager.h"
#include "matrix/matrixstdtaskmanager.h"
#include "matrix/matrixvalidation.h"

// 前向声明 UI 控件
class QLabel;
class QSpinBox;
class QSlider;
class QPushButton;
class QProgressBar;
class QTableWidget;

// 动态生成的线程状态行
struct ThreadStatusRow {
    QProgressBar *progressBar = nullptr;
    QPushButton *controlButton = nullptr;
    int totalRows = 0;
    bool finished = false;
    bool pausedByUser = false;
};

enum class MatrixSceneState {
    State_Init,             // 初始状态
    State_Testing,          // 正在测试
    State_Testing_Paused,   // 测试暂停
    State_Testing_Finished  // 完成测试
};

enum class MatrixExecutionEngine {
    QtQThread,
    StdThread,
};

enum class MatrixValidationMode {
    Disabled,
    Enabled,
};

class MatrixScene : public QWidget, public IScene
{
    Q_OBJECT
public:
    explicit MatrixScene(QWidget *parent = nullptr);
    ~MatrixScene();

    // IScene 接口实现
    QString sceneName() const override { return "矩阵计算任务"; }
    QWidget* contentWidget() override { return this; }
    void cleanup() override;

private slots:
    void onStartClicked();
    void onPauseResumeClicked();
    void onResetClicked();

    void onTaskStarted();
    void onTaskCompleted(/*qint64 elapsedMs*/);
    void onTaskStopped();
    void onProgressUpdated(int workerId, int currentRow, int totalRows);
    void onErrorOccurred(const QString &message);
    void onValidationFinished();

    // 添加耗时更新槽函数
    void onTimeElapsedUpdated(qint64 elapsedMs);
private:
    // 初始化并组装整个场景界面，包含参数区、统计区和线程状态区。
    void initUI();
    // 根据场景状态统一更新按钮使能与文案，避免状态更新分散在多个槽函数中。
    void updateUIState(MatrixSceneState state);
    void resetUI();
    // 根据线程数量重建线程状态行。
    void createThreadRows(int threadCount);
    MatrixValidationMode selectedValidationMode() const;
    // 异步执行结果验证，避免在主线程做大矩阵比对。
    void startValidationAsync();
    void applyValidationReport(const MatrixValidation::MatrixValidationReport &report);
    MatrixExecutionEngine selectedEngine() const;
    bool activeInitialize(int threads);
    bool activeStartTask(const MatrixPtr &matrixA, const MatrixPtr &matrixB, const MatrixPtr &matrixC, int delayMs);
    bool activeIsRunning() const;
    bool activeIsPaused() const;
    int activeThreadCount() const;
    bool activeSetWorkerPaused(int workerId, bool paused);
    void activePause();
    void activeResume();
    void activeStop();
    void activeReset();

    // UI 组件
    MatrixSceneState m_currentState;         // 当前场景状态
    QSpinBox *m_spinSize;
    QSpinBox *m_spinThreads;
    QSlider *m_sliderDelay;
    QComboBox *m_comboEngine;
    QComboBox *m_comboValidation;
    QLabel *m_labelTime;
    QLabel *m_labelStatus;
    QLabel *m_labelValidation;
    QProgressBar *m_progressTotal;
    QPushButton *m_btnStart;
    QPushButton *m_btnPauseResume;
    QPushButton *m_btnReset;

    // 线程状态布局
    QTableWidget *m_threadTable = nullptr;
    QVector<ThreadStatusRow> m_threadRows;

    // 双后端任务管理器：Qt QThread 与 std::thread 二选一运行。
    std::unique_ptr<MatrixTaskManager> m_taskManager;
    std::unique_ptr<MatrixStdTaskManager> m_stdTaskManager;
    std::unique_ptr<QFutureWatcher<MatrixValidation::MatrixValidationReport>> m_validationWatcher;


    // 当前计算使用的矩阵缓存，验证流程直接复用该批数据。
    MatrixPtr m_matrixA;
    MatrixPtr m_matrixB;
    MatrixPtr m_matrixC;
    bool m_validationInProgress = false;
    int m_validationEpoch = 0;
    bool m_hasErrorState = false;


private:


    /**
 * 随机生成一个矩阵
 * @param size 矩阵维度 (size x size)
 * @param minVal 随机数最小值（包含）
 * @param maxVal 随机数最大值（不包含）
 * @param seed 随机种子，0 表示使用随机设备生成
 * @return 生成的矩阵指针
 */
    MatrixPtr generateRandomMatrix(size_t size,
                                   int minVal = 0,
                                   int maxVal = 10,
                                   unsigned int seed = 0);

};

#endif // MATRIXSCENE_H
