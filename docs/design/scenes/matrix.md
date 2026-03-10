# Matrix Scene Design

## 1. 总览

Matrix 场景是项目当前的多线程学习主场景，核心目标是：

1) 理解任务分片与并行执行的基础思路  
2) 掌握线程生命周期管理（创建、暂停、恢复、结束）  
3) 使用 atomic 与 condition_variable 实现基础线程控制  
4) 理解全局暂停与单线程暂停的语义组合与状态收敛  
5) 掌握线程间通信边界：工作线程计算、主线程更新 UI 


### 1.1 本场景知识点清单

- 任务分片基础：按行并行、余数分配与空分片处理
- 线程基础用法：创建、暂停、恢复、结束
- 线程控制基础：`std::atomic` 与 `std::condition_variable` 实现暂停/继续
- 线程模型对比：`QThread` 与 `std::thread` 的实现差异与对齐策略
- 收敛语义：正常完成（`taskCompleted`）与取消停止（`taskStopped`）
- 控制语义组合：全局暂停/恢复 与 每线程暂停/继续 的叠加规则
- 线程边界：worker 线程计算、UI 主线程更新，避免跨线程 UI 操作
- 非阻塞实践：高耗时验证异步化，保证界面响应
- 并发测试方法：异步信号断言、超时等待断言、双后端一致性验证

### 1.2 场景总体架构图

```mermaid
flowchart LR
    UI[MatrixScene UI] --> QTM[MatrixTaskManager]
    UI --> STM[MatrixStdTaskManager]
    QTM --> W[MatrixWorker]
    W --> OPS[MatrixOps]
    STM --> OPS
    UI --> VAL[MatrixValidation]
```

### 1.3 场景主流程图

```mermaid
flowchart TD
    A[Start] --> B[读取参数并创建矩阵]
    B --> C{执行引擎}
    C -->|Qt| D[MatrixTaskManager.startTask]
    C -->|std| E[MatrixStdTaskManager.startTask]
    D --> F[分片并行计算]
    E --> F
    F --> G[进度回调更新 UI]
    G --> H{计算完成?}
    H -->|否| G
    H -->|是| I{验证模式}
    I -->|不验证| J[结束]
    I -->|验证| K[异步 validateFull]
    K --> L[回写验证结果]
```

## 2. 分解设计（再分）

### 2.1 并发知识点总览

- **线程模型对比**：同一业务分别使用 `QThread` 与 `std::thread`，便于理解不同并发抽象。
- **任务分片并行**：按行分片，天然避免结果矩阵写冲突。
- **双层暂停语义**：支持全局暂停，也支持线程级暂停。
- **停止收敛语义**：正常完成与取消停止分开建模。
- **异步验证**：验证在后台执行，避免大规模矩阵导致 UI 卡顿。

### 2.2 术语对照

| 术语 | 含义 | 代码入口 |
|---|---|---|
| Worker | 执行矩阵行计算的最小并发单元 | `src/scenes/matrix/matrixworker.cpp` |
| Task Manager | 分片、线程控制、收敛信号管理 | `src/scenes/matrix/matrixtaskmanager.cpp`, `src/scenes/matrix/matrixstdtaskmanager.cpp` |
| Global Pause | 全局暂停所有 worker | `pauseTask()` |
| Per-worker Pause | 只暂停指定 worker | `setWorkerPaused()` |
| Validation | 计算后正确性校验 | `src/scenes/matrix/matrixvalidation.cpp` |

### 2.3 关键模块职责

- `src/scenes/matrixscene.{h,cpp}`
  - 场景 UI、参数输入、状态展示、后端选择与编排
- `src/scenes/matrix/matrixtaskmanager.{h,cpp}`
  - Qt 后端：`QThread + MatrixWorker`
- `src/scenes/matrix/matrixstdtaskmanager.{h,cpp}`
  - std 后端：`std::thread + condition_variable + atomic`
- `src/scenes/matrix/matrixworker.{h,cpp}`
  - Qt 后端 worker，按行分批计算
- `src/scenes/matrix/matrixmultiply.{h,cpp}`
  - 纯算法核心（可单测）
- `src/scenes/matrix/matrixvalidation.{h,cpp}`
  - 完整结果验证（异步触发）

### 2.4 场景类图（细化）

```mermaid
classDiagram
    class MatrixScene {
      +onStartClicked()
      +onPauseResumeClicked()
      +onTaskCompleted()
      +onValidationFinished()
    }

    class MatrixTaskManager {
      +initialize()
      +startTask()
      +pauseTask()/resumeTask()
      +setWorkerPaused()
    }

    class MatrixStdTaskManager {
      +initialize()
      +startTask()
      +pauseTask()/resumeTask()
      +setWorkerPaused()
    }

    class MatrixWorker {
      +configure()
      +calculate()
      +pause()/resume()/stop()
    }

    class MatrixOps {
      +multiplyRowSafe()
      +multiplyBaselineSafe()
    }

    class MatrixValidation {
      +validateFull()
    }

    MatrixScene --> MatrixTaskManager : Qt backend
    MatrixScene --> MatrixStdTaskManager : std backend
    MatrixTaskManager --> MatrixWorker : manages
    MatrixWorker --> MatrixOps : compute row
    MatrixStdTaskManager --> MatrixOps : compute row
    MatrixScene --> MatrixValidation : async verify
```

### 2.5 控制语义状态机

```mermaid
stateDiagram-v2
    [*] --> Ready
    Ready --> Running : Start
    Running --> Paused : Global Pause
    Paused --> Running : Global Resume
    Running --> Stopped : Stop
    Paused --> Stopped : Stop
    Running --> Finished : Task Completed
    Finished --> Ready : Reset/New Start
    Stopped --> Ready : Reset
```

