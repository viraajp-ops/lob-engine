include(GoogleTest)
add_executable(lob_tests price_test.cpp order_book_test.cpp matching_engine_test.cpp random_test.cpp id_map_test.cpp itch_test.cpp queue_simulator_test.cpp portfolio_test.cpp backtest_test.cpp fill_analysis_test.cpp
  imbalance_strategy_test.cpp)
target_link_libraries(lob_tests PRIVATE lob lob_options GTest::gtest_main)
gtest_discover_tests(lob_tests)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME data_tools COMMAND Python3::Interpreter
  ${CMAKE_CURRENT_SOURCE_DIR}/data_tools_test.py $<TARGET_FILE:itch_extract> $<TARGET_FILE:itch_check>)
add_executable(ofi_tests ofi_test.cpp)
target_link_libraries(ofi_tests PRIVATE lob_ofi lob_options GTest::gtest_main)
gtest_discover_tests(ofi_tests)
add_executable(signal_tests signal_test_test.cpp)
target_link_libraries(signal_tests PRIVATE lob_signal lob_options GTest::gtest_main)
gtest_discover_tests(signal_tests)
