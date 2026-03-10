#include "producerconsumerscene.h"

#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTimer>
#include <QVBoxLayout>

#include "ui/styleSheet.h"

namespace {
// 用于判断生命周期行是否变化，避免高频刷新时重复写入表格单元。
bool sameTrace(const TaskTraceSnapshot &a, const TaskTraceSnapshot &b)
{
    return a.taskId == b.taskId
        && a.producerId == b.producerId
        && a.consumerId == b.consumerId
        && a.status == b.status
        && a.createdAtMs == b.createdAtMs
        && a.queuedAtMs == b.queuedAtMs
        && a.processingAtMs == b.processingAtMs
        && a.doneAtMs == b.doneAtMs;
}

void markTaskId(QTableWidgetItem *item, int taskId)
{
    if (!item) {
        return;
    }
    item->setData(Qt::UserRole, taskId);
}

void markTaskIdList(QTableWidgetItem *item, const QVector<int> &taskIds)
{
    if (!item) {
        return;
    }
    QVariantList ids;
    ids.reserve(taskIds.size());
    for (int id : taskIds) {
        ids << id;
    }
    item->setData(Qt::UserRole + 1, ids);
}

bool itemContainsTaskId(const QTableWidgetItem *item, int taskId)
{
    if (!item || taskId < 0) {
        return false;
    }

    const QVariant one = item->data(Qt::UserRole);
    if (one.isValid() && one.toInt() == taskId) {
        return true;
    }

    const QVariant many = item->data(Qt::UserRole + 1);
    if (many.isValid()) {
        const QVariantList ids = many.toList();
        for (const QVariant &id : ids) {
            if (id.toInt() == taskId) {
                return true;
            }
        }
    }

    return false;
}

void applyTaskFocusToTable(QTableWidget *table, int taskId)
{
    if (!table) {
        return;
    }

    for (int r = 0; r < table->rowCount(); ++r) {
        for (int c = 0; c < table->columnCount(); ++c) {
            QTableWidgetItem *item = table->item(r, c);
            if (!item) {
                continue;
            }
            QFont f = item->font();
            const bool focused = itemContainsTaskId(item, taskId);
            f.setBold(focused);
            item->setFont(f);
        }
    }
}
}

ProducerConsumerScene::ProducerConsumerScene(QWidget *parent)
    : QWidget(parent)
    , m_manager(std::make_unique<ProducerConsumerManager>(this))
{
    initUi();

    // 管理器运行态信号统一转到界面槽函数，保证 UI 状态切换集中处理。
    connect(m_manager.get(), &ProducerConsumerManager::taskStarted,
            this, &ProducerConsumerScene::onTaskStarted, Qt::QueuedConnection);
    connect(m_manager.get(), &ProducerConsumerManager::taskCompleted,
            this, &ProducerConsumerScene::onTaskCompleted, Qt::QueuedConnection);
    connect(m_manager.get(), &ProducerConsumerManager::taskStopped,
            this, &ProducerConsumerScene::onTaskStopped, Qt::QueuedConnection);
    connect(m_manager.get(), &ProducerConsumerManager::errorOccurred,
            this, &ProducerConsumerScene::onErrorOccurred, Qt::QueuedConnection);
    connect(m_manager.get(), &ProducerConsumerManager::timeElapsedUpdated,
            this, &ProducerConsumerScene::onTimeElapsedUpdated, Qt::QueuedConnection);
}

ProducerConsumerScene::~ProducerConsumerScene()
{
    cleanup();
}

void ProducerConsumerScene::cleanup()
{
    // 页面销毁前先停轮询再清理管理器，避免销毁后仍有异步回调触发。
    if (m_refreshTimer) {
        m_refreshTimer->stop();
    }
    if (m_manager) {
        m_manager->cleanup();
    }
}

