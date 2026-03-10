#ifndef TASKITEM_H
#define TASKITEM_H

#include <QtGlobal>

enum class TaskStatus {
    Created,
    Queued,
    Processing,
    Done
};

// 单个任务在生产者-消费者流程中的最小数据单元。
struct TaskItem {
    int taskId = -1;
    int producerId = -1;
    int consumerId = -1;
    qint64 createdAtMs = 0;
    TaskStatus status = TaskStatus::Created;
};

#endif // TASKITEM_H
