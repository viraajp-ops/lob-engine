include(GoogleTest)
add_executable(lob_tests price_test.cpp order_book_test.cpp matching_engine_test.cpp random_test.cpp id_map_test.cpp itch_test.cpp queue_simulator_test.cpp portfolio_test.cpp backtest_test.cpp fill_analysis_test.cpp
  imbalance_strategy_test.cpp)
target_link_libraries(lob_tests PRIVATE lob lob_options GTest::gtest_main)
gtest_discover_tests(lob_tests)
