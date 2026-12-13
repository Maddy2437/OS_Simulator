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
)
target_compile_features(kernelx_engine PUBLIC cxx_std_20)
target_include_directories(kernelx_engine PUBLIC include)
kernelx_warnings(kernelx_engine)

add_executable(kernelx_demo src/demo.cpp)
target_link_libraries(kernelx_demo PRIVATE kernelx_engine)
kernelx_warnings(kernelx_demo)
