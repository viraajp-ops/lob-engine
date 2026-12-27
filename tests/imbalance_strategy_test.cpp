#include "lob/imbalance_strategy.hpp"

#include <gtest/gtest.h>

#include <optional>

namespace {

using lob::Side;
using lob::sim::ImbalanceStrategy;

TEST(ImbalanceStrategy, ZeroThresholdBehavesLikeJoinBest) {
    lob::OrderBook book(0, 1'000);
    book.add({1, Side::Buy, 100, 1});
    book.add({2, Side::Sell, 101, 999});
    ImbalanceStrategy strategy(100, 500, 0.0, 0.0);
    EXPECT_EQ(strategy.quotes(book, 0).bid, 100);
    EXPECT_EQ(strategy.quotes(book, 0).ask, 101);
    EXPECT_EQ(strategy.quotes(book, 500).bid, std::nullopt);
    EXPECT_EQ(strategy.quotes(book, -500).ask, std::nullopt);
}

TEST(ImbalanceStrategy, StepsAwayFromTheWeakSide) {
    lob::OrderBook book(0, 1'000);
    book.add({1, Side::Buy, 100, 200});
    book.add({2, Side::Sell, 101, 800});  // imbalance 0.2: the price looks likely to fall
    ImbalanceStrategy strategy(100, 500, 0.3, 0.0);
    EXPECT_EQ(strategy.quotes(book, 0).bid, std::nullopt);
    EXPECT_EQ(strategy.quotes(book, 0).ask, 101);

    book.add({3, Side::Buy, 100, 2'000});  // imbalance 2200/3000: now buyers dominate
    EXPECT_EQ(strategy.quotes(book, 0).bid, 100);
    EXPECT_EQ(strategy.quotes(book, 0).ask, std::nullopt);
}

TEST(ImbalanceStrategy, SkewMakesALongPositionEasierToSell) {
    lob::OrderBook book(0, 1'000);
    book.add({1, Side::Buy, 100, 500});
    book.add({2, Side::Sell, 101, 500});  // imbalance 0.5
    ImbalanceStrategy strategy(100, 500, 0.6, 0.5);
    EXPECT_EQ(strategy.quotes(book, 0).bid, std::nullopt);  // flat: too picky for both
    EXPECT_EQ(strategy.quotes(book, 0).ask, std::nullopt);
    EXPECT_EQ(strategy.quotes(book, 250).ask, 101);  // long: selling now needs only 0.35
    EXPECT_EQ(strategy.quotes(book, 250).bid, std::nullopt);
    EXPECT_EQ(strategy.quotes(book, -250).bid, 100);
    EXPECT_EQ(strategy.quotes(book, -250).ask, std::nullopt);
}

}  // namespace
