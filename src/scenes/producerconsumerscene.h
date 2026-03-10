#ifndef PRODUCERCONSUMERSCENE_H
#define PRODUCERCONSUMERSCENE_H

#include "core/iscene.h"

#include <QWidget>
#include <QVector>

#include <memory>

#include "producerconsumer/producerconsumermanager.h"

class QLabel;
class QPushButton;
class QProgressBar;
class QSpinBox;
class QTableWidget;
class QTableWidgetItem;
class QTimer;

enum class ProducerConsumerSceneState {
    Init,
    Running,
    Paused,
    Finished
};

// 生产者-消费者教学场景界面：
// 负责参数配置、运行控制和任务生命周期可视化展示。
class ProducerConsumerScene : public QWidget, public IScene
{
    Q_OBJECT

public:
    explicit ProducerConsumerScene(QWidget *parent = nullptr);
    ~ProducerConsumerScene() override;

    QString sceneName() const override { return "生产者-消费者"; }
    QWidget *contentWidget() override { return this; }
    void cleanup() override;

private slots:
    void onStartClicked();
    void onPauseResumeClicked();
    void onResetClicked();
    void onTaskStarted();
    void onTaskCompleted();
    void onTaskStopped();
    void onErrorOccurred(const QString &message);
    void onTimeElapsedUpdated(qint64 elapsedMs);
    void refreshSnapshot();
    void onLifecycleSelectionChanged();

private:
    void initUi();
    // 根据场景状态统一控制控件使能和按钮文案，防止 UI 状态分散修改。
    void updateUiState(ProducerConsumerSceneState state);
    // 将管理器快照映射到所有表格和统计面板。
    void applySnapshot(const ProducerConsumerSnapshot &snapshot);
    void setupTaskFlowTables(int producerCount, int consumerCount);
    static QString taskCellText(const TaskItem &task, bool consumed);
    static void applyTaskCellStyle(QTableWidgetItem *item, TaskStatus status);
    static QString workerStateText(WorkerStateKind state);
    static QString taskStatusText(TaskStatus status);

    std::unique_ptr<ProducerConsumerManager> m_manager;
    QTimer *m_refreshTimer = nullptr;
    ProducerConsumerSceneState m_state = ProducerConsumerSceneState::Init;

    QSpinBox *m_spinProducers = nullptr;
    QSpinBox *m_spinConsumers = nullptr;
    QSpinBox *m_spinCapacity = nullptr;
    QSpinBox *m_spinTasks = nullptr;
    QSpinBox *m_spinProduceDelay = nullptr;
    QSpinBox *m_spinConsumeDelay = nullptr;

    QPushButton *m_btnStart = nullptr;
    QPushButton *m_btnPauseResume = nullptr;
    QPushButton *m_btnReset = nullptr;

    QLabel *m_labelTime = nullptr;
    QLabel *m_labelStatus = nullptr;
    QLabel *m_labelQueue = nullptr;
    QLabel *m_labelProduced = nullptr;
    QLabel *m_labelConsumed = nullptr;
    QLabel *m_labelBlockedPush = nullptr;
    QLabel *m_labelBlockedPop = nullptr;
    QProgressBar *m_progress = nullptr;

    QTableWidget *m_workerTable = nullptr;
    QTableWidget *m_lifecycleTable = nullptr;
    QTableWidget *m_queueTable = nullptr;
    QTableWidget *m_processingTable = nullptr;
    QTableWidget *m_recentProducedTable = nullptr;
    QTableWidget *m_recentConsumedTable = nullptr;

    // 生命周期表增量刷新缓存，避免高频全量重建造成界面卡顿。
    QVector<TaskTraceSnapshot> m_cachedTaskTimeline;
    // 当前选中的任务号，用于跨面板联动高亮。
    int m_selectedTaskId = -1;
};

#endif // PRODUCERCONSUMERSCENE_H
