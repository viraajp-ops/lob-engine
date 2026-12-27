#include "lob/fill_analysis.hpp"

#include <gtest/gtest.h>

namespace {

using lob::Side;
using namespace lob::sim;

constexpr Nanoseconds kSecond = 1'000'000'000;

TEST(FillAnalysis, SpreadEarnedIsTheDistanceFromTheMidpoint) {
    FillAnalysis a;
    a.on_quote(0, 100, 102, 0);  // midpoint 101
    a.on_fill({1, Side::Buy, 100, 10, 1});
    EXPECT_EQ(a.spread_earned(), 10 * kMoneyPerTick);
    a.on_fill({2, Side::Sell, 102, 10, 2});
    EXPECT_EQ(a.spread_earned(), 20 * kMoneyPerTick);
    a.on_fill({3, Side::Sell, 100, 10, 3});  // sold below the midpoint: a loss
    EXPECT_EQ(a.spread_earned(), 10 * kMoneyPerTick);
}

TEST(FillAnalysis, InventoryGainsAndLosesWithTheMidpoint) {
    FillAnalysis a;
    a.on_quote(0, 100, 102, 0);
    a.on_quote(1, 101, 102, 50);  // up half a cent while we hold 50 shares
    EXPECT_EQ(a.inventory_profit(), 50 * kMoneyPerTick / 2);
    a.on_quote(2, 103, 104, -10);  // up two cents while we are short 10
    EXPECT_EQ(a.inventory_profit(), 50 * kMoneyPerTick / 2 - 10 * 2 * kMoneyPerTick);
}

TEST(FillAnalysis, MarkoutUsesThePriceInForceAtThatTime) {
    FillAnalysis a;
    a.on_quote(0, 100, 102, 0);
    a.on_fill({1, Side::Buy, 100, 10, 0});
    a.on_quote(kSecond / 2, 98, 100, 10);   // midpoint falls to 99
    a.on_quote(2 * kSecond, 200, 202, 10);  // after one second, 99 was still the midpoint
    const FillAnalysis::Markout& one_second = a.markout(2);
    EXPECT_EQ(one_second.shares, 10);
    EXPECT_EQ(one_second.total, -10 * kMoneyPerTick);
    EXPECT_EQ(a.markout(4).shares, 0);  // a minute hasn't passed yet
}

}  // namespace