### 2.6 核心代码片段 + 讲解

#### A) 任务分片（并发负载分配）

```cpp
int rowsPerThread, remainder;
distributeWork(matrixSize, threadCount, rowsPerThread, remainder);

int startRow = 0;
for (int i = 0; i < threadCount; ++i) {
    int endRow = startRow + rowsPerThread + (i < remainder ? 1 : 0);
    // Configure in the worker thread to respect QObject affinity.
    QMetaObject::invokeMethod(ctx.worker.data(),
                              [w = ctx.worker.data(), matrixA, matrixB, matrixC,
                               startRow, endRow, matrixSize, delayMs]() {
                                  if (w) {
                                      w->configure(matrixA, matrixB, matrixC,
                                                   startRow, endRow,
                                                   matrixSize, matrixSize,
                                                   delayMs);
                                  }
                              },
                              Qt::BlockingQueuedConnection);
    startRow = endRow;
}
```

- 作用：按行区间分配任务，避免重叠写。
- 并发意义：降低锁竞争，减少数据竞争风险。
- 注意：Qt 后端的 worker 为 `QObject` 且已 `moveToThread`，配置必须在其所属线程执行。
- 代码定位：`src/scenes/matrix/matrixtaskmanager.cpp`

#### B) std 后端等待条件（全局暂停 + 线程级暂停）

```cpp
m_pauseCv.wait(lock, [this, workerId]() {
    const bool pausedByUser = (workerId >= 0
                               && workerId < static_cast<int>(m_workerPausedByUser.size())
                               && m_workerPausedByUser[static_cast<size_t>(workerId)]);
    return (!m_isPaused.load() && !pausedByUser) || m_stopRequested.load();
});
```

- 作用：统一暂停与停止唤醒条件。
- 并发意义：避免忙等，降低 CPU 空转。
- 代码定位：`src/scenes/matrix/matrixstdtaskmanager.cpp`

#### C) 每线程暂停控制（UI -> 后端）

```cpp
if (paused) {
    QMetaObject::invokeMethod(ctx.worker.data(), "pause", Qt::QueuedConnection);
} else if (!m_isPaused.load()) {
    QMetaObject::invokeMethod(ctx.worker.data(), "resume", Qt::QueuedConnection);
}
```

- 作用：在全局暂停语义之外提供线程级控制。
- 并发意义：细粒度调度实验更直观。
- 代码定位：`src/scenes/matrix/matrixtaskmanager.cpp`

#### D) 收敛信号（完成 vs 停止）

```cpp
if (completed >= total) {
    m_isRunning.store(false);
    m_isPaused.store(false);

    if (!m_anyCancelled.load()) {
        emit taskCompleted();
    } else {
        emit taskStopped();
    }
}
```

- 作用：统一任务终态收敛。
- 并发意义：防止重复完成信号与状态错乱。
- 代码定位：`src/scenes/matrix/matrixtaskmanager.cpp`, `src/scenes/matrix/matrixstdtaskmanager.cpp`

#### E) 异步验证（防止 UI 卡顿）

```cpp
auto future = QtConcurrent::run([a, b, c]() {
    return MatrixValidation::validateFull(*a, *b, *c);
});
m_validationWatcher->setFuture(future);
```

- 作用：计算后在后台验证正确性。
- 并发意义：验证复杂度高时仍保持 UI 响应。
- 代码定位：`src/scenes/matrixscene.cpp`

### 2.7 边界与风险控制

- Qt 后端资源释放注意事项：
  - `BlockingQueuedConnection` 可保证在 worker 所在线程内同步执行配置/销毁，行为更确定。
  - 但若 worker 线程长时间不返回事件循环（例如正在执行耗时计算），主线程的 blocking 调用可能等待较久。
  - 本项目在 cleanup 中优先 stop 并等待收敛；仅在 worker 可能空闲时才使用 blocking delete，否则降级为异步 delete（best-effort）。
  - 根因是“工作线程不可中断区间过长”，进一步优化应从计算可中断性（更细粒度检查 stop/更小批次/可让出事件循环）入手。

- 线程数大于行数：允许空分片 worker（no-op）
- stop during pause：必须保证最终可收敛
- 验证进行中：禁止新任务覆盖当前数据
- 验证失败：返回差异位置，便于定位

### 2.8 测试映射

- 算法与验证：`tests/test_matrixops.cpp`, `tests/test_matrixvalidation.cpp`
- Qt 后端：`tests/test_matrixtaskmanager.cpp`
- std 后端：`tests/test_matrixstdtaskmanager.cpp`

覆盖点：正常完成、空分片、停止收敛、全局暂停恢复、每线程暂停恢复。

## 3. 总结（再总）

Matrix 场景将“并发执行、控制语义、异步验证”放到同一学习案例中：
- 用双后端对比线程模型
- 用统一控制语义保证行为一致
- 用异步验证保证性能与可用性

当前阶段学习重点：
- 优先掌握任务分片、线程生命周期、`atomic/cv` 控制与收敛语义
- 弱化 UI 细节，先建立稳定的多线程思维模型

后续新增场景时，建议复用本结构：**先总览、再分解、最后总结**，确保文档既可学习也可维护。

## 4. 文档变更同步规则

- 修改暂停/恢复/停止语义：同步更新 2.1 与 2.6。
- 修改验证策略：同步更新 2.6(E) 与测试映射。
- 修改双后端差异：同步更新本文件与 `docs/design/scene-comparison.md`。
