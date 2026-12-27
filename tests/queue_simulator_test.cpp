#include "lob/queue_simulator.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <vector>

namespace {

using lob::OrderId;
using lob::Price;
using lob::Quantity;
using lob::Side;
using lob::sim::EventKind;
using lob::sim::Fill;
using lob::sim::FillKind;
using lob::sim::MarketEvent;
using lob::sim::QueueSimulator;

constexpr lob::sim::Nanoseconds kLatency = 100;

// A small recorded market: each call is one real event, 10 ns after the last.
class QueueTest : public ::testing::Test {
protected:
    void add(OrderId id, Side side, Price price, Quantity qty) {
        send({EventKind::Add, tick(), id, side, price, qty});
        book.add({id, side, price, qty});
    }
    void execute(OrderId id, Quantity qty) { remove(EventKind::Execute, id, qty); }
    void cancel(OrderId id, Quantity qty) { remove(EventKind::Cancel, id, qty); }

    // Places our order and lets enough time pass for it to arrive.
    std::uint64_t place_and_wait(Side side, Price price, Quantity qty) {
        const std::uint64_t number = sim.place(side, price, qty, now);
        wait();
        return number;
    }
    // Lets our requests arrive, using a real order far from the market.
    void wait() {
        now += kLatency;
        add(next_filler++, Side::Buy, 1, 1);
    }

    lob::OrderBook book{0, 1'000};
    QueueSimulator sim{book, kLatency};
    std::vector<Fill> fills;
    lob::sim::Nanoseconds now = 0;

private:
    lob::sim::Nanoseconds tick() { return now += 10; }
    void send(const MarketEvent& event) { sim.on_event(event, fills); }
    void remove(EventKind kind, OrderId id, Quantity qty) {
        const lob::Order* order = book.find(id);
        ASSERT_NE(order, nullptr);
        send({kind, tick(), id, order->side, order->price, qty});
        book.reduce(id, qty);
    }
    OrderId next_filler = 1'000'000;
};

TEST_F(QueueTest, JoinsBehindSharesAlreadyThere) {
    add(1, Side::Buy, 100, 50);
    add(2, Side::Buy, 100, 30);
    add(3, Side::Buy, 99, 500);  // another price doesn't count
    const auto ours = place_and_wait(Side::Buy, 100, 10);
    EXPECT_EQ(sim.shares_ahead(ours), 80u);
}

TEST_F(QueueTest, OnlyCancelsAheadMoveUsForward) {
    add(1, Side::Buy, 100, 50);
    const auto ours = place_and_wait(Side::Buy, 100, 10);
    add(2, Side::Buy, 100, 40);  // joins behind us
    EXPECT_EQ(sim.shares_ahead(ours), 50u);
    cancel(2, 40);
    EXPECT_EQ(sim.shares_ahead(ours), 50u);
    cancel(1, 20);
    EXPECT_EQ(sim.shares_ahead(ours), 30u);
    EXPECT_TRUE(fills.empty());
}

TEST_F(QueueTest, FillsOnlyAfterEveryoneAheadHasTraded) {
    add(1, Side::Buy, 100, 50);
    const auto ours = place_and_wait(Side::Buy, 100, 10);
    add(2, Side::Buy, 100, 40);
    execute(1, 50);
    EXPECT_EQ(sim.shares_ahead(ours), 0u);
    EXPECT_TRUE(fills.empty());  // the trade ended exactly in front of us
    execute(2, 4);               // this seller would have reached us first
    ASSERT_EQ(fills.size(), 1u);
    EXPECT_EQ(fills[0].order, ours);
    EXPECT_EQ(fills[0].price, 100);
    EXPECT_EQ(fills[0].qty, 4u);
    execute(2, 30);
    ASSERT_EQ(fills.size(), 2u);
    EXPECT_EQ(fills[1].qty, 6u);  // only 6 of our 10 were left
    EXPECT_EQ(fills[1].kind, FillKind::Queue);
    EXPECT_EQ(sim.open_orders(), 0u);
}

TEST_F(QueueTest, FillsWhenThePriceTradesThroughUs) {
    add(1, Side::Sell, 200, 5);
    add(2, Side::Sell, 201, 50);
    const auto ours = place_and_wait(Side::Sell, 200, 10);
    execute(1, 5);
    EXPECT_TRUE(fills.empty());
    execute(2, 50);  // buyers paid 201, so they would have taken our 200 first
    ASSERT_EQ(fills.size(), 1u);
    EXPECT_EQ(fills[0].order, ours);
    EXPECT_EQ(fills[0].price, 200);  // we get our own price
    EXPECT_EQ(fills[0].kind, FillKind::Swept);
    EXPECT_EQ(fills[0].qty, 10u);
}

TEST_F(QueueTest, TradesAtBetterPricesDoNotFillUs) {
    add(1, Side::Buy, 101, 50);
    place_and_wait(Side::Buy, 100, 10);
    execute(1, 50);
    EXPECT_TRUE(fills.empty());
}

TEST_F(QueueTest, OrderDoesNothingUntilItArrives) {
    add(1, Side::Buy, 100, 50);
    add(2, Side::Buy, 99, 50);
    const auto ours = sim.place(Side::Buy, 100, 10, now);
    execute(1, 50);
    execute(2, 50);  // traded through our price, but we weren't there yet
    EXPECT_TRUE(fills.empty());
    EXPECT_EQ(sim.shares_ahead(ours), std::nullopt);
}

TEST_F(QueueTest, CanBeFilledWhileCancelIsOnItsWay) {
    place_and_wait(Side::Buy, 100, 10);
    const auto second = place_and_wait(Side::Buy, 98, 10);
    add(1, Side::Buy, 99, 50);
    sim.cancel(1, now);  // our first order
    execute(1, 3);
    ASSERT_EQ(fills.size(), 1u);  // too late: 3 shares were filled first
    EXPECT_EQ(fills[0].qty, 3u);
    wait();
    execute(1, 5);
    EXPECT_EQ(fills.size(), 1u);
    EXPECT_EQ(sim.open_orders(), 1u);
    EXPECT_EQ(sim.shares_ahead(second), 0u);
}

TEST_F(QueueTest, PostOnlyOrderIsDroppedIfItWouldTrade) {
    add(1, Side::Sell, 101, 50);
    place_and_wait(Side::Buy, 101, 10);
    EXPECT_EQ(sim.rejected(), 1u);
    EXPECT_EQ(sim.open_orders(), 0u);
    EXPECT_TRUE(fills.empty());
}

TEST_F(QueueTest, IncomingOrderThatReachesOurPriceFillsUs) {
    add(1, Side::Buy, 100, 50);
    add(2, Side::Sell, 104, 50);
    place_and_wait(Side::Buy, 102, 10);  // we improve the price
    add(3, Side::Sell, 103, 20);
    EXPECT_TRUE(fills.empty());
    add(4, Side::Sell, 102, 7);
    ASSERT_EQ(fills.size(), 1u);
    EXPECT_EQ(fills[0].qty, 7u);
    EXPECT_EQ(fills[0].kind, FillKind::Crossed);
}

TEST_F(QueueTest, OneTradeIsNotCountedTwice) {
    place_and_wait(Side::Buy, 100, 10);
    place_and_wait(Side::Buy, 100, 10);
    add(1, Side::Buy, 99, 50);
    execute(1, 15);
    Quantity total = 0;
    for (const Fill& f : fills) total += f.qty;
    EXPECT_EQ(total, 15u);
}

}  // namespace
