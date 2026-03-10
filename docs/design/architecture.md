# Architecture

> 本文档只描述平台级共性架构，不描述某个场景的实现细节。
> 场景级线程模型、运行流程、控制语义请看 `docs/design/scenes/*.md`。

## 1. 平台目标

- 以统一的场景框架承载多线程学习内容
- 让不同场景可以独立演进、统一接入
- 保持可扩展、可测试、可维护

## 2. 分层设计（平台共性）

- **App Shell Layer**：`MainWindow`
  - 构建导航与内容容器，承载场景入口
- **Scene Orchestration Layer**：`SceneManager` + `IScene`
  - 场景注册、切换、生命周期调用
- **Scene Implementation Layer**：具体场景（如 Matrix）
  - 实现场景业务与交互（细节不在本文展开）
- **Verification & Test Layer**：场景测试/验证模块
  - 由场景文档定义策略，平台层只定义接入方式

## 3. 平台编排流程图

```mermaid
flowchart TD
    MW[MainWindow] -->|set container| SM[SceneManager]
    MW -->|register scenes| SM
    SM -->|manage| IS[IScene Interface]
    IS -->|implemented by| S1[Scene A]
    IS -->|implemented by| S2[Scene B]

    MW -->|navigation changed| SW[Scene Switch]
    SW --> SM
    SM -->|cleanup old scene| OLD[Current Scene]
    SM -->|initialize new scene| NEW[Target Scene]
```

## 4. 平台核心类图

```mermaid
classDiagram
    class IScene {
      <<interface>>
      +sceneName() QString
      +contentWidget() QWidget*
      +initialize() void
      +cleanup() void
    }

    class SceneManager {
      +instance() SceneManager*
      +setStackWidget(QStackedWidget*)
      +registerScene(IScene*)
      +switchScene(int)
      +currentScene() IScene*
    }

    class MainWindow {
      +setupUI()
      +registerBuiltInScenes()
    }

    class MatrixScene

    MainWindow --> SceneManager : uses
    SceneManager --> IScene : manages
    IScene <|.. MatrixScene : implements
```

## 5. 平台生命周期（通用）

```mermaid
sequenceDiagram
    participant U as User
    participant MW as MainWindow
    participant SM as SceneManager
    participant OS as Old Scene
    participant NS as New Scene

    U->>MW: 选择场景
    MW->>SM: switchScene(index)
    SM->>OS: cleanup()
    SM->>NS: initialize()
    SM->>MW: setCurrentWidget(contentWidget)
```

说明：
- `registerScene(...)` 只负责注册场景与将 `contentWidget()` 放入容器，不触发 `initialize()`。
- 场景的激活（initialize）与停用（cleanup）统一由 `switchScene(...)` 触发，保证语义唯一且可预测。

## 6. 设计原则

- **边界清晰**：平台只定义“怎么接入场景”，不定义“场景内部怎么并发执行”
- **单一职责**：场景对外遵循 `IScene`，内部策略由场景自己负责
- **可扩展性**：新增场景不影响平台主流程
- **可维护性**：平台文档稳定，场景变更只改场景文档

## 7. 扩展规范

新增场景时：
1. 实现 `IScene`
2. 在 `MainWindow` 注册场景
3. 在 `docs/design/scenes/` 新增对应场景文档
4. 在 `docs/design/scene-comparison.md` 增加对比行
