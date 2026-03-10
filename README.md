# Qt Multi-threading Practice Platform (DisThreadTools)

[![Qt](https://img.shields.io/badge/Qt-6.x-41CD52)](https://www.qt.io/)
[![C++](https://img.shields.io/badge/C%2B%2B-17-00599C)](https://isocpp.org/)
[![CMake](https://img.shields.io/badge/CMake-3.16+-064F8C)](https://cmake.org/)

一个基于 Qt Widgets 的多线程技术实战演练平台。项目以“场景（Scene）”组织多线程学习内容，当前已实现矩阵计算场景与生产者-消费者场景。

## Features
- 场景化导航：左侧切换场景，右侧展示内容
- 核心架构：`IScene` + `SceneManager` 管理场景生命周期
- 双执行引擎：矩阵场景支持 `Qt QThread` 与 `std::thread`
- 线程控制：支持全局暂停/恢复、每线程暂停/继续
- 结果验证：支持 `不验证/验证`，验证异步执行避免阻塞 UI
- 任务流向可视化：生产者-消费者场景支持按 `taskId` 观察任务从生产到消费的过程
- 测试体系：QtTest + CTest，覆盖算法、验证、管理器逻辑

## Quick Start

Requirements
- Qt 6 (Widgets / Concurrent / Svg / Test)
- CMake >= 3.16
- C++17 compiler

Build
```bash
cmake -S . -B build
cmake --build build
```

Note: Use the root `CMakeLists.txt` as the only build entry.

Run
- Windows: `build\\DisThreadTools.exe`
- macOS/Linux: `./build/DisThreadTools`

Test
```bash
cmake -S . -B build-tests -DBUILD_TESTING=ON
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

## Documentation

- 设计文档导航：`docs/design/README.md`
- 主设计文档：`docs/design/architecture.md`
- 场景对比：`docs/design/scene-comparison.md`
- 矩阵场景详细设计：`docs/design/scenes/matrix.md`
- 生产者-消费者场景详细设计：`docs/design/scenes/producer-consumer.md`

## Demo Video

- 视频文件：[`docs/assets/disvideo.mp4`](docs/assets/disvideo.mp4)
- 封面图：`docs/assets/disvideo.png`
- GIF 预览：`docs/assets/disvideo.gif`

<video src="docs/assets/disvideo.mp4" poster="docs/assets/disvideo.png" controls preload="metadata" width="960"></video>

![Demo GIF](docs/assets/disvideo.gif)

## License

This project is licensed under the MIT License. See `LICENSE` for details.
