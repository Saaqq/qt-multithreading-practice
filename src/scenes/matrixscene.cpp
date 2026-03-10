#include "matrixscene.h"
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QSpinBox>
#include <QSlider>
#include <QComboBox>
#include <QAbstractItemView>
#include <QListView>
#include <QPoint>
#include <QPushButton>
#include <QProgressBar>
#include <QGroupBox>
#include <QTableWidget>
#include <QHeaderView>
#include <QDebug>
#include <QMessageBox>
#include <QtConcurrent/QtConcurrent>
#include <random>
#include <memory>
#include "ui/styleSheet.h"

namespace {

class FixedPopupComboBox : public QComboBox
{
public:
    explicit FixedPopupComboBox(QWidget *parent = nullptr)
        : QComboBox(parent)
    {
    }

protected:
    void showPopup() override
    {
        QComboBox::showPopup();
        if (!view()) {
            return;
        }

        QWidget *popup = view()->window();
        if (!popup) {
            return;
        }

        popup->setAttribute(Qt::WA_TranslucentBackground, true);

        const QPoint below = mapToGlobal(QPoint(0, height()));
        popup->move(below);
        popup->raise();
    }
};

} // namespace

MatrixScene::MatrixScene(QWidget *parent)
    : QWidget(parent)
    , m_taskManager(std::make_unique<MatrixTaskManager>(this))
    , m_stdTaskManager(std::make_unique<MatrixStdTaskManager>(this))
    , m_validationWatcher(std::make_unique<QFutureWatcher<MatrixValidation::MatrixValidationReport>>(this))
    , m_currentState(MatrixSceneState::State_Init)
{
    initUI();

    // Qt QThread 后端信号：用于驱动统一的 UI 槽函数。
    connect(m_taskManager.get(), &MatrixTaskManager::taskStarted,
            this, &MatrixScene::onTaskStarted, Qt::QueuedConnection);
    connect(m_taskManager.get(), &MatrixTaskManager::taskCompleted,
            this, &MatrixScene::onTaskCompleted, Qt::QueuedConnection);
    connect(m_taskManager.get(), &MatrixTaskManager::taskStopped,
            this, &MatrixScene::onTaskStopped, Qt::QueuedConnection);
    connect(m_taskManager.get(), &MatrixTaskManager::progressUpdated,
            this, &MatrixScene::onProgressUpdated, Qt::QueuedConnection);
    connect(m_taskManager.get(), &MatrixTaskManager::errorOccurred,
            this, &MatrixScene::onErrorOccurred, Qt::QueuedConnection);

    // 连接计时工具类信号
    connect(m_taskManager.get(), &MatrixTaskManager::timeElapsedUpdated,
            this, &MatrixScene::onTimeElapsedUpdated, Qt::QueuedConnection);

    // std::thread 后端信号：保持与 Qt 后端一致的界面行为。
    connect(m_stdTaskManager.get(), &MatrixStdTaskManager::taskStarted,
            this, &MatrixScene::onTaskStarted, Qt::QueuedConnection);
    connect(m_stdTaskManager.get(), &MatrixStdTaskManager::taskCompleted,
            this, &MatrixScene::onTaskCompleted, Qt::QueuedConnection);
    connect(m_stdTaskManager.get(), &MatrixStdTaskManager::taskStopped,
            this, &MatrixScene::onTaskStopped, Qt::QueuedConnection);
    connect(m_stdTaskManager.get(), &MatrixStdTaskManager::progressUpdated,
            this, &MatrixScene::onProgressUpdated, Qt::QueuedConnection);
    connect(m_stdTaskManager.get(), &MatrixStdTaskManager::errorOccurred,
            this, &MatrixScene::onErrorOccurred, Qt::QueuedConnection);
    connect(m_stdTaskManager.get(), &MatrixStdTaskManager::timeElapsedUpdated,
            this, &MatrixScene::onTimeElapsedUpdated, Qt::QueuedConnection);

    connect(m_validationWatcher.get(), &QFutureWatcher<MatrixValidation::MatrixValidationReport>::finished,
            this, &MatrixScene::onValidationFinished);
}

MatrixScene::~MatrixScene()
{
    qDebug() << "[MatrixScene] Destroying...";
    cleanup();
}

void MatrixScene::cleanup()
{
    qDebug() << "[MatrixScene] Cleanup started";
    ++m_validationEpoch;
    m_validationInProgress = false;
    if (m_taskManager) {
        m_taskManager->cleanup();
    }
    if (m_stdTaskManager) {
        m_stdTaskManager->cleanup();
    }
    qDebug() << "[MatrixScene] Cleanup completed";
}

