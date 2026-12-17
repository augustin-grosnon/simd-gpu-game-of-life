include(FetchContent)

set(
    RAYLIB_VERSION
    5.5
)

find_package(
    raylib
    ${RAYLIB_VERSION}
    QUIET
)

if (NOT raylib_FOUND)
    FetchContent_Declare(
        raylib
        DOWNLOAD_EXTRACT_TIMESTAMP OFF
        URL https://github.com/raysan5/raylib/archive/refs/tags/${RAYLIB_VERSION}.tar.gz
        SYSTEM
    )

    FetchContent_MakeAvailable(
        raylib
    )
endif()

file(READ Grid.frag GRID_SHADER)

configure_file(
    GridShader.hpp.in
    generated/GridShader.hpp
    @ONLY
)

add_executable(
    gosperf
    Viewer.cpp
    main.cpp
)

target_include_directories(
    gosperf
    PRIVATE
        .
        ${CMAKE_CURRENT_BINARY_DIR}/generated
)

target_link_libraries(
    gosperf
    PRIVATE
        Life
        raylib
)