void ProducerConsumerScene::initUi()
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(12, 12, 12, 12);
    mainLayout->setSpacing(8);

    auto *paramGroup = new QGroupBox("参数配置");
    paramGroup->setStyleSheet(StyleSheet::groupBoxQss());
    auto *paramLayout = new QGridLayout(paramGroup);
    paramLayout->setVerticalSpacing(6);
    paramLayout->setHorizontalSpacing(8);

    m_spinProducers = new QSpinBox(this);
    m_spinConsumers = new QSpinBox(this);
    m_spinCapacity = new QSpinBox(this);
    m_spinTasks = new QSpinBox(this);
    m_spinProduceDelay = new QSpinBox(this);
    m_spinConsumeDelay = new QSpinBox(this);

    for (QSpinBox *spin : {m_spinProducers, m_spinConsumers, m_spinCapacity, m_spinTasks, m_spinProduceDelay, m_spinConsumeDelay}) {
        spin->setStyleSheet(StyleSheet::spinBoxQss(84));
    }

    m_spinProducers->setRange(1, 8);
    m_spinConsumers->setRange(1, 8);
    m_spinCapacity->setRange(1, 64);
    m_spinTasks->setRange(10, 5000);
    m_spinProduceDelay->setRange(0, 2000);
    m_spinConsumeDelay->setRange(0, 2000);

    m_spinProducers->setValue(2);
    m_spinConsumers->setValue(2);
    m_spinCapacity->setValue(8);
    m_spinTasks->setValue(60);
    m_spinProduceDelay->setValue(20);
    m_spinConsumeDelay->setValue(40);

    const QString labelQss = StyleSheet::labelQss();
    auto addField = [paramLayout, labelQss](int row, int col, const QString &text, QWidget *editor) {
        auto *label = new QLabel(text);
        label->setStyleSheet(labelQss);
        paramLayout->addWidget(label, row, col);
        paramLayout->addWidget(editor, row, col + 1);
    };
    addField(0, 0, "任务总数(10-5000):", m_spinTasks);
    addField(0, 2, "队列容量(1-64):", m_spinCapacity);
    addField(1, 0, "生产者数(1-8):", m_spinProducers);
    addField(1, 2, "生产延迟ms(0-2000):", m_spinProduceDelay);
    addField(2, 0, "消费者数(1-8):", m_spinConsumers);
    addField(2, 2, "消费延迟ms(0-2000):", m_spinConsumeDelay);
    paramLayout->setColumnStretch(4, 1);

    auto *buttonRow = new QWidget(this);
    auto *buttonLayout = new QHBoxLayout(buttonRow);
    buttonLayout->setContentsMargins(0, 0, 0, 0);
    buttonLayout->setSpacing(10);

    m_btnStart = new QPushButton("▶ 开始", this);
    m_btnPauseResume = new QPushButton("⏸ 暂停", this);
    m_btnReset = new QPushButton("↻ 重置", this);
    m_btnStart->setStyleSheet(StyleSheet::startCalcBtnQss());
    m_btnPauseResume->setStyleSheet(StyleSheet::stopCalcBtnQss());
    m_btnReset->setStyleSheet(StyleSheet::resumeCalcBtnQss());
    m_btnPauseResume->setEnabled(false);

    buttonLayout->addWidget(m_btnStart);
    buttonLayout->addWidget(m_btnPauseResume);
    buttonLayout->addWidget(m_btnReset);
    buttonLayout->addStretch();

    auto *statsGroup = new QGroupBox("运行统计（实时）");
    statsGroup->setObjectName("runtimeStatsGroup");
    statsGroup->setStyleSheet(StyleSheet::groupBoxQss()
                              + "QGroupBox#runtimeStatsGroup {"
                                "border: 2px solid #8fb7e8;"
                                "background-color: #f7fbff;"
                              "}"
                              + "QGroupBox#runtimeStatsGroup::title {"
                                "color: #0f4c97;"
                                "font-weight: 700;"
                              "}");
    auto *statsLayout = new QGridLayout(statsGroup);
    statsLayout->setVerticalSpacing(6);
    statsLayout->setHorizontalSpacing(8);

    m_labelTime = new QLabel("0 ms", this);
    m_labelStatus = new QLabel("就绪", this);
    m_labelQueue = new QLabel("0 / 0", this);
    m_labelProduced = new QLabel("0", this);
    m_labelConsumed = new QLabel("0", this);
    m_labelBlockedPush = new QLabel("0", this);
    m_labelBlockedPop = new QLabel("0", this);
    m_progress = new QProgressBar(this);
    m_progress->setRange(0, 100);
    m_progress->setFormat("消费进度：%p%");
    m_progress->setStyleSheet(StyleSheet::progressBarQss());
    m_progress->setMinimumHeight(24);

    for (QLabel *value : {m_labelStatus, m_labelTime, m_labelQueue, m_labelProduced,
                          m_labelConsumed, m_labelBlockedPush, m_labelBlockedPop}) {
        value->setAlignment(Qt::AlignCenter);
        value->setMinimumWidth(86);
        value->setStyleSheet("font-weight: 600;"
                             "color: #14324a;"
                             "background: #eef6ff;"
                             "border: 1px solid #c6dbf5;"
                             "border-radius: 4px;"
                             "padding: 2px 6px;");
    }

    int r = 0;
    auto addStat = [statsLayout, this, &r](const QString &name, QLabel *value) {
        const int colBase = (r % 4) < 2 ? 0 : 2;
        const int row = r / 2;
        auto *nameLabel = new QLabel(name, this);
        nameLabel->setStyleSheet("color: #5d6a79; font-size: 12px;");
        statsLayout->addWidget(nameLabel, row, colBase);
        statsLayout->addWidget(value, row, colBase + 1);
        ++r;
    };
    addStat("状态:", m_labelStatus);
    addStat("耗时:", m_labelTime);
    addStat("当前/峰值队列:", m_labelQueue);
    addStat("已生产:", m_labelProduced);
    addStat("已消费:", m_labelConsumed);
    addStat("生产阻塞次数:", m_labelBlockedPush);
    addStat("消费阻塞次数:", m_labelBlockedPop);
    statsLayout->addWidget(m_progress, 4, 0, 1, 4);

    paramGroup->setMaximumHeight(148);
    statsGroup->setMinimumWidth(460);
    statsGroup->setMaximumHeight(168);

    // 主展示区优先给任务链路和线程状态，参数与统计保持紧凑布局。
    auto *detailGroup = new QGroupBox("任务流向与线程状态");
    detailGroup->setStyleSheet(StyleSheet::groupBoxQss());
    auto *detailLayout = new QGridLayout(detailGroup);

    m_workerTable = new QTableWidget(this);
    m_workerTable->setColumnCount(4);
    m_workerTable->setHorizontalHeaderLabels({"角色", "线程", "状态", "当前任务"});
    m_workerTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_workerTable->setSelectionMode(QAbstractItemView::NoSelection);
    m_workerTable->verticalHeader()->setVisible(false);
    m_workerTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_workerTable->setStyleSheet(StyleSheet::threadStatusTableQss());
    m_workerTable->setMinimumHeight(160);
    m_workerTable->setMaximumHeight(180);

    m_lifecycleTable = new QTableWidget(this);
    m_lifecycleTable->setColumnCount(7);
    m_lifecycleTable->setHorizontalHeaderLabels({"任务", "生产者", "创建", "入队", "处理中", "完成", "消费者"});
    m_lifecycleTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_lifecycleTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_lifecycleTable->setFocusPolicy(Qt::NoFocus);
    m_lifecycleTable->setWordWrap(false);
    m_lifecycleTable->setAlternatingRowColors(true);
    m_lifecycleTable->verticalHeader()->setVisible(false);
    m_lifecycleTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    m_lifecycleTable->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_lifecycleTable->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_lifecycleTable->setMinimumHeight(280);
    m_lifecycleTable->setStyleSheet(StyleSheet::threadStatusTableQss());
    m_lifecycleTable->setColumnWidth(0, 74);
    m_lifecycleTable->setColumnWidth(1, 84);
    m_lifecycleTable->setColumnWidth(2, 72);
    m_lifecycleTable->setColumnWidth(3, 72);
    m_lifecycleTable->setColumnWidth(4, 88);
    m_lifecycleTable->setColumnWidth(5, 72);
    m_lifecycleTable->setColumnWidth(6, 84);

    m_queueTable = new QTableWidget(this);
    m_processingTable = new QTableWidget(this);
    m_recentProducedTable = new QTableWidget(this);
    m_recentConsumedTable = new QTableWidget(this);

    auto setupFlowTable = [](QTableWidget *table, int minHeight) {
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionMode(QAbstractItemView::NoSelection);
        table->setFocusPolicy(Qt::NoFocus);
        table->setShowGrid(false);
        table->setWordWrap(true);
        table->verticalHeader()->setVisible(false);
        table->horizontalHeader()->setStretchLastSection(false);
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
        table->horizontalHeader()->setMinimumSectionSize(120);
        table->setAlternatingRowColors(true);
        table->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
        table->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        table->setMinimumHeight(minHeight);
        table->setStyleSheet(StyleSheet::threadStatusTableQss());
    };

    setupFlowTable(m_queueTable, 200);
    setupFlowTable(m_processingTable, 120);
    setupFlowTable(m_recentProducedTable, 200);
    setupFlowTable(m_recentConsumedTable, 200);
    m_queueTable->horizontalHeader()->setVisible(false);
    m_queueTable->setWordWrap(false);
    m_queueTable->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_queueTable->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_queueTable->setMinimumHeight(132);
    m_queueTable->setMaximumHeight(220);

    m_processingTable->setColumnCount(2);
    m_processingTable->setHorizontalHeaderLabels({"线程", "处理中任务"});
    m_processingTable->setColumnWidth(0, 88);
    m_processingTable->setColumnWidth(1, 280);
    m_processingTable->setMinimumHeight(110);
    m_processingTable->setMaximumHeight(150);

    auto *leftPanel = new QWidget(this);
    auto *leftLayout = new QVBoxLayout(leftPanel);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(8);
    leftLayout->addWidget(new QLabel("任务生命周期矩阵", this));
    leftLayout->addWidget(m_lifecycleTable, 1);
    leftLayout->addWidget(new QLabel("线程状态摘要", this));
    leftLayout->addWidget(m_workerTable, 0);

    auto *rightPanel = new QWidget(this);
    auto *rightLayout = new QVBoxLayout(rightPanel);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(8);

    auto *queueTitle = new QLabel("当前任务队列", this);
    rightLayout->addWidget(queueTitle);
    rightLayout->addWidget(m_queueTable, 0);

    auto *processingTitle = new QLabel("处理中任务", this);
    rightLayout->addWidget(processingTitle);
    rightLayout->addWidget(m_processingTable, 0);

    auto *bottomPanel = new QWidget(this);
    auto *bottomLayout = new QHBoxLayout(bottomPanel);
    bottomLayout->setContentsMargins(0, 0, 0, 0);
    bottomLayout->setSpacing(8);

    auto *prodPanel = new QWidget(this);
    auto *prodLayout = new QVBoxLayout(prodPanel);
    prodLayout->setContentsMargins(0, 0, 0, 0);
    prodLayout->setSpacing(4);
    prodLayout->addWidget(new QLabel("最近生产任务", this));
    prodLayout->addWidget(m_recentProducedTable, 1);

    auto *consPanel = new QWidget(this);
    auto *consLayout = new QVBoxLayout(consPanel);
    consLayout->setContentsMargins(0, 0, 0, 0);
    consLayout->setSpacing(4);
    consLayout->addWidget(new QLabel("最近消费任务", this));
    consLayout->addWidget(m_recentConsumedTable, 1);

    bottomLayout->addWidget(prodPanel, 1);
    bottomLayout->addWidget(consPanel, 1);
    rightLayout->addWidget(bottomPanel, 1);

    detailLayout->addWidget(leftPanel, 0, 0, 2, 1);
    detailLayout->addWidget(rightPanel, 0, 1, 2, 1);
    detailLayout->setColumnStretch(0, 7);
    detailLayout->setColumnStretch(1, 4);

    auto *topPanel = new QWidget(this);
    auto *topLayout = new QHBoxLayout(topPanel);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(8);

    auto *controlPanel = new QWidget(this);
    auto *controlLayout = new QVBoxLayout(controlPanel);
    controlLayout->setContentsMargins(0, 0, 0, 0);
    controlLayout->setSpacing(6);
    controlLayout->addWidget(paramGroup);
    controlLayout->addWidget(buttonRow);

    topLayout->addWidget(controlPanel, 3);
    topLayout->addWidget(statsGroup, 3, Qt::AlignTop);

    mainLayout->addWidget(topPanel, 0);
    mainLayout->addWidget(detailGroup, 1);

    m_refreshTimer = new QTimer(this);
    // 轮询快照频率控制在 120ms，兼顾实时性与界面流畅度。
    m_refreshTimer->setInterval(120);

    connect(m_btnStart, &QPushButton::clicked, this, &ProducerConsumerScene::onStartClicked);
    connect(m_btnPauseResume, &QPushButton::clicked, this, &ProducerConsumerScene::onPauseResumeClicked);
    connect(m_btnReset, &QPushButton::clicked, this, &ProducerConsumerScene::onResetClicked);
    connect(m_refreshTimer, &QTimer::timeout, this, &ProducerConsumerScene::refreshSnapshot);
    connect(m_lifecycleTable, &QTableWidget::itemSelectionChanged,
            this, &ProducerConsumerScene::onLifecycleSelectionChanged);

    connect(m_spinProducers, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [this](int) { setupTaskFlowTables(m_spinProducers->value(), m_spinConsumers->value()); });
    connect(m_spinConsumers, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [this](int) { setupTaskFlowTables(m_spinProducers->value(), m_spinConsumers->value()); });
    connect(m_spinTasks, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [this](int) { setupTaskFlowTables(m_spinProducers->value(), m_spinConsumers->value()); });

    setupTaskFlowTables(m_spinProducers->value(), m_spinConsumers->value());
}

