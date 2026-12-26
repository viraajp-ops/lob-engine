#include "lob/order_book.hpp"

#include <gtest/gtest.h>

#include <optional>

namespace {

using lob::Order;
using lob::OrderBook;
using lob::Side;

TEST(OrderBook, StartsEmpty) {
    OrderBook book;
    EXPECT_EQ(book.size(), 0u);
    EXPECT_EQ(book.best_bid(), std::nullopt);
    EXPECT_EQ(book.best_ask(), std::nullopt);
    EXPECT_EQ(book.best_order(Side::Buy), nullptr);
}

TEST(OrderBook, TracksBestPrices) {
    OrderBook book;
    EXPECT_TRUE(book.add({1, Side::Buy, 100, 10}));
    EXPECT_TRUE(book.add({2, Side::Buy, 102, 10}));
    EXPECT_TRUE(book.add({3, Side::Sell, 107, 10}));
    EXPECT_TRUE(book.add({4, Side::Sell, 105, 10}));
    EXPECT_EQ(book.best_bid(), 102);
    EXPECT_EQ(book.best_ask(), 105);
}

TEST(OrderBook, RejectsDuplicateIdAndZeroQuantity) {
    OrderBook book;
    EXPECT_TRUE(book.add({1, Side::Buy, 100, 10}));
    EXPECT_FALSE(book.add({1, Side::Sell, 105, 5}));
    EXPECT_FALSE(book.add({2, Side::Buy, 100, 0}));
    EXPECT_EQ(book.size(), 1u);
    EXPECT_EQ(book.best_ask(), std::nullopt);
}

TEST(OrderBook, CancelRemovesEmptyLevel) {
    OrderBook book;
    book.add({1, Side::Buy, 100, 10});
    book.add({2, Side::Buy, 102, 10});
    EXPECT_TRUE(book.cancel(2));
    EXPECT_EQ(book.best_bid(), 100);
    EXPECT_FALSE(book.cancel(2));
    EXPECT_FALSE(book.contains(2));
    EXPECT_TRUE(book.add({2, Side::Sell, 105, 1}));  // the id is free again
}

TEST(OrderBook, KeepsTimePriority) {
    OrderBook book;
    book.add({1, Side::Sell, 105, 10});
    book.add({2, Side::Sell, 105, 20});
    book.add({3, Side::Sell, 105, 30});
    EXPECT_EQ(book.quantity_at(Side::Sell, 105), 60u);
    book.cancel(2);  // from the middle
    EXPECT_EQ(book.best_order(Side::Sell)->id, 1u);
    book.cancel(1);
    EXPECT_EQ(book.best_order(Side::Sell)->id, 3u);
    EXPECT_EQ(book.quantity_at(Side::Sell, 105), 30u);
    EXPECT_EQ(book.quantity_at(Side::Sell, 999), 0u);
}

TEST(OrderBook, ReduceKeepsPriorityAndRemovesAtZero) {
    OrderBook book;
    book.add({1, Side::Buy, 100, 10});
    book.add({2, Side::Buy, 100, 10});
    EXPECT_TRUE(book.reduce(1, 4));
    EXPECT_EQ(book.best_order(Side::Buy)->id, 1u);
    EXPECT_EQ(book.best_order(Side::Buy)->qty, 6u);
    EXPECT_FALSE(book.reduce(1, 7));  // more than remains: no change
    EXPECT_FALSE(book.reduce(1, 0));
    EXPECT_FALSE(book.reduce(9, 1));
    EXPECT_TRUE(book.reduce(1, 6));
    EXPECT_FALSE(book.contains(1));
    EXPECT_EQ(book.best_order(Side::Buy)->id, 2u);
}

TEST(OrderBook, FindsNextBestAcrossGapsAndRejectsOutOfRange) {
    OrderBook book(100, 200);
    EXPECT_FALSE(book.add({1, Side::Buy, 99, 10}));
    EXPECT_FALSE(book.add({1, Side::Sell, 201, 10}));
    EXPECT_TRUE(book.add({1, Side::Buy, 100, 10}));  // both ends of the range are valid
    EXPECT_TRUE(book.add({2, Side::Buy, 150, 10}));
    EXPECT_TRUE(book.add({3, Side::Sell, 200, 10}));
    EXPECT_TRUE(book.add({4, Side::Sell, 160, 10}));
    book.cancel(2);
    book.cancel(4);
    EXPECT_EQ(book.best_bid(), 100);
    EXPECT_EQ(book.best_ask(), 200);
    book.cancel(1);
    book.cancel(3);
    EXPECT_EQ(book.best_bid(), std::nullopt);
    EXPECT_EQ(book.best_ask(), std::nullopt);
}

}  // namespace
