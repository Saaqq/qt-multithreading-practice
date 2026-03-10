cmake_minimum_required(VERSION 3.16)

project(DisThreadTools VERSION 0.1 LANGUAGES CXX)

# -------------------------------
# 1. 基础配置
# -------------------------------
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(WIN32)
    set(CMAKE_WIN32_EXECUTABLE TRUE)
endif()

set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# -------------------------------
# 2. Qt 自动处理
# -------------------------------
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# -------------------------------
# 3. 查找 Qt 包
# -------------------------------
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Concurrent Svg Test)

# -------------------------------
# 4. 文件收集 (路径已更新为 src/ 下)
# -------------------------------
# 为了方便管理，使用相对路径，基于 src 目录

# UI 模块
set(SRC_UI
    src/ui/mainwindow.cpp
    src/ui/mainwindow.h
    src/ui/mainwindow.ui
    src/ui/cellwidget.cpp
    src/ui/cellwidget.h
    src/ui/UTaskListWidget.cpp
    src/ui/UTaskListWidget.h
    src/ui/styleSheet.h
)

# 核心逻辑模块
set(SRC_CORE
    src/core/iscene.h
    src/core/scenemanager.cpp
    src/core/scenemanager.h
)

# 场景业务模块
set(SRC_SCENES_PRODUCER_CONSUMER
    src/scenes/producerconsumer/taskitem.h
    src/scenes/producerconsumer/boundedqueue.h
    src/scenes/producerconsumer/producerconsumertypes.h
    src/scenes/producerconsumer/producerconsumermanager.cpp
    src/scenes/producerconsumer/producerconsumermanager.h
    src/scenes/producerconsumerscene.cpp
    src/scenes/producerconsumerscene.h
)

set(SRC_SCENES_MATRIX
    src/scenes/matrix/matrixmultiply.cpp
    src/scenes/matrix/matrixmultiply.h
    src/scenes/matrix/matrixvalidation.cpp
    src/scenes/matrix/matrixvalidation.h
    src/scenes/matrix/matrixtypes.h
    src/scenes/matrix/matrixstdtaskmanager.cpp
    src/scenes/matrix/matrixstdtaskmanager.h
    src/scenes/matrix/matrixworker.cpp
    src/scenes/matrix/matrixworker.h
    src/scenes/matrix/matrixtaskmanager.h
    src/scenes/matrix/matrixtaskmanager.cpp
    src/scenes/matrixscene.cpp
    src/scenes/matrixscene.h
)

set(SRC_SCENES
    ${SRC_SCENES_PRODUCER_CONSUMER}
    ${SRC_SCENES_MATRIX}
)

# 工具模块
set(SRC_UTILS
    src/utils/calctimer.h
    src/utils/calctimer.cpp
)

# 入口
set(SRC_MAIN
    src/main.cpp
)

# 资源 (路径更新)
set(PROJECT_RESOURCES
    resources/resources.qrc
)

# 合并
set(ALL_SRCS
    ${SRC_MAIN}
    ${SRC_UI}
    ${SRC_CORE}
    ${SRC_SCENES}
    ${SRC_UTILS}
    ${PROJECT_RESOURCES}
)

# -------------------------------
# 5. 创建目标
# -------------------------------
if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(DisThreadTools
        MANUAL_FINALIZATION
        ${ALL_SRCS}
    )
else()
    if(ANDROID)
        add_library(DisThreadTools SHARED ${ALL_SRCS})
    else()
        add_executable(DisThreadTools ${ALL_SRCS})
    endif()
endif()

# -------------------------------
# 6. IDE 分组 (虚拟目录，不影响物理文件)
# -------------------------------
source_group("Source Files\\Main" FILES ${SRC_MAIN})
source_group("Source Files\\UI" FILES ${SRC_UI})
source_group("Source Files\\Core" FILES ${SRC_CORE})
source_group("Source Files\\Scenes\\ProducerConsumer" FILES ${SRC_SCENES_PRODUCER_CONSUMER})
source_group("Source Files\\Scenes\\Matrix" FILES ${SRC_SCENES_MATRIX})
source_group("Source Files\\Utils" FILES ${SRC_UTILS})
source_group("Resources" FILES ${PROJECT_RESOURCES})

# -------------------------------
# 7. 包含目录与链接
# -------------------------------
target_include_directories(DisThreadTools PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src      # 将 src 加入包含路径，这样代码里 #include "ui/mainwindow.h" 或直接 "mainwindow.h" 都可以
    ${CMAKE_CURRENT_BINARY_DIR}
)

target_link_libraries(DisThreadTools PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Concurrent
    Qt${QT_VERSION_MAJOR}::Svg
)

if(WIN32)
    target_link_libraries(DisThreadTools PRIVATE Dwmapi)
endif()

# -------------------------------
# 8. 属性与安装
# -------------------------------
set_target_properties(DisThreadTools PROPERTIES
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

include(GNUInstallDirs)
install(TARGETS DisThreadTools
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(DisThreadTools)
endif()

# -------------------------------
# 9. Tests (QtTest + CTest)
# -------------------------------
include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
