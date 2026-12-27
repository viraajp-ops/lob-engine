#include "lob/portfolio.hpp"

#include <gtest/gtest.h>

namespace {

using lob::Side;
using lob::sim::Fill;
using lob::sim::Money;
using lob::sim::Portfolio;

constexpr Money kDollar = 10'000;

TEST(Portfolio, EarnsTheSpreadOnARoundTrip) {
    Portfolio p;
    p.on_fill({1, Side::Buy, 15'000, 100, 0});  // buy 100 at $150.00
    EXPECT_EQ(p.inventory(), 100);
    EXPECT_EQ(p.cash(), -15'000 * kDollar);
    p.on_fill({2, Side::Sell, 15'002, 100, 0});  // sell 100 at $150.02
    EXPECT_EQ(p.inventory(), 0);
    EXPECT_EQ(p.shares_traded(), 200);
    EXPECT_EQ(p.profit(1, 99'999), 2 * kDollar);  // flat, so prices don't matter
}

TEST(Portfolio, ValuesInventoryAtTheMidpoint) {
    Portfolio p;
    p.on_fill({1, Side::Buy, 15'000, 100, 0});
    EXPECT_EQ(p.profit(15'000, 15'001), kDollar / 2);  // midpoint is half a cent higher
    EXPECT_EQ(p.profit(14'990, 14'992), -9 * kDollar);
}

TEST(Portfolio, ShortPositionGainsWhenPriceFalls) {
    Portfolio p;
    p.on_fill({1, Side::Sell, 15'000, 100, 0});
    EXPECT_EQ(p.inventory(), -100);
    EXPECT_EQ(p.profit(14'899, 14'901), 100 * kDollar);
    EXPECT_EQ(p.profit(15'099, 15'101), -100 * kDollar);
}

TEST(Portfolio, AddsRebatesForEveryShare) {
    Portfolio p(20);  // $0.0020 per share
    p.on_fill({1, Side::Buy, 15'000, 100, 0});
    p.on_fill({2, Side::Sell, 15'000, 100, 0});
    EXPECT_EQ(p.rebates(), 4'000);  // 200 shares: $0.40
    EXPECT_EQ(p.profit(15'000, 15'001), 4'000);
}

}  // namespace
