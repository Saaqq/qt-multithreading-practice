#ifndef PRODUCERCONSUMERTYPES_H
#define PRODUCERCONSUMERTYPES_H

#include <QVector>
#include <QtGlobal>

#include "taskitem.h"

// 任务生命周期快照，用于在 UI 上追踪任务从创建到完成的全过程。
struct TaskTraceSnapshot {
    int taskId = -1;
    int producerId = -1;
    int consumerId = -1;
    TaskStatus status = TaskStatus::Created;
    qint64 createdAtMs = -1;
    qint64 queuedAtMs = -1;
    qint64 processingAtMs = -1;
    qint64 doneAtMs = -1;
};

enum class WorkerRole {
    Producer,
    Consumer
};

enum class WorkerStateKind {
    Idle,
    Running,
    Waiting,
    Paused,
    Stopped,
    Finished
};

struct WorkerSnapshot {
    int workerId = -1;
    WorkerRole role = WorkerRole::Producer;
    WorkerStateKind state = WorkerStateKind::Idle;
    int processedCount = 0;
    int currentTaskId = -1;
};

// 场景启动参数，统一由界面配置后传入管理器。
struct ProducerConsumerConfig {
    int producerCount = 2;
    int consumerCount = 2;
    int queueCapacity = 8;
    int totalTasks = 40;
    int produceDelayMs = 20;
    int consumeDelayMs = 40;
};

// 管理器对外只读快照，UI 刷新只依赖该结构，避免直接读取运行态成员。
struct ProducerConsumerSnapshot {
    int totalTasks = 0;
    int producedCount = 0;
    int consumedCount = 0;
    int blockedPushCount = 0;
    int blockedPopCount = 0;
    int queueSize = 0;
    int peakQueueSize = 0;
    bool running = false;
    bool paused = false;
    QVector<TaskItem> queuedTasks;
    QVector<TaskItem> recentProduced;
    QVector<TaskItem> recentConsumed;
    QVector<TaskTraceSnapshot> taskTimeline;
    QVector<WorkerSnapshot> producers;
    QVector<WorkerSnapshot> consumers;
};

#endif // PRODUCERCONSUMERTYPES_H
