#include "lob/backtest.hpp"

#include <gtest/gtest.h>

#include <optional>

namespace {

using lob::OrderId;
using lob::Price;
using lob::Quantity;
using lob::Side;
using namespace lob::sim;

TEST(JoinBest, QuotesTheBestPricesWithinTheInventoryLimit) {
    lob::OrderBook book(0, 1'000);
    book.add({1, Side::Buy, 100, 10});
    book.add({2, Side::Sell, 103, 10});
    JoinBest strategy(100, 300);

    EXPECT_EQ(strategy.quotes(book, 0).bid, 100);
    EXPECT_EQ(strategy.quotes(book, 0).ask, 103);
    EXPECT_EQ(strategy.quotes(book, 200).bid, 100);  // one more buy reaches exactly 300
    EXPECT_EQ(strategy.quotes(book, 201).bid, std::nullopt);
    EXPECT_EQ(strategy.quotes(book, 300).ask, 103);  // we still want to sell
    EXPECT_EQ(strategy.quotes(book, -200).ask, 103);
    EXPECT_EQ(strategy.quotes(book, -201).ask, std::nullopt);
    EXPECT_EQ(strategy.quotes(book, -300).bid, 100);
}

class BacktestTest : public ::testing::Test {
protected:
    static Config config(bool front_of_queue = false) {
        Config c;
        c.order_size = 10;
        c.latency = 5;
        c.rebate_per_share = 0;
        c.taker_fee_per_share = 0;
        c.start = 0;
        c.stop = 1'000'000;
        c.front_of_queue = front_of_queue;
        return c;
    }

    void run(Backtester& b) {
        auto add = [&](OrderId id, Side side, Price price, Quantity qty) {
            now += 10;
            b.before_change({EventKind::Add, now, id, side, price, qty});
            book.add({id, side, price, qty});
            b.after_message(now);
        };
        auto execute = [&](OrderId id, Quantity qty) {
            now += 10;
            const lob::Order order = *book.find(id);
            b.before_change({EventKind::Execute, now, id, order.side, order.price, qty});
            book.reduce(id, qty);
            b.after_message(now);
        };
        add(1, Side::Buy, 100, 50);
        add(2, Side::Sell, 102, 50);  // now both sides exist, so we quote 100 and 102
        add(3, Side::Buy, 100, 50);   // behind us
        add(4, Side::Sell, 102, 50);
        execute(1, 50);
        execute(3, 10);  // fills our bid at 100
        execute(2, 50);
        execute(4, 10);  // fills our ask at 102
    }

    lob::OrderBook book{0, 1'000};
    JoinBest strategy{10, 100};
    Nanoseconds now = 0;
};

TEST_F(BacktestTest, EarnsTheSpreadWhenBothSidesFill) {
    Backtester b(book, strategy, config());
    run(b);
    const Result r = b.finish();
    ASSERT_EQ(r.fills.size(), 2u);
    EXPECT_EQ(r.fills[0].side, Side::Buy);
    EXPECT_EQ(r.fills[1].side, Side::Sell);
    EXPECT_EQ(r.final_inventory, 0);
    EXPECT_EQ(r.largest_inventory, 10);
    EXPECT_EQ(r.net_profit(), 10 * 2 * kMoneyPerTick);  // 10 shares, 2 cents each
}

TEST_F(BacktestTest, PretendingToBeFirstGivesMoreFills) {
    Backtester b(book, strategy, config(true));
    run(b);
    EXPECT_GT(b.finish().shares_traded, 20);
}

TEST_F(BacktestTest, ChargesForClosingInventory) {
    Config c = config();
    c.taker_fee_per_share = 30;
    Backtester b(book, strategy, c);
    auto step = [&](EventKind kind, OrderId id, Side side, Price price, Quantity qty) {
        now += 10;
        b.before_change({kind, now, id, side, price, qty});
        kind == EventKind::Add ? book.add({id, side, price, qty}) : book.reduce(id, qty);
        b.after_message(now);
    };
    step(EventKind::Add, 1, Side::Buy, 100, 50);
    step(EventKind::Add, 2, Side::Sell, 102, 50);
    step(EventKind::Add, 3, Side::Buy, 100, 50);
    step(EventKind::Execute, 1, Side::Buy, 100, 50);
    step(EventKind::Execute, 3, Side::Buy, 100, 10);  // we buy 10 at 100
    const Result r = b.finish();
    EXPECT_EQ(r.final_inventory, 10);
    EXPECT_EQ(r.profit_at_mid, 10 * kMoneyPerTick);           // worth 101 each
    EXPECT_EQ(r.closing_cost, 10 * kMoneyPerTick + 10 * 30);  // sold at 100, plus the fee
    EXPECT_EQ(r.analysis.spread_earned() + r.analysis.inventory_profit(),
              r.profit_at_mid - r.rebates);  // the two parts explain everything
    EXPECT_EQ(r.analysis.spread_earned(), 10 * kMoneyPerTick);
}

}  // namespace