void MatrixScene::initUI() {
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(15);
    mainLayout->setContentsMargins(20, 20, 20, 20);

    // --- 顶部控制区 ---
    QHBoxLayout *controlLayout = new QHBoxLayout();

    // 创建参数配置分组框
    QGroupBox *paramGroup = new QGroupBox("参数配置");
    // 应用分组框样式
    paramGroup->setStyleSheet(StyleSheet::groupBoxQss());
    QHBoxLayout *paramLayout = new QHBoxLayout(paramGroup);

    // 矩阵规模SpinBox - 传入最小宽度90，使用默认主题色
    m_spinSize = new QSpinBox();
    m_spinSize->setRange(100, 2000);
    m_spinSize->setValue(500);
    m_spinSize->setStyleSheet(StyleSheet::spinBoxQss(100));

    // 线程数量SpinBox - 传入最小宽度70，使用默认主题色
    m_spinThreads = new QSpinBox();
    m_spinThreads->setRange(1, 16);
    m_spinThreads->setValue(4);
    m_spinThreads->setStyleSheet(StyleSheet::spinBoxQss(70));

    m_comboEngine = new FixedPopupComboBox();
    m_comboEngine->addItem("Qt QThread 后端", static_cast<int>(MatrixExecutionEngine::QtQThread));
    m_comboEngine->addItem("C++ std::thread 后端", static_cast<int>(MatrixExecutionEngine::StdThread));
    m_comboEngine->setMinimumWidth(180);
    m_comboEngine->setMaxVisibleItems(8);
    m_comboEngine->setStyleSheet(StyleSheet::comboBoxQss(180));
    auto *comboView = new QListView(m_comboEngine);
    comboView->setUniformItemSizes(true);
    comboView->setFrameShape(QFrame::NoFrame);
    comboView->setWindowFlag(Qt::FramelessWindowHint);
    comboView->setAttribute(Qt::WA_TranslucentBackground, true);
    m_comboEngine->setView(comboView);

    // 自定义主题色示例（可选）：比如用绿色主题
    // QColor customColor(82, 196, 26);
    // m_spinThreads->setStyleSheet(StyleSheet::spinBoxQss(70, customColor));

    // 行延迟滑块 - 应用滑块样式
    m_sliderDelay = new QSlider(Qt::Horizontal);
    m_sliderDelay->setRange(0, 100);
    m_sliderDelay->setValue(0);
    m_sliderDelay->setFixedWidth(180);
    m_sliderDelay->setStyleSheet(StyleSheet::sliderQss());

    // 行延迟数值显示标签
    QLabel *delayValueLabel = new QLabel("0 ms");
    delayValueLabel->setFixedWidth(70);
    delayValueLabel->setAlignment(Qt::AlignCenter);
    delayValueLabel->setStyleSheet(StyleSheet::valueLabelQss());

    // 关联滑块值变化信号
    connect(m_sliderDelay, &QSlider::valueChanged, [=](int value) {
        delayValueLabel->setText(QString("%1 ms").arg(value));
    });

    // 普通标签应用样式
    QLabel *labelSize = new QLabel("矩阵规模:");
    QLabel *labelThreads = new QLabel("线程数量:");
    QLabel *labelEngine = new QLabel("执行引擎:");
    QLabel *labelValidationMode = new QLabel("结果验证:");
    QLabel *labelDelay = new QLabel("行延迟 (ms):");
    labelSize->setStyleSheet(StyleSheet::labelQss());
    labelThreads->setStyleSheet(StyleSheet::labelQss());
    labelEngine->setStyleSheet(StyleSheet::labelQss());
    labelValidationMode->setStyleSheet(StyleSheet::labelQss());
    labelDelay->setStyleSheet(StyleSheet::labelQss());

    m_comboValidation = new FixedPopupComboBox();
    m_comboValidation->addItem("不验证", static_cast<int>(MatrixValidationMode::Disabled));
    m_comboValidation->addItem("验证", static_cast<int>(MatrixValidationMode::Enabled));
    m_comboValidation->setMinimumWidth(120);
    m_comboValidation->setMaxVisibleItems(8);
    m_comboValidation->setStyleSheet(StyleSheet::comboBoxQss(120));
    auto *validationComboView = new QListView(m_comboValidation);
    validationComboView->setUniformItemSizes(true);
    validationComboView->setFrameShape(QFrame::NoFrame);
    validationComboView->setWindowFlag(Qt::FramelessWindowHint);
    validationComboView->setAttribute(Qt::WA_TranslucentBackground, true);
    m_comboValidation->setView(validationComboView);

    // 添加控件到布局
    paramLayout->addWidget(labelSize);
    paramLayout->addWidget(m_spinSize);
    paramLayout->addSpacing(15);
    paramLayout->addWidget(labelThreads);
    paramLayout->addWidget(m_spinThreads);
    paramLayout->addSpacing(15);
    paramLayout->addWidget(labelEngine);
    paramLayout->addWidget(m_comboEngine);
    paramLayout->addSpacing(15);
    paramLayout->addWidget(labelValidationMode);
    paramLayout->addWidget(m_comboValidation);
    paramLayout->addSpacing(15);
    paramLayout->addWidget(labelDelay);
    paramLayout->addWidget(m_sliderDelay);
    paramLayout->addWidget(delayValueLabel);
    paramLayout->addStretch();

    // 布局优化
    paramLayout->setSpacing(0);
    paramLayout->setContentsMargins(20, 15, 20, 15);

    // 按钮组
    QWidget *btnWidget = new QWidget();
    QHBoxLayout *btnLayout = new QHBoxLayout(btnWidget);
    btnLayout->setContentsMargins(0,0,0,0);

    m_btnStart = new QPushButton("▶ 开始计算");
    m_btnStart->setStyleSheet(StyleSheet::startCalcBtnQss());

    m_btnPauseResume = new QPushButton("⏹ 暂停");
    m_btnPauseResume->setEnabled(false);
    m_btnPauseResume->setStyleSheet(StyleSheet::stopCalcBtnQss());

    m_btnReset = new QPushButton("↻ 重置");
    m_btnReset->setStyleSheet(
        "background:#3498db; color:white; padding:10px 25px; "
        "border:none; border-radius:4px; font-weight:bold; font-size:13px;"
        );

    btnLayout->addWidget(m_btnStart);
    btnLayout->addWidget(m_btnPauseResume);
    btnLayout->addWidget(m_btnReset);

    controlLayout->addWidget(paramGroup, 1);
    controlLayout->addWidget(btnWidget);

    // --- 中部统计区 ---
    QGroupBox *statsGroup = new QGroupBox("运行统计");
    statsGroup->setStyleSheet(StyleSheet::groupBoxQss()) ;
    QGridLayout *statsLayout = new QGridLayout(statsGroup);

    statsLayout->addWidget(new QLabel("矩阵维度:"), 0, 0);
    QLabel *lblDim = new QLabel("500 x 500");
    statsLayout->addWidget(lblDim, 0, 1);

    statsLayout->addWidget(new QLabel("耗时:"), 1, 0);
    m_labelTime = new QLabel("0 ms");
    m_labelTime->setStyleSheet("color: #3498db; font-weight: bold; font-size:14px;");
    statsLayout->addWidget(m_labelTime, 1, 1);

    statsLayout->addWidget(new QLabel("状态:"), 2, 0);
    m_labelStatus = new QLabel("就绪");
    m_labelStatus->setStyleSheet("color: green; font-weight: bold;");
    statsLayout->addWidget(m_labelStatus, 2, 1);

    statsLayout->addWidget(new QLabel("验证:"), 3, 0);
    m_labelValidation = new QLabel("未验证");
    m_labelValidation->setStyleSheet("color: #7f8c8d; font-weight: 500;");
    statsLayout->addWidget(m_labelValidation, 3, 1);

    // --- 进度条 ---
    m_progressTotal = new QProgressBar();
    m_progressTotal->setTextVisible(true);
    m_progressTotal->setFormat("总进度：%p%");
    m_progressTotal->setValue(0);
    m_progressTotal->setFixedHeight(25);
    m_progressTotal->setStyleSheet(StyleSheet::progressBarQss());

    // --- 底部线程列表区 ---
    QGroupBox *threadGroup = new QGroupBox("线程运行状态");
    threadGroup->setStyleSheet(StyleSheet::groupBoxQss()) ;

    QVBoxLayout *threadListLayout = new QVBoxLayout(threadGroup);
    threadListLayout->setSpacing(10);
    threadListLayout->setContentsMargins(10, 14, 10, 10);

    m_threadTable = new QTableWidget(threadGroup);
    m_threadTable->setColumnCount(5);
    m_threadTable->setHorizontalHeaderLabels({"线程", "进度", "明细", "状态", "控制"});
    m_threadTable->setAlternatingRowColors(true);
    m_threadTable->setSelectionMode(QAbstractItemView::NoSelection);
    m_threadTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_threadTable->setFocusPolicy(Qt::NoFocus);
    m_threadTable->setShowGrid(false);
    m_threadTable->setWordWrap(false);
    m_threadTable->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_threadTable->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_threadTable->verticalHeader()->setVisible(false);
    m_threadTable->verticalHeader()->setDefaultSectionSize(38);
    m_threadTable->horizontalHeader()->setFixedHeight(34);
    m_threadTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_threadTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_threadTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_threadTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_threadTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_threadTable->setStyleSheet(StyleSheet::threadStatusTableQss());

    threadListLayout->addWidget(m_threadTable, 1);

    // 组装主布局
    mainLayout->addLayout(controlLayout);
    mainLayout->addWidget(statsGroup);
    mainLayout->addWidget(m_progressTotal);
    mainLayout->addWidget(threadGroup, 1);

    // 信号连接
    connect(m_btnStart, &QPushButton::clicked, this, &MatrixScene::onStartClicked);
    connect(m_btnPauseResume, &QPushButton::clicked, this, &MatrixScene::onPauseResumeClicked);
    connect(m_btnReset, &QPushButton::clicked, this, &MatrixScene::onResetClicked);

    connect(m_spinSize, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [=](int v){
                // m_labalDim->setText(QString("%1 x %1").arg(v));
                lblDim->setText(QString("%1 x %1").arg(v));
            });

}

