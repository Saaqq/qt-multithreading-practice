# Producer-Consumer Scene Design

## 1. 总览

Producer-Consumer 场景是 Matrix 场景之后最适合引入的多线程学习场景，核心目标是：

1) 理解线程之间的协作，而不仅仅是并行计算  
2) 掌握有界缓冲区（Bounded Buffer）的经典并发模型  
3) 使用 `mutex + condition_variable` 实现等待、唤醒与背压控制  
4) 理解生产速度、消费速度、队列容量之间的关系  
5) 学习优雅停止、暂停恢复、统计监控等更接近真实业务系统的并发设计  

### 1.1 本场景知识点清单

- 生产者/消费者线程协作模型
- 有界队列与背压（队列满/空时的阻塞与唤醒）
- `std::mutex` 与 `std::condition_variable` 的典型用法
- wait 谓词、防止虚假唤醒
- 停止语义：停止请求传播、唤醒全部等待线程、优雅退出
- 暂停语义：全局暂停后保持队列状态不变，恢复后继续流动
- 线程安全统计：产出数、消费数、等待次数、丢弃数、平均队列长度
- UI 主线程与工作线程的职责边界

### 1.2 场景总体架构图

```mermaid
flowchart LR
    UI[ProducerConsumerScene UI] --> MGR[ProducerConsumerManager]
    MGR --> Q[BoundedQueue]
    MGR --> P[Producer Threads]
    MGR --> C[Consumer Threads]
    P --> Q
    Q --> C
    MGR --> STATS[Metrics/State Snapshot]
    UI --> STATS
```

### 1.3 场景主流程图

```mermaid
flowchart TD
    A[Start] --> B[读取参数: 生产者数/消费者数/队列容量/速率]
    B --> C[初始化管理器与有界队列]
    C --> D[启动生产者线程]
    C --> E[启动消费者线程]
    D --> F[生产数据并尝试入队]
    E --> G[从队列取数据并处理]
    F --> H[更新统计与状态快照]
    G --> H
    H --> I[UI 刷新队列/速率/线程状态]
    I --> J{Stop?}
    J -->|否| F
    J -->|是| K[唤醒等待线程并优雅退出]
```

## 2. 分解设计

### 2.1 场景定位

与 Matrix 场景相比，Producer-Consumer 场景不再关注“同一数据块如何并行计算”，而是关注：
- 多个线程如何围绕一份共享资源进行协作
- 队列容量如何影响吞吐与等待
- 当系统出现积压时，如何通过阻塞/唤醒实现背压

这使它更贴近日志处理、消息系统、任务派发、视频帧处理等真实场景。

### 2.2 推荐模块划分

- `ProducerConsumerScene`
  - 场景 UI、参数输入、状态展示、控制按钮
- `ProducerConsumerManager`
  - 统一管理线程创建、暂停/恢复/停止、统计汇总
- `BoundedQueue<T>`
  - 有界缓冲区，封装 `push/pop/close/reset`
- `ProducerWorker`
  - 生成任务或消息，写入队列
- `ConsumerWorker`
  - 从队列取任务并模拟处理
- `ProducerConsumerMetrics`
  - 统计生产数、消费数、等待次数、当前队列长度、峰值长度等

### 2.3 推荐类图

```mermaid
classDiagram
    class ProducerConsumerScene {
      +onStartClicked()
      +onPauseResumeClicked()
      +onResetClicked()
    }

    class ProducerConsumerManager {
      +initialize()
      +start()
      +pause()/resume()/stop()/reset()
      +snapshot()
    }

    class BoundedQueue~T~ {
      +push(item)
      +pop()
      +close()
      +reset()
    }

    class ProducerWorker {
      +run()
    }

    class ConsumerWorker {
      +run()
    }

    class ProducerConsumerMetrics {
      +producedCount
      +consumedCount
      +blockedPushCount
      +blockedPopCount
      +queueSize
      +peakQueueSize
    }

    ProducerConsumerScene --> ProducerConsumerManager
    ProducerConsumerManager --> BoundedQueue
    ProducerConsumerManager --> ProducerWorker
    ProducerConsumerManager --> ConsumerWorker
    ProducerConsumerManager --> ProducerConsumerMetrics
```

### 2.4 核心并发设计点