void ProducerConsumerScene::onStartClicked()
{
    // 启动时从参数面板一次性读取配置，避免运行期读取半更新状态。
    ProducerConsumerConfig config;
    config.producerCount = m_spinProducers->value();
    config.consumerCount = m_spinConsumers->value();
    config.queueCapacity = m_spinCapacity->value();
    config.totalTasks = m_spinTasks->value();
    config.produceDelayMs = m_spinProduceDelay->value();
    config.consumeDelayMs = m_spinConsumeDelay->value();

    if (!m_manager->initialize(config) || !m_manager->start()) {
        onErrorOccurred("Failed to start producer-consumer scene");
    }
}

void ProducerConsumerScene::onPauseResumeClicked()
{
    if (m_manager->isPaused()) {
        m_manager->resume();
        updateUiState(ProducerConsumerSceneState::Running);
    } else if (m_manager->isRunning()) {
        m_manager->pause();
        updateUiState(ProducerConsumerSceneState::Paused);
    }
}

void ProducerConsumerScene::onResetClicked()
{
    m_manager->reset();
    updateUiState(ProducerConsumerSceneState::Init);
    applySnapshot(ProducerConsumerSnapshot{});
}

void ProducerConsumerScene::onTaskStarted()
{
    // 每次运行开始都重置表格结构，再进入周期刷新。
    setupTaskFlowTables(m_spinProducers->value(), m_spinConsumers->value());
    refreshSnapshot();
    m_refreshTimer->start();
    updateUiState(ProducerConsumerSceneState::Running);
}