//创建线程状态行 UI
void MatrixScene::createThreadRows(int threadCount)
{
    qDebug() << "[MatrixScene] Creating" << threadCount << "thread rows";

    if (!m_threadTable) {
        qWarning() << "[MatrixScene] Thread table not initialized";
        return;
    }

    // 1. 清理旧的线程行
    m_threadRows.clear();

    m_threadTable->clearContents();
    m_threadTable->setRowCount(threadCount);

    // 2. 创建新的线程行
    for (int i = 0; i < threadCount; ++i) {
        ThreadStatusRow row;

        // 进度条
        row.progressBar = new QProgressBar();
        row.progressBar->setRange(0, 100);
        row.progressBar->setValue(0);
        row.progressBar->setFormat("%p%");
        row.progressBar->setFixedHeight(18);
        row.progressBar->setStyleSheet(StyleSheet::progressBarQss());

        auto *threadItem = new QTableWidgetItem(QString("线程 %1").arg(i + 1));
        auto *detailItem = new QTableWidgetItem("0 / 0 行");
        auto *statusItem = new QTableWidgetItem("等待");
        row.controlButton = new QPushButton("暂停", m_threadTable);
        row.controlButton->setEnabled(false);
        row.controlButton->setCursor(Qt::PointingHandCursor);
        connect(row.controlButton, &QPushButton::clicked, this, [this, i]() {
            if (i < 0 || i >= m_threadRows.size()) {
                return;
            }
            auto &r = m_threadRows[i];
            const bool nextPause = !r.pausedByUser;
            if (!activeSetWorkerPaused(i, nextPause)) {
                return;
            }
            r.pausedByUser = nextPause;
            if (r.controlButton) {
                r.controlButton->setText(nextPause ? "继续" : "暂停");
            }
            if (m_threadTable->item(i, 3) && !r.finished) {
                m_threadTable->item(i, 3)->setText(nextPause ? "已暂停" : "运行中");
                m_threadTable->item(i, 3)->setForeground(QBrush(QColor(nextPause ? "#b36b00" : "#0d6bcf")));
            }
        });
        threadItem->setTextAlignment(Qt::AlignVCenter | Qt::AlignLeft);
        detailItem->setTextAlignment(Qt::AlignCenter);
        statusItem->setTextAlignment(Qt::AlignCenter);
        statusItem->setForeground(QBrush(QColor("#8893a7")));

        m_threadTable->setItem(i, 0, threadItem);
        m_threadTable->setCellWidget(i, 1, row.progressBar);
        m_threadTable->setItem(i, 2, detailItem);
        m_threadTable->setItem(i, 3, statusItem);
        m_threadTable->setCellWidget(i, 4, row.controlButton);

        row.totalRows = 0;
        row.finished = false;
        row.pausedByUser = false;

        m_threadRows.append(row);
    }

    m_threadTable->resizeRowsToContents();
    qDebug() << "[MatrixScene] Thread rows created, total:" << m_threadRows.size();
}

