#include "lob/matching_engine.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <vector>

namespace {

using lob::MatchingEngine;
using lob::OrderType;
using lob::Side;
using lob::Trade;
using Trades = std::vector<Trade>;

class Matching : public ::testing::Test {
protected:
    MatchingEngine engine;
    Trades trades;
};

TEST_F(Matching, RestsWhenPricesDoNotCross) {
    EXPECT_TRUE(engine.submit({1, Side::Buy, 100, 10}, OrderType::Limit, trades));
    EXPECT_TRUE(engine.submit({2, Side::Sell, 101, 10}, OrderType::Limit, trades));
    EXPECT_TRUE(trades.empty());
    EXPECT_EQ(engine.book().best_bid(), 100);
    EXPECT_EQ(engine.book().best_ask(), 101);
}

TEST_F(Matching, ExactFillUsesMakerPrice) {
    engine.submit({1, Side::Sell, 100, 10}, OrderType::Limit, trades);
    engine.submit({2, Side::Buy, 105, 10}, OrderType::Limit, trades);
    EXPECT_EQ(trades, (Trades{{1, 2, 100, 10}}));
    EXPECT_EQ(engine.book().size(), 0u);
}

TEST_F(Matching, EqualPricesCross) {
    engine.submit({1, Side::Buy, 100, 10}, OrderType::Limit, trades);
    engine.submit({2, Side::Sell, 100, 10}, OrderType::Limit, trades);
    EXPECT_EQ(trades, (Trades{{1, 2, 100, 10}}));
}

TEST_F(Matching, PartiallyFilledMakerStays) {
    engine.submit({1, Side::Sell, 100, 10}, OrderType::Limit, trades);
    engine.submit({2, Side::Buy, 100, 4}, OrderType::Limit, trades);
    EXPECT_EQ(trades, (Trades{{1, 2, 100, 4}}));
    EXPECT_EQ(engine.book().quantity_at(Side::Sell, 100), 6u);
    EXPECT_EQ(engine.book().best_bid(), std::nullopt);
}

TEST_F(Matching, LimitRemainderRests) {
    engine.submit({1, Side::Sell, 100, 4}, OrderType::Limit, trades);
    engine.submit({2, Side::Buy, 100, 10}, OrderType::Limit, trades);
    EXPECT_EQ(trades, (Trades{{1, 2, 100, 4}}));
    EXPECT_EQ(engine.book().quantity_at(Side::Buy, 100), 6u);
    EXPECT_EQ(engine.book().best_ask(), std::nullopt);
}

TEST_F(Matching, SweepsLevelsInPriceThenTimeOrder) {
    engine.submit({1, Side::Sell, 101, 5}, OrderType::Limit, trades);
    engine.submit({2, Side::Sell, 100, 5}, OrderType::Limit, trades);
    engine.submit({3, Side::Sell, 100, 5}, OrderType::Limit, trades);
    engine.submit({4, Side::Sell, 102, 5}, OrderType::Limit, trades);
    engine.submit({5, Side::Buy, 101, 20}, OrderType::Limit, trades);
    EXPECT_EQ(trades, (Trades{{2, 5, 100, 5}, {3, 5, 100, 5}, {1, 5, 101, 5}}));
    EXPECT_EQ(engine.book().best_bid(), 101);
    EXPECT_EQ(engine.book().quantity_at(Side::Buy, 101), 5u);
    EXPECT_EQ(engine.book().best_ask(), 102);
}

TEST_F(Matching, MarketOrderIgnoresPriceAndNeverRests) {
    EXPECT_TRUE(engine.submit({1, Side::Buy, 0, 5}, OrderType::Market, trades));
    EXPECT_TRUE(trades.empty());
    engine.submit({2, Side::Sell, 100, 5}, OrderType::Limit, trades);
    engine.submit({3, Side::Sell, 200, 5}, OrderType::Limit, trades);
    engine.submit({4, Side::Buy, 0, 12}, OrderType::Market, trades);
    EXPECT_EQ(trades, (Trades{{2, 4, 100, 5}, {3, 4, 200, 5}}));
    EXPECT_EQ(engine.book().size(), 0u);
}

TEST_F(Matching, IocRespectsPriceAndNeverRests) {
    engine.submit({1, Side::Buy, 100, 5}, OrderType::Limit, trades);
    engine.submit({2, Side::Buy, 98, 5}, OrderType::Limit, trades);
    engine.submit({3, Side::Sell, 99, 8}, OrderType::IOC, trades);
    EXPECT_EQ(trades, (Trades{{1, 3, 100, 5}}));
    EXPECT_EQ(engine.book().best_ask(), std::nullopt);
    EXPECT_EQ(engine.book().best_bid(), 98);
}

TEST_F(Matching, RejectsInvalidOrdersWithoutTrading) {
    engine.submit({1, Side::Sell, 100, 5}, OrderType::Limit, trades);
    EXPECT_FALSE(engine.submit({1, Side::Buy, 100, 5}, OrderType::Limit, trades));
    EXPECT_FALSE(engine.submit({2, Side::Buy, 100, 0}, OrderType::Limit, trades));
    EXPECT_TRUE(trades.empty());
    EXPECT_EQ(engine.book().quantity_at(Side::Sell, 100), 5u);
}

}  // namespace