void ProducerConsumerScene::onTaskCompleted()
{
    m_refreshTimer->stop();
    refreshSnapshot();
    updateUiState(ProducerConsumerSceneState::Finished);
    m_labelStatus->setText("已完成");
}

void ProducerConsumerScene::onTaskStopped()
{
    m_refreshTimer->stop();
    refreshSnapshot();
    updateUiState(ProducerConsumerSceneState::Init);
    m_labelStatus->setText("已停止");
}

void ProducerConsumerScene::onErrorOccurred(const QString &message)
{
    QMessageBox::warning(this, "Producer-Consumer", message);
}

void ProducerConsumerScene::onTimeElapsedUpdated(qint64 elapsedMs)
{
    m_labelTime->setText(QString::number(elapsedMs) + " ms");
}

void ProducerConsumerScene::refreshSnapshot()
{
    // UI 只消费管理器快照，避免直接读取多线程运行态成员。
    applySnapshot(m_manager->snapshot());
}

void ProducerConsumerScene::updateUiState(ProducerConsumerSceneState state)
{
    m_state = state;
    const bool editable = (state == ProducerConsumerSceneState::Init || state == ProducerConsumerSceneState::Finished);
    for (QSpinBox *spin : {m_spinProducers, m_spinConsumers, m_spinCapacity, m_spinTasks, m_spinProduceDelay, m_spinConsumeDelay}) {
        spin->setEnabled(editable);
    }

    switch (state) {
    case ProducerConsumerSceneState::Init:
        m_btnStart->setEnabled(true);
        m_btnPauseResume->setEnabled(false);
        m_btnPauseResume->setText("⏸ 暂停");
        m_labelStatus->setText("就绪");
        break;
    case ProducerConsumerSceneState::Running:
        m_btnStart->setEnabled(false);
        m_btnPauseResume->setEnabled(true);
        m_btnPauseResume->setText("⏸ 暂停");
        m_labelStatus->setText("运行中");
        break;
    case ProducerConsumerSceneState::Paused:
        m_btnStart->setEnabled(false);
        m_btnPauseResume->setEnabled(true);
        m_btnPauseResume->setText("▶ 继续");
        m_labelStatus->setText("已暂停");
        break;
    case ProducerConsumerSceneState::Finished:
        m_btnStart->setEnabled(true);
        m_btnPauseResume->setEnabled(false);
        m_btnPauseResume->setText("⏸ 暂停");
        break;
    }
}

