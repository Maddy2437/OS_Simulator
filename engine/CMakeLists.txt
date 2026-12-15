function(kernelx_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
    endif()
endfunction()

add_library(kernelx_engine STATIC
    src/core/SimulationClock.cpp
    src/core/SimulationEngine.cpp
    src/events/SimulationEvent.cpp
    src/events/EventQueue.cpp
    src/events/EventDispatcher.cpp
    src/events/EventLogger.cpp
    src/events/ProcessEvents.cpp
    src/events/MemoryEvents.cpp
    src/process/ContextSwitchManager.cpp
    src/process/ProcessTable.cpp
    src/process/ProcessManager.cpp
    src/process/ProcessOperations.cpp
    src/process/ReadyQueue.cpp
    src/scheduler/SchedulingPolicy.cpp
    src/scheduler/Scheduler.cpp
    src/scheduler/GanttChart.cpp
    src/scheduler/SchedulingMetrics.cpp
    src/scheduler/Simulation.cpp
    src/memory/MemoryTypes.cpp
    src/memory/PhysicalMemory.cpp
    src/memory/PageTable.cpp
    src/memory/AddressTranslator.cpp
    src/memory/MemoryStatistics.cpp
    src/memory/MemoryManager.cpp
    src/memory/Tlb.cpp
    src/memory/PageReplacement.cpp
    src/memory/MemoryPerformance.cpp
    src/memory/MemoryAccess.cpp
    src/memory/PageFaultHandler.cpp
    src/memory/PagingExperiment.cpp
    src/debugger/StateSerializer.cpp
    src/debugger/StateRestorer.cpp
    src/debugger/SnapshotValidation.cpp
    src/debugger/SnapshotManager.cpp
    src/debugger/ExecutionHistory.cpp
    src/debugger/EventReplayer.cpp
    src/debugger/StateDiff.cpp
    src/debugger/DebuggerController.cpp
    src/debugger/Timeline.cpp
)
target_compile_features(kernelx_engine PUBLIC cxx_std_20)
target_include_directories(kernelx_engine PUBLIC include)
kernelx_warnings(kernelx_engine)

add_executable(kernelx_demo src/demo.cpp)
target_link_libraries(kernelx_demo PRIVATE kernelx_engine)
kernelx_warnings(kernelx_demo)

add_executable(kernelx_process_demo src/process_demo.cpp)
target_link_libraries(kernelx_process_demo PRIVATE kernelx_engine)
kernelx_warnings(kernelx_process_demo)

add_executable(kernelx_schedule src/schedule.cpp)
target_link_libraries(kernelx_schedule PRIVATE kernelx_engine)
kernelx_warnings(kernelx_schedule)

add_executable(kernelx_memory_demo src/memory_demo.cpp)
target_link_libraries(kernelx_memory_demo PRIVATE kernelx_engine)
kernelx_warnings(kernelx_memory_demo)

add_executable(kernelx_paging src/paging.cpp)
target_link_libraries(kernelx_paging PRIVATE kernelx_engine)
kernelx_warnings(kernelx_paging)

add_executable(kernelx_debugger_demo src/debugger_demo.cpp)
target_link_libraries(kernelx_debugger_demo PRIVATE kernelx_engine)
kernelx_warnings(kernelx_debugger_demo)

if(BUILD_TESTING)
    find_package(GTest 1.12 CONFIG QUIET)
    if(NOT GTest_FOUND)
        include(FetchContent)
        set(INSTALL_GTEST OFF CACHE BOOL "")
        set(BUILD_GMOCK OFF CACHE BOOL "")
        set(gtest_force_shared_crt ON CACHE BOOL "")
        FetchContent_Declare(googletest
            URL https://codeload.github.com/google/googletest/tar.gz/refs/tags/v1.15.2
            URL_HASH SHA256=7b42b4d6ed48810c5362c265a17faebe90dc2373c885e5216439d37927f02926
        )
        FetchContent_MakeAvailable(googletest)
    endif()
    add_executable(kernelx_tests
        tests/core_tests.cpp
        tests/dispatcher_tests.cpp
        tests/kernel_tests.cpp
        tests/cancellation_tests.cpp
        tests/process_data_tests.cpp
        tests/process_operations_tests.cpp
        tests/process_manager_tests.cpp
        tests/scheduling_tests.cpp
        tests/scheduling_integration_tests.cpp
        tests/memory_data_tests.cpp
        tests/memory_translation_tests.cpp
        tests/memory_integration_tests.cpp
        tests/tlb_tests.cpp
        tests/replacement_policy_tests.cpp
        tests/paging_integration_tests.cpp
        tests/paging_trace_tests.cpp
        tests/snapshot_tests.cpp
        tests/debugger_tests.cpp
        tests/replay_integration_tests.cpp
        tests/system_tests.cpp
    )
    target_link_libraries(kernelx_tests PRIVATE kernelx_engine GTest::gtest_main)
    kernelx_warnings(kernelx_tests)
    include(GoogleTest)
    gtest_discover_tests(kernelx_tests)
endif()

option(KERNELX_BUILD_BENCHMARKS "Build the standalone simulation benchmark" OFF)
if(KERNELX_BUILD_BENCHMARKS)
    add_executable(kernelx_system_benchmark benchmarks/system_benchmark.cpp)
    target_link_libraries(kernelx_system_benchmark PRIVATE kernelx_engine)
    kernelx_warnings(kernelx_system_benchmark)
    add_executable(kernelx_debugger_benchmark benchmarks/debugger_benchmark.cpp)
    target_link_libraries(kernelx_debugger_benchmark PRIVATE kernelx_engine)
    kernelx_warnings(kernelx_debugger_benchmark)
    add_executable(kernelx_benchmark benchmarks/kernel_benchmark.cpp)
    target_link_libraries(kernelx_benchmark PRIVATE kernelx_engine)
    kernelx_warnings(kernelx_benchmark)
    add_executable(kernelx_schedule_benchmark benchmarks/scheduling_benchmark.cpp)
    target_link_libraries(kernelx_schedule_benchmark PRIVATE kernelx_engine)
    kernelx_warnings(kernelx_schedule_benchmark)
endif()
