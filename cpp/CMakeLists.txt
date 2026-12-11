cmake_minimum_required(VERSION 3.20)
project(LR4 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)   # std::counting_semaphore, std::barrier
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Threads REQUIRED)

add_library(lr4 STATIC src/race.cpp src/maternity.cpp src/banker.cpp)
target_include_directories(lr4 PUBLIC include)
target_link_libraries(lr4 PUBLIC Threads::Threads)
target_compile_options(lr4 PRIVATE -Wall -Wextra)

foreach(app task1_race task2_maternity task3_banker)
    add_executable(${app} apps/${app}.cpp)
    target_link_libraries(${app} PRIVATE lr4)
endforeach()

include(FetchContent)
FetchContent_Declare(googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_Declare(benchmark
    URL https://github.com/google/benchmark/archive/refs/tags/v1.9.1.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest benchmark)

enable_testing()
add_executable(lr4_tests tests/lr4_tests.cpp)
target_link_libraries(lr4_tests PRIVATE lr4 GTest::gtest_main)
include(GoogleTest)
gtest_discover_tests(lr4_tests)

add_executable(sync_bench bench/sync_bench.cpp)
target_link_libraries(sync_bench PRIVATE lr4 benchmark::benchmark)
target_link_libraries(sync_bench PRIVATE benchmark::benchmark_main)
