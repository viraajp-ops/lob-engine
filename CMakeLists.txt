cmake_minimum_required(VERSION 3.25)
project(lob_engine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)            # -std=c++20, not gnu++20
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)    # lets clangd understand the project

option(LOB_SANITIZE "Build with ASan and UBSan" OFF)
option(LOB_BUILD_BENCH "Build benchmarks" ON)
option(LOB_NATIVE "Tune for this machine's CPU" OFF)

include(FetchContent)
set(INSTALL_GTEST OFF)
FetchContent_Declare(googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG v1.15.2 GIT_SHALLOW TRUE SYSTEM)
FetchContent_MakeAvailable(googletest)

# Settings carried by targets, not set globally, so they never leak
# into GoogleTest or Google Benchmark.
add_library(lob_options INTERFACE)
target_compile_options(lob_options INTERFACE
  -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
  -Wnon-virtual-dtor -Wold-style-cast -Werror)
if(LOB_SANITIZE)
  target_compile_options(lob_options INTERFACE
    -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
  target_link_options(lob_options INTERFACE -fsanitize=address,undefined)
endif()
if(LOB_NATIVE)
  if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
    target_compile_options(lob_options INTERFACE -mcpu=native)
  else()
    target_compile_options(lob_options INTERFACE -march=native)
  endif()
endif()

add_library(lob src/price.cpp src/order_book.cpp src/matching_engine.cpp src/itch.cpp src/queue_simulator.cpp src/portfolio.cpp src/backtest.cpp src/fill_analysis.cpp
  src/backtest_runner.cpp src/imbalance_strategy.cpp)
target_include_directories(lob PUBLIC include)
target_link_libraries(lob PRIVATE lob_options)

add_executable(itch_replay apps/itch_replay.cpp)
target_link_libraries(itch_replay PRIVATE lob lob_options)

add_executable(itch_extract apps/itch_extract.cpp)
target_link_libraries(itch_extract PRIVATE lob lob_options)

add_executable(itch_check apps/itch_check.cpp)
target_link_libraries(itch_check PRIVATE lob lob_options)

add_executable(backtest apps/backtest.cpp)
target_link_libraries(backtest PRIVATE lob lob_options)

add_executable(sweep apps/sweep.cpp)
target_link_libraries(sweep PRIVATE lob lob_options)

add_executable(study apps/study.cpp)
target_link_libraries(study PRIVATE lob lob_options)

add_library(lob_ofi src/ofi.cpp src/ofi_rules.cpp)
target_link_libraries(lob_ofi PUBLIC lob PRIVATE lob_options)

add_executable(ofi_extract apps/ofi_extract.cpp)
target_link_libraries(ofi_extract PRIVATE lob_ofi lob_options)

add_library(lob_signal src/signal_test.cpp src/signal_rules.cpp)
target_link_libraries(lob_signal PUBLIC lob PRIVATE lob_options)

add_executable(signal_study apps/signal_study.cpp)
target_link_libraries(signal_study PRIVATE lob_signal lob_options)

enable_testing()
add_subdirectory(tests)
if(LOB_BUILD_BENCH)
  add_subdirectory(bench)
endif()
