cmake_minimum_required(VERSION 3.25)

project(
    simd-gpu-game-of-life
    VERSION 1.0.0
    LANGUAGES CXX
)

option(
    GAME_OF_LIFE_BUILD_VIEWER
    "Build the viewer"
    ON
)

option(
    GAME_OF_LIFE_BUILD_TESTS
    "Build tests"
    OFF
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (MSVC)
    message(FATAL_ERROR "Use GCC (MinGW-w64) or Clang, the kernels need GNU vector extensions")
endif()

add_compile_options(
    -Wall
    -Wextra
    -Wpedantic
)

set(OPENCL_INCLUDE_DIRS "$ENV{OPENCL_INCLUDE_DIRS}" CACHE STRING "Folders with the Khronos OpenCL and OpenCL C++ headers, searched before the system ones")
if (OPENCL_INCLUDE_DIRS)
    include_directories(BEFORE SYSTEM ${OPENCL_INCLUDE_DIRS})
endif ()

find_package(OpenCL REQUIRED)
find_package(Threads REQUIRED)

set_property(
    DIRECTORY
    APPEND
    PROPERTY CMAKE_CONFIGURE_DEPENDS
        src/Gpu/Step.cl
)

file(READ src/Gpu/Step.cl STEP_SOURCE)

configure_file(
    src/Gpu/StepSource.hpp.in
    generated/Gpu/StepSource.hpp
    @ONLY
)

add_library(
    Life
    STATIC
    src/Engine.cpp
    src/Grid.cpp
    src/Pattern.cpp
    src/Profile.cpp
    src/System.cpp

    src/Cpu/Bands.cpp
    src/Cpu/ByteGrid.cpp
    src/Cpu/CpuEngine.cpp
    src/Cpu/CpuKernel.cpp
    src/Cpu/StepRows64.cpp
    src/Cpu/StepRowsBytes.cpp

    src/Gpu/GpuEngine.cpp
)

target_include_directories(
    Life
    PUBLIC
        include
    PRIVATE
        src
        ${CMAKE_CURRENT_BINARY_DIR}/generated
)

target_compile_definitions(
    Life
    PRIVATE
        CL_HPP_ENABLE_EXCEPTIONS
        CL_TARGET_OPENCL_VERSION=120
        CL_HPP_TARGET_OPENCL_VERSION=120
        CL_HPP_MINIMUM_OPENCL_VERSION=120
)

target_link_libraries(
    Life
    PRIVATE
        OpenCL::OpenCL
    PUBLIC
        Threads::Threads
)

set_source_files_properties(
    src/Cpu/StepRows64.cpp
    src/Cpu/StepRowsBytes.cpp
    PROPERTIES
        COMPILE_OPTIONS "-fno-tree-vectorize"
)

if (CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64")
    target_sources(
        Life
        PRIVATE
            src/Cpu/StepRowsAvx2.cpp
            src/Cpu/StepRowsAvx512.cpp
    )

    set_source_files_properties(
        src/Cpu/StepRowsAvx2.cpp
        PROPERTIES
            COMPILE_OPTIONS "-mavx2"
    )

    set_source_files_properties(
        src/Cpu/StepRowsAvx512.cpp
        PROPERTIES
            COMPILE_OPTIONS "-mavx512f;-mavx512bw;-mavx512vbmi2"
    )
endif()

add_executable(
    benchmark
    benchmarks/Engines.cpp
    benchmarks/Measure.cpp
)

target_link_libraries(
    benchmark
    PRIVATE
        Life
)

add_executable(
    benchmark-optimizations
    benchmarks/Measure.cpp
    benchmarks/Optimizations.cpp
)

target_link_libraries(
    benchmark-optimizations
    PRIVATE
        Life
)

if (GAME_OF_LIFE_BUILD_VIEWER)
    add_subdirectory(viewer)
endif()

if (GAME_OF_LIFE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
