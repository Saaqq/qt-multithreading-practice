# Design Docs Navigation

本目录用于维护项目的核心设计信息，面向开发者与贡献者。

建议阅读顺序：
1. `docs/design/architecture.md`
2. `docs/design/scene-comparison.md`
3. `docs/design/scenes/matrix.md`
4. `docs/design/scenes/producer-consumer.md`

维护规则：
- 修改平台级架构/场景接入机制：更新 `architecture.md`
- 新增或修改场景：更新对应 `docs/design/scenes/<scene>.md`
- 场景能力有变化（线程模型/流程/验证策略）：同步更新 `scene-comparison.md`

边界约定：
- `architecture.md` 只写平台共性，不写某一场景内部实现细节
- 场景内部类图、运行时流程、状态机统一写在 `scenes/<scene>.md`

说明：
- 当前阶段不引入 ADR 文档目录，保持“少而精”。
- 后续场景增加时，只需新增场景文档并在对比文档中追加一行。
