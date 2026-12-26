set(BENCHMARK_ENABLE_TESTING OFF)
set(BENCHMARK_ENABLE_INSTALL OFF)
FetchContent_Declare(benchmark
  GIT_REPOSITORY https://github.com/google/benchmark.git
  GIT_TAG v1.9.1 GIT_SHALLOW TRUE SYSTEM)
FetchContent_MakeAvailable(benchmark)

add_executable(lob_bench price_bench.cpp)
target_link_libraries(lob_bench PRIVATE lob lob_options benchmark::benchmark_main)

add_executable(lob_engine_bench engine_bench.cpp)
target_link_libraries(lob_engine_bench PRIVATE lob lob_options)