#### A) 有界队列与背压
- 当队列满时，生产者阻塞等待消费者腾出空间
- 当队列空时，消费者阻塞等待生产者提供数据
- 用 `condition_variable` 的 wait 谓词防止虚假唤醒
- 队列中的元素建议不是裸整数，而是带 `taskId` 的任务对象，便于 UI 跟踪任务流向

#### B) 全局暂停语义
- 暂停时不关闭队列，不丢失已入队数据
- 生产者与消费者都应在各自循环里检查暂停标志
- 恢复后从原状态继续流动

#### C) 优雅停止
- stop 时设置停止标志并 `notify_all`
- 阻塞在 `push/pop` 的线程必须被唤醒
- 所有线程退出后再统一发 `taskStopped` 或 `taskCompleted`

#### D) 统计快照
- 不建议 UI 直接读取共享队列内部状态
- 由 manager 汇总为一个只读快照，定时发给 UI
- 这样更接近“模型 + 渲染”的设计方式

#### E) 任务流向可视化
- 每个任务应至少包含：`taskId`、`producerId`、`createdAt`、`status`
- UI 应能看到任务从“已生产 -> 队列中 -> 已消费”的状态变化
- 消费者处理完成后，可展示“由哪个消费者消费了哪个 taskId”
- 这能把抽象的线程协作过程转化为可观察、可学习的任务流动

### 2.5 UI 设计建议

参数区建议包含：
- 生产者数量
- 消费者数量
- 队列容量
- 生产速率（每条消息延迟）
- 消费速率（每条消息处理延迟）
- 数据模式（固定值 / 随机值 / 顺序号）

统计区建议展示：
- 当前队列长度 / 峰值长度
- 已生产数量 / 已消费数量
- 生产阻塞次数 / 消费阻塞次数
- 当前吞吐（条/s）
- 状态：运行中 / 已暂停 / 已停止

线程状态区建议展示：
- 每个生产者线程状态
- 每个消费者线程状态
- 最近一次动作（push/pop/wait/stop）

任务流向区建议新增：
- **待处理队列视图**：按顺序显示当前队列中的 `taskId`
- **最近生产任务**：显示最近 N 个被生产的任务（`taskId -> producerId`）
- **最近消费任务**：显示最近 N 个被消费的任务（`taskId -> consumerId`）
- **任务生命周期标签**：例如 `Created / Queued / Processing / Done`

推荐最小任务结构：

```cpp
struct TaskItem {
    int taskId = -1;
    int producerId = -1;
    int consumerId = -1;
    qint64 createdAtMs = 0;
    enum class Status {
        Created,
        Queued,
        Processing,
        Done
    } status = Status::Created;
};
```

这样设计的优势：
- 学习者可以直观看到任务在系统中的流向
- 更容易验证“没有丢任务/重复消费/乱序消费”等问题
- 后续可进一步扩展为优先级队列、重试队列等更真实的业务场景

### 2.6 测试策略

推荐新增测试文件：
- `tests/test_boundedqueue.cpp`
- `tests/test_producerconsumermanager.cpp`

关键测试点：
- 队列满时生产者阻塞，恢复后可继续入队
- 队列空时消费者阻塞，恢复后可继续取队
- stop 时所有等待线程可被唤醒并退出
- 暂停时生产/消费计数冻结，恢复后继续增长
- 多生产者/多消费者下，最终生产数与消费数关系正确
- `taskId` 唯一且不丢失，消费完成后可追踪来源与去向

## 3. 与学习路线的关系

推荐学习顺序：

1. Matrix
- 学习任务分片、线程生命周期、暂停恢复、异步验证

2. Producer-Consumer
- 学习线程协作、共享资源保护、阻塞等待、背压控制

3. Thread Pool / DAG
- 进一步进入通用任务调度与依赖调度

Producer-Consumer 作为第二个场景，能自然承接 Matrix 场景，并把学习重点从“并行执行”升级到“并发协作”。

## 4. 推荐实现策略

建议先实现一个“最小教学版”：
- 只使用 `std::thread` + `mutex` + `condition_variable`
- 不做复杂消息类型，先用整数任务或简单结构体
- 先支持全局暂停/恢复/停止，不急于做每线程暂停
- UI 先保证队列长度与吞吐展示准确，再逐步增加线程明细表

这样可以尽快形成第二个可运行、可学习、可测试的场景。
