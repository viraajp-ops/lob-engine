#include "lob/signal_test.hpp"

#include <gtest/gtest.h>

#include <optional>

namespace {

using lob::Side;
using lob::sim::BestPrices;
using lob::sim::keep_quoting;
using lob::sim::PatientStrategy;
using lob::sim::round_trip;
using lob::sim::TakerTest;

TEST(SignalRules, KeepQuotingHasTwoThresholds) {
    EXPECT_TRUE(keep_quoting(false, 0.6, 0.5, 0.2));   // strong: join
    EXPECT_TRUE(keep_quoting(false, 0.5, 0.5, 0.2));   // exactly at the threshold: join
    EXPECT_FALSE(keep_quoting(false, 0.3, 0.5, 0.2));  // not in the queue: do not join
    EXPECT_TRUE(keep_quoting(true, 0.3, 0.5, 0.2));    // in the queue: keep the place
    EXPECT_TRUE(keep_quoting(true, 0.2, 0.5, 0.2));
    EXPECT_FALSE(keep_quoting(true, 0.1, 0.5, 0.2));   // about to be run over: leave
}

TEST(SignalRules, RoundTripPaysTheSpreadAndTwoFees) {
    const BestPrices in{1000, 1001};
    EXPECT_NEAR(round_trip(Side::Buy, in, in, 0.3), -1.6, 1e-9);            // nothing moved
    EXPECT_NEAR(round_trip(Side::Buy, in, {1003, 1004}, 0.3), 1.4, 1e-9);   // up 3, bought
    EXPECT_NEAR(round_trip(Side::Sell, in, in, 0.3), -1.6, 1e-9);
    EXPECT_NEAR(round_trip(Side::Sell, in, {996, 998}, 0.3), 1.4, 1e-9);    // down, sold
}

TEST(PatientStrategy, KeepsItsPlaceUntilTheSignalIsBad) {
    lob::OrderBook book(0, 1'000);
    book.add({1, Side::Buy, 100, 300});
    book.add({2, Side::Sell, 101, 300});
    PatientStrategy strategy(100, 500, 0.5, 0.2);
    EXPECT_EQ(strategy.quotes(book, 0).bid, 100);
    EXPECT_EQ(strategy.quotes(book, 0).ask, 101);
    book.add({3, Side::Sell, 101, 400});  // share 0.3
    EXPECT_EQ(strategy.quotes(book, 0).bid, 100);
    book.add({4, Side::Sell, 101, 2'000});  // share 0.1
    EXPECT_EQ(strategy.quotes(book, 0).bid, std::nullopt);
    book.cancel(4);  // back to 0.3, but the place is gone: wait for 0.5
    EXPECT_EQ(strategy.quotes(book, 0).bid, std::nullopt);
    EXPECT_EQ(strategy.quotes(book, -500).ask, std::nullopt);  // inventory limit
}

TEST(TakerTest, TradesAtThePricesInForceWhenOrdersArrive) {
    constexpr std::uint64_t kStart = (9 * 60 + 35) * 60 * std::uint64_t{1'000'000'000};
    lob::OrderBook book(0, 2'000);
    TakerTest taker(0.9, 50, 1'000, 0.3);  // latency 50 ns, hold 1000 ns
    book.add({1, Side::Buy, 1000, 900});
    book.add({2, Side::Sell, 1001, 100});
    taker.after_message(kStart, book);  // 90% on the bid: buy, arriving at +50
    book.cancel(2);
    book.add({3, Side::Sell, 1002, 900});
    taker.after_message(kStart + 20, book);  // the ask moves away before we arrive
    book.cancel(1);
    book.add({4, Side::Buy, 1001, 900});
    taker.after_message(kStart + 60, book);  // too late: we bought at 1002 at +50
    book.cancel(3);
    book.add({5, Side::Sell, 1006, 900});
    book.add({6, Side::Buy, 1005, 900});
    taker.after_message(kStart + 1'049, book);  // in force when we sell at +1050
    EXPECT_EQ(taker.trades(), 0);
    book.cancel(6);
    taker.after_message(kStart + 1'050, book);
    EXPECT_EQ(taker.trades(), 1);
    EXPECT_NEAR(taker.midpoint_gain(), 1005.5 - 1001.0, 1e-9);
    EXPECT_NEAR(taker.profit(), 1005 - 1002 - 0.6, 1e-9);
}

}  // namespace