void MatrixScene::onStartClicked()
{
    // 启动入口：先做状态校验，再准备数据并触发后端任务。
    if (m_validationInProgress) {
        qWarning() << "[MatrixScene] Validation in progress, cannot start new task";
        return;
    }

    if (activeIsRunning()) {
        qWarning() << "[MatrixScene] Cannot start, active backend already running";
        return;
    }

    m_hasErrorState = false;

    const int size = m_spinSize->value();
    const int threads = m_spinThreads->value();
    const int delay = m_sliderDelay->value();

    qDebug() << "[MatrixScene] Start clicked, size:" << size << "threads:" << threads;

    createThreadRows(threads);

    // 线程数发生变化时才重新初始化后端，避免无意义重建。
    if (activeThreadCount() != threads) {
        if (!activeInitialize(threads)) {
            onErrorOccurred("Failed to initialize thread pool");
            return;
        }
    }

    // 任务数据按本轮参数重新生成，避免复用旧矩阵污染结果。
    try {
        m_matrixA  = generateRandomMatrix(size, 1.0, 5.0, 0);
        m_matrixB  = generateRandomMatrix(size, 1.0, 5.0, 0);
        m_matrixC = std::make_shared<Matrix>(size, std::vector<double>(size, 0.0));
    } catch (const std::bad_alloc &) {
        onErrorOccurred("Failed to allocate matrix memory");
        return;
    }

    m_validationInProgress = false;
    ++m_validationEpoch;
    m_labelValidation->setText(selectedValidationMode() == MatrixValidationMode::Enabled ? "待验证" : "未验证");
    m_labelValidation->setStyleSheet("color: #7f8c8d; font-weight: 500;");

    // 数据准备成功后再切到运行态。
    if (!activeStartTask(m_matrixA, m_matrixB, m_matrixC, delay)) {
        onErrorOccurred("Failed to start task");
        return;
    }

    // 界面显示为暂停按钮
    updateUIState(MatrixSceneState::State_Testing);
}