void ProducerConsumerScene::applySnapshot(const ProducerConsumerSnapshot &snapshot)
{
    // 顶部统计区更新。
    m_labelQueue->setText(QString("%1 / %2").arg(snapshot.queueSize).arg(snapshot.peakQueueSize));
    m_labelProduced->setText(QString::number(snapshot.producedCount));
    m_labelConsumed->setText(QString::number(snapshot.consumedCount));
    m_labelBlockedPush->setText(QString::number(snapshot.blockedPushCount));
    m_labelBlockedPop->setText(QString::number(snapshot.blockedPopCount));

    const int total = snapshot.totalTasks > 0 ? snapshot.totalTasks : 1;
    m_progress->setValue((snapshot.consumedCount * 100) / total);

    // 线程摘要区：展示每个生产者/消费者当前状态与当前任务。
    m_workerTable->setRowCount(snapshot.producers.size() + snapshot.consumers.size());
    int row = 0;
    auto fillRow = [this, &row](const WorkerSnapshot &worker) {
        m_workerTable->setItem(row, 0, new QTableWidgetItem(worker.role == WorkerRole::Producer ? "生产者" : "消费者"));
        m_workerTable->setItem(row, 1, new QTableWidgetItem(QString::number(worker.workerId + 1)));
        m_workerTable->setItem(row, 2, new QTableWidgetItem(workerStateText(worker.state)));
        m_workerTable->setItem(row, 3, new QTableWidgetItem(worker.currentTaskId >= 0 ? QString::number(worker.currentTaskId) : "-"));
        ++row;
    };
    for (const auto &worker : snapshot.producers) {
        fillRow(worker);
    }
    for (const auto &worker : snapshot.consumers) {
        fillRow(worker);
    }

    if (m_lifecycleTable) {
        const QSignalBlocker blocker(m_lifecycleTable);
        const bool hasTrace = !snapshot.taskTimeline.isEmpty();
        const int targetRows = hasTrace
            ? snapshot.taskTimeline.size()
            : (snapshot.totalTasks > 0 ? snapshot.totalTasks : (m_spinTasks ? m_spinTasks->value() : 0));

        if (m_lifecycleTable->rowCount() != targetRows) {
            m_lifecycleTable->setRowCount(targetRows);
        }
        if (m_cachedTaskTimeline.size() != targetRows) {
            m_cachedTaskTimeline.resize(targetRows);
            for (int i = 0; i < targetRows; ++i) {
                m_cachedTaskTimeline[i].taskId = -9999;
            }
        }

        auto ensureItem = [this](int row, int col) {
            QTableWidgetItem *item = m_lifecycleTable->item(row, col);
            if (!item) {
                item = new QTableWidgetItem;
                item->setTextAlignment(Qt::AlignCenter);
                m_lifecycleTable->setItem(row, col, item);
            }
            return item;
        };

        // 生命周期矩阵采用增量刷新，降低任务量大时的重绘压力。
        m_lifecycleTable->setUpdatesEnabled(false);
        for (int i = 0; i < targetRows; ++i) {
            TaskTraceSnapshot trace;
            if (hasTrace) {
                trace = snapshot.taskTimeline[i];
            } else {
                trace.taskId = i;
            }

            if (sameTrace(trace, m_cachedTaskTimeline[i])) {
                continue;
            }
            m_cachedTaskTimeline[i] = trace;

            ensureItem(i, 0)->setText(QString("#%1").arg(trace.taskId));
            markTaskId(ensureItem(i, 0), trace.taskId);
            ensureItem(i, 1)->setText(trace.producerId >= 0 ? QString("P%1").arg(trace.producerId + 1) : "-");

            auto updateStage = [this, &ensureItem, i](int col, bool reached, TaskStatus status, const QString &text) {
                QTableWidgetItem *item = ensureItem(i, col);
                item->setText(text);
                if (reached) {
                    applyTaskCellStyle(item, status);
                } else {
                    item->setBackground(QColor("#f2f4f7"));
                    item->setForeground(QColor("#95a0ad"));
                }
            };

            updateStage(2, trace.createdAtMs >= 0, TaskStatus::Created, trace.createdAtMs >= 0 ? "C" : "-");
            updateStage(3, trace.queuedAtMs >= 0, TaskStatus::Queued, trace.queuedAtMs >= 0 ? "Q" : "-");
            updateStage(4, trace.processingAtMs >= 0, TaskStatus::Processing, trace.processingAtMs >= 0 ? "P" : "-");
            updateStage(5, trace.doneAtMs >= 0, TaskStatus::Done, trace.doneAtMs >= 0 ? "D" : "-");

            QTableWidgetItem *consumerItem = ensureItem(i, 6);
            consumerItem->setText(trace.consumerId >= 0 ? QString("C%1").arg(trace.consumerId + 1) : "-");
            if (trace.consumerId >= 0) {
                consumerItem->setBackground(QColor("#cdeed8"));
                consumerItem->setForeground(QColor("#0f5132"));
            } else {
                consumerItem->setBackground(QColor("#f2f4f7"));
                consumerItem->setForeground(QColor("#95a0ad"));
            }

            for (int c = 1; c < m_lifecycleTable->columnCount(); ++c) {
                markTaskId(ensureItem(i, c), trace.taskId);
            }
        }
        m_lifecycleTable->setUpdatesEnabled(true);
    }

    // 当前队列区：使用紧凑网格展示排队任务，避免单行过长难以浏览。
    if (m_queueTable) {
        const int queueSize = snapshot.queuedTasks.size();
        const int queueCols = queueSize <= 0 ? 1 : qMin(8, qMax(3, queueSize / 2));
        const int queueRows = queueSize <= 0 ? 1 : ((queueSize + queueCols - 1) / queueCols);
        m_queueTable->setColumnCount(queueCols);
        m_queueTable->setRowCount(queueRows);

        if (queueSize == 0) {
            auto *emptyItem = new QTableWidgetItem("(empty)");
            emptyItem->setTextAlignment(Qt::AlignCenter);
            emptyItem->setForeground(QColor("#7a8594"));
            m_queueTable->setItem(0, 0, emptyItem);
            m_queueTable->setColumnWidth(0, 112);
        } else {
            for (int i = 0; i < queueSize; ++i) {
                const TaskItem &task = snapshot.queuedTasks[i];
                auto *item = new QTableWidgetItem(QString("#%1").arg(task.taskId));
                item->setTextAlignment(Qt::AlignCenter);
                item->setToolTip(QString("Task #%1\nProducer: P%2\nStatus: %3")
                                     .arg(task.taskId)
                                     .arg(task.producerId + 1)
                                     .arg(taskStatusText(task.status)));
                applyTaskCellStyle(item, task.status);
                const int rowIdx = i / queueCols;
                const int colIdx = i % queueCols;
                m_queueTable->setItem(rowIdx, colIdx, item);
                markTaskId(item, task.taskId);
            }
        }

        for (int r = 0; r < m_queueTable->rowCount(); ++r) {
            m_queueTable->setRowHeight(r, 34);
        }
        for (int i = 0; i < m_queueTable->columnCount(); ++i) {
            m_queueTable->setColumnWidth(i, 112);
        }
    }

    if (m_processingTable) {
        // 处理中区：只展示当前占用线程的任务，突出实时执行态。
        QVector<QPair<QString, int>> activeTasks;
        activeTasks.reserve(snapshot.producers.size() + snapshot.consumers.size());

        for (const auto &worker : snapshot.producers) {
            if (worker.currentTaskId >= 0) {
                activeTasks.append({QString("P%1").arg(worker.workerId + 1), worker.currentTaskId});
            }
        }
        for (const auto &worker : snapshot.consumers) {
            if (worker.currentTaskId >= 0) {
                activeTasks.append({QString("C%1").arg(worker.workerId + 1), worker.currentTaskId});
            }
        }

        m_processingTable->setRowCount(qMax(1, activeTasks.size()));
        if (activeTasks.isEmpty()) {
            auto *emptyWorker = new QTableWidgetItem("-");
            emptyWorker->setTextAlignment(Qt::AlignCenter);
            auto *emptyTask = new QTableWidgetItem("暂无处理中任务");
            emptyTask->setTextAlignment(Qt::AlignCenter);
            emptyTask->setForeground(QColor("#7a8594"));
            m_processingTable->setItem(0, 0, emptyWorker);
            m_processingTable->setItem(0, 1, emptyTask);
        } else {
            for (int i = 0; i < activeTasks.size(); ++i) {
                auto *workerItem = new QTableWidgetItem(activeTasks[i].first);
                workerItem->setTextAlignment(Qt::AlignCenter);
                auto *taskItem = new QTableWidgetItem(QString("#%1  Processing")
                                                      .arg(activeTasks[i].second));
                taskItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
                applyTaskCellStyle(taskItem, TaskStatus::Processing);
                m_processingTable->setItem(i, 0, workerItem);
                m_processingTable->setItem(i, 1, taskItem);
                markTaskId(taskItem, activeTasks[i].second);
            }
        }
        m_processingTable->resizeRowsToContents();
    }

    // 最近生产区：线程数较少时按列展示，线程数较多时切换为分组模式。
    if (m_recentProducedTable) {
        const int producerCols = qMax(1, snapshot.producers.size());
        QVector<QVector<TaskItem>> grouped(producerCols);
        for (const TaskItem &task : snapshot.recentProduced) {
            if (task.producerId >= 0 && task.producerId < producerCols) {
                grouped[task.producerId].append(task);
            }
        }

        if (producerCols <= 4) {
            int maxRows = 0;
            for (const auto &bucket : grouped) {
                maxRows = qMax(maxRows, bucket.size());
            }

            m_recentProducedTable->setColumnCount(producerCols);
            QStringList headers;
            for (int c = 0; c < producerCols; ++c) {
                headers << QString("P%1").arg(c + 1);
            }
            m_recentProducedTable->setHorizontalHeaderLabels(headers);
            m_recentProducedTable->setRowCount(maxRows);
            for (int c = 0; c < producerCols; ++c) {
                for (int r = 0; r < grouped[c].size(); ++r) {
                    auto *item = new QTableWidgetItem(QString("#%1").arg(grouped[c][r].taskId));
                    item->setTextAlignment(Qt::AlignCenter);
                    applyTaskCellStyle(item, grouped[c][r].status);
                    m_recentProducedTable->setItem(r, c, item);
                    markTaskId(item, grouped[c][r].taskId);
                }
            }
        } else {
            m_recentProducedTable->setColumnCount(2);
            m_recentProducedTable->setHorizontalHeaderLabels({"生产者", "最近任务"});
            m_recentProducedTable->setRowCount(producerCols);
            for (int c = 0; c < producerCols; ++c) {
                auto *name = new QTableWidgetItem(QString("P%1").arg(c + 1));
                name->setTextAlignment(Qt::AlignCenter);
                m_recentProducedTable->setItem(c, 0, name);

                QStringList lines;
                QVector<int> ids;
                const int showCount = qMin(6, grouped[c].size());
                for (int i = 0; i < showCount; ++i) {
                    lines << QString("#%1").arg(grouped[c][i].taskId);
                    ids << grouped[c][i].taskId;
                }
                auto *tasks = new QTableWidgetItem(lines.join("\n"));
                tasks->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
                if (!grouped[c].isEmpty()) {
                    applyTaskCellStyle(tasks, grouped[c].first().status);
                }
                m_recentProducedTable->setItem(c, 1, tasks);
                markTaskIdList(tasks, ids);
            }
        }
        m_recentProducedTable->resizeRowsToContents();
    }

    // 最近消费区：与生产区保持同样的分组策略，便于横向对照。
    if (m_recentConsumedTable) {
        const int consumerCols = qMax(1, snapshot.consumers.size());
        QVector<QVector<TaskItem>> grouped(consumerCols);
        for (const TaskItem &task : snapshot.recentConsumed) {
            if (task.consumerId >= 0 && task.consumerId < consumerCols) {
                grouped[task.consumerId].append(task);
            }
        }

        if (consumerCols <= 4) {
            int maxRows = 0;
            for (const auto &bucket : grouped) {
                maxRows = qMax(maxRows, bucket.size());
            }

            m_recentConsumedTable->setColumnCount(consumerCols);
            QStringList headers;
            for (int c = 0; c < consumerCols; ++c) {
                headers << QString("C%1").arg(c + 1);
            }
            m_recentConsumedTable->setHorizontalHeaderLabels(headers);
            m_recentConsumedTable->setRowCount(maxRows);
            for (int c = 0; c < consumerCols; ++c) {
                for (int r = 0; r < grouped[c].size(); ++r) {
                    auto *item = new QTableWidgetItem(QString("#%1").arg(grouped[c][r].taskId));
                    item->setTextAlignment(Qt::AlignCenter);
                    applyTaskCellStyle(item, grouped[c][r].status);
                    m_recentConsumedTable->setItem(r, c, item);
                    markTaskId(item, grouped[c][r].taskId);
                }
            }
        } else {
            m_recentConsumedTable->setColumnCount(2);
            m_recentConsumedTable->setHorizontalHeaderLabels({"消费者", "最近任务"});
            m_recentConsumedTable->setRowCount(consumerCols);
            for (int c = 0; c < consumerCols; ++c) {
                auto *name = new QTableWidgetItem(QString("C%1").arg(c + 1));
                name->setTextAlignment(Qt::AlignCenter);
                m_recentConsumedTable->setItem(c, 0, name);

                QStringList lines;
                QVector<int> ids;
                const int showCount = qMin(6, grouped[c].size());
                for (int i = 0; i < showCount; ++i) {
                    lines << QString("#%1").arg(grouped[c][i].taskId);
                    ids << grouped[c][i].taskId;
                }
                auto *tasks = new QTableWidgetItem(lines.join("\n"));
                tasks->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
                if (!grouped[c].isEmpty()) {
                    applyTaskCellStyle(tasks, grouped[c].first().status);
                }
                m_recentConsumedTable->setItem(c, 1, tasks);
                markTaskIdList(tasks, ids);
            }
        }
        m_recentConsumedTable->resizeRowsToContents();
    }

    if (m_selectedTaskId >= 0) {
        applyTaskFocusToTable(m_queueTable, m_selectedTaskId);
        applyTaskFocusToTable(m_processingTable, m_selectedTaskId);
        applyTaskFocusToTable(m_recentProducedTable, m_selectedTaskId);
        applyTaskFocusToTable(m_recentConsumedTable, m_selectedTaskId);
    }
}

