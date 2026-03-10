# PROJECT_CONTEXT_FOR_AI (tests/)

This folder contains automated tests (QtTest) and is integrated with CTest via `tests/CMakeLists.txt`.

## Test Targets
- `test_calctimer` (`tests/test_calctimer.cpp`)
  - Covers `Utils::CalcTimer` state transitions and basic timing behavior.

- `test_matrixops` (`tests/test_matrixops.cpp`)
  - Covers `MatrixOps` pure algorithm functions (normal + boundary cases).

- `test_matrixtaskmanager` (`tests/test_matrixtaskmanager.cpp`)
  - Integration-style tests for `MatrixTaskManager` + `MatrixWorker`.
  - Uses a `QCoreApplication` event loop (custom `main`) so queued signals and worker batches can run.

## How To Run
```bash
cmake -S . -B build-tests -DBUILD_TESTING=ON
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

## Writing New Tests
- Prefer small deterministic matrices (e.g. 2x2, 5x5, 20x20).
- Avoid relying on wall-clock timing; use `QTRY_*` with reasonable timeouts.
- For thread-related tests, ensure the event loop exists (`QCoreApplication`).