void MatrixScene::onPauseResumeClicked()
{
    if (activeIsPaused()) {
        // 当前暂停 → 恢复
        activeResume();
        updateUIState(MatrixSceneState::State_Testing);
    } else if (activeIsRunning()) {
        // 当前运行 → 暂停
        activePause();
        updateUIState(MatrixSceneState::State_Testing_Paused);
    }
}


void MatrixScene::onResetClicked()
{
    // 重置需要使当前验证结果失效，防止旧异步回调覆盖新状态。
    ++m_validationEpoch;
    m_validationInProgress = false;
    m_hasErrorState = false;
    if (activeIsRunning() || activeIsPaused()) {
        activeReset();
    }
    resetUI();
}

void MatrixScene::onTaskStarted()
{
    qDebug() << "[MatrixScene] onTaskStarted";
    updateUIState(MatrixSceneState::State_Testing);

}

void MatrixScene::onTaskCompleted(/*qint64 elapsedMs*/)
{
    m_hasErrorState = false;
    // 先收敛到完成态，再按配置决定是否进入异步验证阶段。
    updateUIState(MatrixSceneState::State_Testing_Finished);

    // 验证开关关闭时，完成后直接落到“未验证”状态。
    if (selectedValidationMode() == MatrixValidationMode::Disabled) {
        m_labelValidation->setText("未验证");
        m_labelValidation->setStyleSheet("color: #7f8c8d; font-weight: 500;");
        m_labelStatus->setText("计算完成（未验证）");
        return;
    }

    startValidationAsync();
}

void MatrixScene::onTaskStopped()
{
    qDebug() << "[MatrixScene] onTaskStopped";
    if (m_hasErrorState) {
        // 错误已在 onErrorOccurred 中落盘，这里避免被“已停止”状态覆盖。
        return;
    }
    // 停止态不等同于暂停态，回到初始可编辑状态并显示“已停止”。
    updateUIState(MatrixSceneState::State_Init);
    m_labelStatus->setText("已停止");
    m_labelStatus->setStyleSheet("color: #e74c3c; font-weight: bold;");
}

void MatrixScene::onProgressUpdated(int workerId, int currentRow, int totalRows)
{
    // 停止后允许最后一条进度更新进入，用于把 UI 收敛到 100%。
    const bool isLastProgress = (currentRow == totalRows && totalRows > 0);

    if (!activeIsRunning() && !isLastProgress) {
        qDebug() << "[MatrixScene] Not running, ignoring progress";
        return;
    }

    if (isLastProgress) {
        qDebug() << "[MatrixScene] Received LAST progress signal:"
                 << "workerId:" << workerId << "current:" << currentRow << "total:" << totalRows;
    }


    if (workerId < 0 || workerId >= m_threadRows.size()) {
        qWarning() << "[MatrixScene] Invalid workerId:" << workerId
                   << "size:" << m_threadRows.size();
        return;
    }

    auto &row = m_threadRows[workerId];

    // 存储总行数（用于进度计算）
    if (row.totalRows == 0 && totalRows > 0) {
        row.totalRows = totalRows;
    }

    //  确保进度不超过 100%
    const int percent = totalRows > 0 ? qMin(100, (currentRow * 100 / totalRows)) : 0;

    if (row.progressBar) {
        row.progressBar->setValue(percent);
    }
    if (m_threadTable->item(workerId, 2)) {
        m_threadTable->item(workerId, 2)->setText(QString("%1 / %2 行").arg(currentRow).arg(totalRows));
    }

    if (m_threadTable->item(workerId, 3)) {
        auto *statusItem = m_threadTable->item(workerId, 3);
        const bool done = (percent >= 100);
        row.finished = done;
        if (done) {
            statusItem->setText("完成");
            statusItem->setForeground(QBrush(QColor("#1b8f4b")));
            row.pausedByUser = false;
            if (row.controlButton) {
                row.controlButton->setEnabled(false);
                row.controlButton->setText("完成");
            }
        } else if (row.pausedByUser) {
            statusItem->setText("已暂停");
            statusItem->setForeground(QBrush(QColor("#b36b00")));
        } else {
            statusItem->setText("运行中");
            statusItem->setForeground(QBrush(QColor("#0d6bcf")));
        }
    }

    // 总进度按“每线程实际行数”加权，避免小分片线程放大整体进度误差。
    double totalProgress = 0;
    int totalRowsAll = 0;

    for (const auto &r : m_threadRows) {
        if (r.progressBar && r.totalRows > 0) {
            // 使用实际行数加权
            totalProgress += static_cast<double>(r.progressBar->value()) * r.totalRows;
            totalRowsAll += r.totalRows;
        }
    }
    if (totalRowsAll > 0) {
        int finalPercent = static_cast<int>(totalProgress / totalRowsAll + 0.5);  // 四舍五入
        m_progressTotal->setValue(qMin(100, finalPercent));

        // 记录总进度(调试日志)
        if (isLastProgress) {
            qDebug() << "[MatrixScene] Total progress updated to:" << finalPercent << "%";
        }
    }
}