void ProducerConsumerScene::onLifecycleSelectionChanged()
{
    m_selectedTaskId = -1;
    if (!m_lifecycleTable) {
        return;
    }

    const QList<QTableWidgetItem *> selected = m_lifecycleTable->selectedItems();
    if (selected.isEmpty()) {
        return;
    }

    const int row = selected.first()->row();
    QTableWidgetItem *idItem = m_lifecycleTable->item(row, 0);
    if (!idItem) {
        return;
    }

    m_selectedTaskId = idItem->data(Qt::UserRole).toInt();
    if (m_selectedTaskId < 0) {
        const QString text = idItem->text();
        bool ok = false;
        m_selectedTaskId = text.mid(1).toInt(&ok);
        if (!ok) {
            m_selectedTaskId = -1;
        }
    }

    // 选中生命周期任务后，联动高亮其他面板中的同一任务。
    applyTaskFocusToTable(m_queueTable, m_selectedTaskId);
    applyTaskFocusToTable(m_processingTable, m_selectedTaskId);
    applyTaskFocusToTable(m_recentProducedTable, m_selectedTaskId);
    applyTaskFocusToTable(m_recentConsumedTable, m_selectedTaskId);
}

void ProducerConsumerScene::setupTaskFlowTables(int producerCount, int consumerCount)
{
    if (m_lifecycleTable) {
        const int totalTasks = m_spinTasks ? m_spinTasks->value() : 0;
        m_lifecycleTable->setRowCount(totalTasks);
        // 仅清空单元格内容，不重建表头结构。
        m_lifecycleTable->clearContents();
        m_cachedTaskTimeline.resize(totalTasks);
        for (int i = 0; i < totalTasks; ++i) {
            m_cachedTaskTimeline[i].taskId = -9999;
        }
    }

    if (m_queueTable) {
        m_queueTable->setColumnCount(1);
        m_queueTable->setRowCount(1);
        auto *emptyItem = new QTableWidgetItem("(empty)");
        emptyItem->setTextAlignment(Qt::AlignCenter);
        emptyItem->setForeground(QColor("#7a8594"));
        m_queueTable->setItem(0, 0, emptyItem);
        m_queueTable->setColumnWidth(0, 112);
        m_queueTable->setRowHeight(0, 34);
    }

    if (m_processingTable) {
        m_processingTable->setColumnCount(2);
        m_processingTable->setHorizontalHeaderLabels({"线程", "处理中任务"});
        m_processingTable->setColumnWidth(0, 88);
        m_processingTable->setColumnWidth(1, 280);
        m_processingTable->setRowCount(1);
        auto *emptyWorker = new QTableWidgetItem("-");
        emptyWorker->setTextAlignment(Qt::AlignCenter);
        auto *emptyTask = new QTableWidgetItem("暂无处理中任务");
        emptyTask->setTextAlignment(Qt::AlignCenter);
        emptyTask->setForeground(QColor("#7a8594"));
        m_processingTable->setItem(0, 0, emptyWorker);
        m_processingTable->setItem(0, 1, emptyTask);
    }

    if (m_recentProducedTable) {
        const int cols = qMax(1, producerCount);
        m_recentProducedTable->setColumnCount(cols);
        QStringList headers;
        for (int i = 0; i < cols; ++i) {
            headers << QString("P%1").arg(i + 1);
        }
        m_recentProducedTable->setHorizontalHeaderLabels(headers);
        for (int i = 0; i < cols; ++i) {
            m_recentProducedTable->setColumnWidth(i, 170);
        }
        m_recentProducedTable->setRowCount(0);
    }

    if (m_recentConsumedTable) {
        const int cols = qMax(1, consumerCount);
        m_recentConsumedTable->setColumnCount(cols);
        QStringList headers;
        for (int i = 0; i < cols; ++i) {
            headers << QString("C%1").arg(i + 1);
        }
        m_recentConsumedTable->setHorizontalHeaderLabels(headers);
        for (int i = 0; i < cols; ++i) {
            m_recentConsumedTable->setColumnWidth(i, 170);
        }
        m_recentConsumedTable->setRowCount(0);
    }
}

