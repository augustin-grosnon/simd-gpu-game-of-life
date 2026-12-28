include(FetchContent)

find_package(
    GTest
    CONFIG QUIET
)

if (NOT GTest_FOUND)
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip
    )

    FetchContent_MakeAvailable(
        googletest
    )
endif()

add_executable(
    LifeTest
    BandsTest.cpp
    EngineTest.cpp
    GridTest.cpp
    PatternTest.cpp
    ProfileTest.cpp
)

target_include_directories(
    LifeTest
    PRIVATE
        ${PROJECT_SOURCE_DIR}/src
)

target_compile_definitions(
    LifeTest
    PRIVATE
        PATTERNS_DIRECTORY="${PROJECT_SOURCE_DIR}/patterns"
)

target_link_libraries(
    LifeTest
    PRIVATE
        Life
        GTest::gtest_main
)

add_test(
    NAME LifeTest
    COMMAND LifeTest
)

set_tests_properties(
    LifeTest
    PROPERTIES
        ENVIRONMENT "LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/leaks.supp"
)