void MatrixScene::onErrorOccurred(const QString &message)
{
    qWarning() << "[MatrixScene] Error:" << message;
    m_hasErrorState = true;
    updateUIState(MatrixSceneState::State_Init);
    m_labelStatus->setText("错误: " + message);
    m_labelStatus->setStyleSheet("color: #e74c3c; font-weight: bold;");

    QMessageBox::warning(this, "计算错误", message);
}

void MatrixScene::updateUIState(MatrixSceneState state)
{
    // 记录当前状态，避免重复更新
    if (m_currentState == state) {
        qDebug() << "当前状态已为" << static_cast<int>(state) << "，无需更新";
        return;
    }

    m_currentState = state;

    // 状态机统一管理：所有可交互控件和状态文本只在这里切换。
    switch (state) {
    case MatrixSceneState::State_Init: {
        // 初始状态：仅启动按钮可用，其他禁用

        m_btnStart->setEnabled(true);
        m_btnStart->setText("▶ 开始计算");

        m_btnPauseResume->setEnabled(false);
        m_btnPauseResume->setText("⏹ 暂停");
        m_btnPauseResume->setStyleSheet(StyleSheet::stopCalcBtnQss());

        m_spinSize->setEnabled(true);
        m_spinThreads->setEnabled(true);
        m_comboEngine->setEnabled(true);
        m_comboValidation->setEnabled(true);
        m_sliderDelay->setEnabled(true);

        m_labelStatus->setText("就绪");
        m_labelStatus->setStyleSheet("color: #7f8c8d; font-weight: bold;");
        m_progressTotal->setValue(0);   // 初始状态，将总进度设为0
        for (auto &row : m_threadRows) {
            if (row.controlButton) {
                row.controlButton->setEnabled(false);
                row.controlButton->setText("暂停");
            }
            row.pausedByUser = false;
            row.finished = false;
        }
        break;
    }
    case MatrixSceneState::State_Testing: {
        // 正在测试：启动禁用，停止/暂停可用，重置禁用
        m_btnStart->setEnabled(false);
        // m_btnStart->setText("▶ 开始计算");

        m_btnPauseResume->setEnabled(true);
        m_btnPauseResume->setText("⏹ 暂停");
        m_btnPauseResume->setStyleSheet(StyleSheet::stopCalcBtnQss());

        m_spinSize->setEnabled(false);
        m_spinThreads->setEnabled(false);
        m_comboEngine->setEnabled(false);
        m_comboValidation->setEnabled(false);
        m_sliderDelay->setEnabled(false);

        m_labelStatus->setText("计算中...");
        m_labelStatus->setStyleSheet("color: #2ecc71; font-weight: bold;");

        for (int i = 0; i < m_threadRows.size(); ++i) {
            auto &row = m_threadRows[i];
            if (row.controlButton && !row.finished) {
                row.controlButton->setEnabled(true);
                row.controlButton->setText(row.pausedByUser ? "继续" : "暂停");
            }
            if (m_threadTable && m_threadTable->item(i, 3) && !row.finished) {
                if (row.pausedByUser) {
                    m_threadTable->item(i, 3)->setText("已暂停");
                    m_threadTable->item(i, 3)->setForeground(QBrush(QColor("#b36b00")));
                } else {
                    m_threadTable->item(i, 3)->setText("运行中");
                    m_threadTable->item(i, 3)->setForeground(QBrush(QColor("#0d6bcf")));
                }
            }
        }

        break;
    }
    case MatrixSceneState::State_Testing_Paused: {
        // 测试暂停：启动禁用，停止可用，暂停按钮文本改为"继续计算"，重置可用
        m_btnStart->setEnabled(false);
        // m_btnStart->setText("▶ 开始计算");

        m_btnPauseResume->setEnabled(true);
        m_btnPauseResume->setText("▶ 继续计算");
        m_btnPauseResume->setStyleSheet(StyleSheet::resumeCalcBtnQss());

        m_spinSize->setEnabled(false);
        m_spinThreads->setEnabled(false);
        m_comboEngine->setEnabled(false);
        m_comboValidation->setEnabled(false);
        m_sliderDelay->setEnabled(false);

        m_labelStatus->setText("已暂停");
        m_labelStatus->setStyleSheet("color: #e74c3c; font-weight: bold;");

        for (auto &row : m_threadRows) {
            if (row.controlButton && !row.finished) {
                row.controlButton->setEnabled(false);
            }
        }

        break;
    }
    case MatrixSceneState::State_Testing_Finished: {
        // 测试完成：恢复初始态，同时设置总进度为100
        m_btnStart->setEnabled(true);
        // m_btnStart->setText("▶ 开始计算");

        m_btnPauseResume->setEnabled(false);
        m_btnPauseResume->setText("⏹ 暂停");
        m_btnPauseResume->setStyleSheet(StyleSheet::stopCalcBtnQss());

        m_spinSize->setEnabled(true);
        m_spinThreads->setEnabled(true);
        m_comboEngine->setEnabled(true);
        m_comboValidation->setEnabled(!m_validationInProgress);
        m_sliderDelay->setEnabled(true);

        m_labelStatus->setText("计算完成");
        m_labelStatus->setStyleSheet("color: green; font-weight: bold;");
        m_progressTotal->setValue(100); // 计算完成，将总进度设为100
        for (auto &row : m_threadRows) {
            if (row.controlButton) {
                row.controlButton->setEnabled(false);
                row.controlButton->setText("完成");
            }
        }
        break;
    }
    default:
        qWarning() << "未知的场景状态：" << static_cast<int>(state);
        break;
    }

}

