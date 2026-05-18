cmake_minimum_required(VERSION 3.16)

project(resource_monitor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_TESTING "Build tests" ON)

add_library(resource_monitor_core
    backend/src/http_server.cpp
    backend/src/json.cpp
    backend/src/proc_reader.cpp
    backend/src/sampler.cpp
)

target_include_directories(resource_monitor_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/backend/include
)

target_compile_options(resource_monitor_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(resource-monitor-server backend/src/main.cpp)
target_link_libraries(resource-monitor-server PRIVATE resource_monitor_core pthread)
target_compile_options(resource-monitor-server PRIVATE -Wall -Wextra -Wpedantic)

include(CTest)
if(BUILD_TESTING)
    find_package(GTest QUIET)
    if(NOT GTest_FOUND)
        include(FetchContent)
        FetchContent_Declare(
            googletest
            URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
            URL_HASH SHA256=1f357c27ca988c3f7c6b4bf68a9395005ac6761f034046e9dde0896e3aba00e4
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        )
        set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
        FetchContent_MakeAvailable(googletest)
    endif()

    add_executable(resource_monitor_tests
        tests/proc_reader_tests.cpp
        tests/sampler_tests.cpp
    )
    target_link_libraries(resource_monitor_tests PRIVATE resource_monitor_core GTest::gtest pthread)
    target_compile_options(resource_monitor_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME resource_monitor_tests COMMAND resource_monitor_tests)
endif()
