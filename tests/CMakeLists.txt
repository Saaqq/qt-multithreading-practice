cmake_minimum_required(VERSION 3.16)

# Tests are built only when BUILD_TESTING is ON (controlled by include(CTest)).

set(TEST_INCLUDE_DIRS
    ${CMAKE_SOURCE_DIR}/src
)

function(add_qt_test exe_name)
    # Use plain add_executable to ensure a normal console entry point on Windows.
    add_executable(${exe_name} ${ARGN})
    set_target_properties(${exe_name} PROPERTIES
        AUTOMOC ON
        AUTOUIC OFF
        AUTORCC OFF
    )
    target_include_directories(${exe_name} PRIVATE ${TEST_INCLUDE_DIRS})
    target_link_libraries(${exe_name} PRIVATE
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Test
    )
    add_test(NAME ${exe_name} COMMAND ${exe_name})
endfunction()

add_qt_test(test_calctimer
    test_calctimer.cpp
    ${CMAKE_SOURCE_DIR}/src/utils/calctimer.cpp
)

add_qt_test(test_matrixops
    test_matrixops.cpp
    ${CMAKE_SOURCE_DIR}/src/scenes/matrix/matrixmultiply.cpp
)

add_qt_test(test_matrixvalidation
    test_matrixvalidation.cpp
    ${CMAKE_SOURCE_DIR}/src/scenes/matrix/matrixmultiply.cpp
    ${CMAKE_SOURCE_DIR}/src/scenes/matrix/matrixvalidation.cpp
)

add_qt_test(test_matrixtaskmanager
    test_matrixtaskmanager.cpp
    ${CMAKE_SOURCE_DIR}/src/utils/calctimer.cpp
    ${CMAKE_SOURCE_DIR}/src/scenes/matrix/matrixmultiply.cpp
    ${CMAKE_SOURCE_DIR}/src/scenes/matrix/matrixworker.cpp
    ${CMAKE_SOURCE_DIR}/src/scenes/matrix/matrixtaskmanager.cpp
)

target_link_libraries(test_matrixtaskmanager PRIVATE Qt${QT_VERSION_MAJOR}::Concurrent)

add_qt_test(test_matrixstdtaskmanager
    test_matrixstdtaskmanager.cpp
    ${CMAKE_SOURCE_DIR}/src/utils/calctimer.cpp
    ${CMAKE_SOURCE_DIR}/src/scenes/matrix/matrixmultiply.cpp
    ${CMAKE_SOURCE_DIR}/src/scenes/matrix/matrixstdtaskmanager.cpp
)

add_qt_test(test_boundedqueue
    test_boundedqueue.cpp
)

add_qt_test(test_producerconsumermanager
    test_producerconsumermanager.cpp
    ${CMAKE_SOURCE_DIR}/src/utils/calctimer.cpp
    ${CMAKE_SOURCE_DIR}/src/scenes/producerconsumer/producerconsumermanager.cpp
)