void MatrixScene::resetUI()
{
    // updateUIState(false, true);
    updateUIState(MatrixSceneState::State_Init);

    m_labelTime->setText("0 ms");
    m_labelStatus->setText("已停止");
    m_labelValidation->setText("未验证");
    m_labelValidation->setStyleSheet("color: #7f8c8d; font-weight: 500;");
    // m_progressTotal->setValue(0);

    for (auto &row : m_threadRows) {
        if (row.progressBar) row.progressBar->setValue(0);
        row.totalRows = 0;
        row.finished = false;
        row.pausedByUser = false;
        if (row.controlButton) {
            row.controlButton->setEnabled(false);
            row.controlButton->setText("暂停");
        }
    }

    if (m_threadTable) {
        for (int i = 0; i < m_threadTable->rowCount(); ++i) {
            if (m_threadTable->item(i, 2)) {
                m_threadTable->item(i, 2)->setText("0 / 0 行");
            }
            if (m_threadTable->item(i, 3)) {
                m_threadTable->item(i, 3)->setText("等待");
                m_threadTable->item(i, 3)->setForeground(QBrush(QColor("#8893a7")));
            }
        }
    }

    m_matrixA.reset();
    m_matrixB.reset();
    m_matrixC.reset();
    m_validationInProgress = false;
}

// 耗时更新，刷新UI显示
void MatrixScene::onTimeElapsedUpdated(qint64 elapsedMs)
{
    m_labelTime->setText(QString("%1 ms").arg(elapsedMs));
}


MatrixPtr MatrixScene::generateRandomMatrix(size_t size,
                               int minVal,
                               int maxVal,
                               unsigned int seed) {
    std::mt19937 rng;
    if (seed == 0) {
        std::random_device rd;
        rng.seed(rd());
    } else {
        rng.seed(seed);
    }

    std::uniform_int_distribution<int> dist(minVal, maxVal);

    MatrixPtr matrix = std::make_shared<Matrix>(size, std::vector<double>(size));
    for (size_t i = 0; i < size; ++i) {
        for (size_t j = 0; j < size; ++j) {
            (*matrix)[i][j] = dist(rng);
        }
    }

    return matrix;
}

MatrixValidationMode MatrixScene::selectedValidationMode() const
{
    if (!m_comboValidation) {
        return MatrixValidationMode::Disabled;
    }
    const int value = m_comboValidation->currentData().toInt();
    if (value == static_cast<int>(MatrixValidationMode::Enabled)) {
        return MatrixValidationMode::Enabled;
    }
    return MatrixValidationMode::Disabled;
}

void MatrixScene::startValidationAsync()
{
    // 仅在当前轮次数据有效时发起验证，避免异步线程读取空矩阵。
    if (!m_matrixA || !m_matrixB || !m_matrixC || !m_validationWatcher) {
        m_labelValidation->setText("验证失败：数据无效");
        m_labelValidation->setStyleSheet("color: #e74c3c; font-weight: bold;");
        return;
    }

    m_validationInProgress = true;
    const int epoch = ++m_validationEpoch;
    m_labelStatus->setText("计算完成，验证中...");
    m_labelStatus->setStyleSheet("color: #0d6bcf; font-weight: bold;");
    m_labelValidation->setText("验证中...");
    m_labelValidation->setStyleSheet("color: #0d6bcf; font-weight: 500;");

    m_btnStart->setEnabled(false);
    m_comboValidation->setEnabled(false);

    // 捕获本轮矩阵副本，避免后续重置 UI 时把验证输入提前释放。
    MatrixPtr a = m_matrixA;
    MatrixPtr b = m_matrixB;
    MatrixPtr c = m_matrixC;

    auto future = QtConcurrent::run([a, b, c]() {
        return MatrixValidation::validateFull(*a, *b, *c);
    });
    m_validationWatcher->setProperty("validationEpoch", epoch);
    m_validationWatcher->setFuture(future);
}

void MatrixScene::applyValidationReport(const MatrixValidation::MatrixValidationReport &report)
{
    if (!report.validated) {
        m_labelValidation->setText("未验证");
        m_labelValidation->setStyleSheet("color: #7f8c8d; font-weight: 500;");
        return;
    }

    if (report.passed) {
        m_labelStatus->setText("计算完成（已验证）");
        m_labelStatus->setStyleSheet("color: #1b8f4b; font-weight: bold;");
        m_labelValidation->setText(QString("通过 (%1 ms)").arg(report.elapsedMs));
        m_labelValidation->setStyleSheet("color: #1b8f4b; font-weight: 500;");
    } else {
        m_labelStatus->setText("计算完成（验证失败）");
        m_labelStatus->setStyleSheet("color: #e74c3c; font-weight: bold;");
        m_labelValidation->setText(QString("失败: %1 (%2 ms)").arg(report.message).arg(report.elapsedMs));
        m_labelValidation->setStyleSheet("color: #e74c3c; font-weight: bold;");
    }
}