QString ProducerConsumerScene::taskCellText(const TaskItem &task, bool consumed)
{
    if (consumed) {
        return QString("#%1  P%2 -> C%3\n%4")
            .arg(task.taskId)
            .arg(task.producerId + 1)
            .arg(task.consumerId + 1)
            .arg(taskStatusText(task.status));
    }
    return QString("#%1  P%2\n%3")
        .arg(task.taskId)
        .arg(task.producerId + 1)
        .arg(taskStatusText(task.status));
}

void ProducerConsumerScene::applyTaskCellStyle(QTableWidgetItem *item, TaskStatus status)
{
    if (!item) {
        return;
    }

    switch (status) {
    case TaskStatus::Created:
        item->setBackground(QColor("#e9edf3"));
        item->setForeground(QColor("#2f3c4a"));
        break;
    case TaskStatus::Queued:
        item->setBackground(QColor("#ffe8a3"));
        item->setForeground(QColor("#5b4100"));
        break;
    case TaskStatus::Processing:
        item->setBackground(QColor("#cfe8ff"));
        item->setForeground(QColor("#123a66"));
        break;
    case TaskStatus::Done:
        item->setBackground(QColor("#cdeed8"));
        item->setForeground(QColor("#0f5132"));
        break;
    }
}

QString ProducerConsumerScene::workerStateText(WorkerStateKind state)
{
    switch (state) {
    case WorkerStateKind::Idle: return "空闲";
    case WorkerStateKind::Running: return "运行中";
    case WorkerStateKind::Waiting: return "等待中";
    case WorkerStateKind::Paused: return "已暂停";
    case WorkerStateKind::Stopped: return "已停止";
    case WorkerStateKind::Finished: return "已完成";
    }
    return "未知";
}

QString ProducerConsumerScene::taskStatusText(TaskStatus status)
{
    switch (status) {
    case TaskStatus::Created: return "Created";
    case TaskStatus::Queued: return "Queued";
    case TaskStatus::Processing: return "Processing";
    case TaskStatus::Done: return "Done";
    }
    return "Unknown";
}