void MatrixScene::onValidationFinished()
{
    if (!m_validationWatcher) {
        return;
    }

    // 仅处理最新一轮验证结果，旧任务回调直接丢弃。
    const int epoch = m_validationWatcher->property("validationEpoch").toInt();
    if (epoch != m_validationEpoch) {
        return;
    }

    // 到达这里表示当前轮次验证有效，可以安全落盘到 UI。
    m_validationInProgress = false;
    applyValidationReport(m_validationWatcher->result());
    if (!activeIsRunning() && !activeIsPaused()) {
        m_btnStart->setEnabled(true);
        m_comboValidation->setEnabled(true);
    }
}

MatrixExecutionEngine MatrixScene::selectedEngine() const
{
    if (!m_comboEngine) {
        return MatrixExecutionEngine::QtQThread;
    }

    const int value = m_comboEngine->currentData().toInt();
    if (value == static_cast<int>(MatrixExecutionEngine::StdThread)) {
        return MatrixExecutionEngine::StdThread;
    }
    return MatrixExecutionEngine::QtQThread;
}

bool MatrixScene::activeInitialize(int threads)
{
    // 通过统一入口屏蔽后端差异，UI 层不直接依赖具体实现。
    if (selectedEngine() == MatrixExecutionEngine::StdThread) {
        return m_stdTaskManager && m_stdTaskManager->initialize(threads);
    }
    return m_taskManager && m_taskManager->initialize(threads);
}

bool MatrixScene::activeStartTask(const MatrixPtr &matrixA,
                                  const MatrixPtr &matrixB,
                                  const MatrixPtr &matrixC,
                                  int delayMs)
{
    // 后端统一启动入口，保证调用方无需关心线程模型差异。
    if (selectedEngine() == MatrixExecutionEngine::StdThread) {
        return m_stdTaskManager && m_stdTaskManager->startTask(matrixA, matrixB, matrixC, delayMs);
    }
    return m_taskManager && m_taskManager->startTask(matrixA, matrixB, matrixC, delayMs);
}

bool MatrixScene::activeIsRunning() const
{
    if (selectedEngine() == MatrixExecutionEngine::StdThread) {
        return m_stdTaskManager && m_stdTaskManager->isRunning();
    }
    return m_taskManager && m_taskManager->isRunning();
}

bool MatrixScene::activeIsPaused() const
{
    if (selectedEngine() == MatrixExecutionEngine::StdThread) {
        return m_stdTaskManager && m_stdTaskManager->isPaused();
    }
    return m_taskManager && m_taskManager->isPaused();
}

int MatrixScene::activeThreadCount() const
{
    if (selectedEngine() == MatrixExecutionEngine::StdThread) {
        return m_stdTaskManager ? m_stdTaskManager->threadCount() : 0;
    }
    return m_taskManager ? m_taskManager->threadCount() : 0;
}

bool MatrixScene::activeSetWorkerPaused(int workerId, bool paused)
{
    if (selectedEngine() == MatrixExecutionEngine::StdThread) {
        return m_stdTaskManager && m_stdTaskManager->setWorkerPaused(workerId, paused);
    }
    return m_taskManager && m_taskManager->setWorkerPaused(workerId, paused);
}

void MatrixScene::activePause()
{
    if (selectedEngine() == MatrixExecutionEngine::StdThread) {
        if (m_stdTaskManager) {
            m_stdTaskManager->pauseTask();
        }
        return;
    }
    if (m_taskManager) {
        m_taskManager->pauseTask();
    }
}

void MatrixScene::activeResume()
{
    if (selectedEngine() == MatrixExecutionEngine::StdThread) {
        if (m_stdTaskManager) {
            m_stdTaskManager->resumeTask();
        }
        return;
    }
    if (m_taskManager) {
        m_taskManager->resumeTask();
    }
}

void MatrixScene::activeStop()
{
    if (selectedEngine() == MatrixExecutionEngine::StdThread) {
        if (m_stdTaskManager) {
            m_stdTaskManager->stopTask();
        }
        return;
    }
    if (m_taskManager) {
        m_taskManager->stopTask();
    }
}

void MatrixScene::activeReset()
{
    if (selectedEngine() == MatrixExecutionEngine::StdThread) {
        if (m_stdTaskManager) {
            m_stdTaskManager->resetTask();
            m_stdTaskManager->waitForCompletion(2000);
        }
        return;
    }
    if (m_taskManager) {
        m_taskManager->resetTask();
        m_taskManager->waitForCompletion(2000);
    }
}
