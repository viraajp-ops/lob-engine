#pragma once

#include <cstdint>
#include <optional>

#include "lob/backtest.hpp"

namespace lob::sim {

// The research rules, written in src/signal_rules.cpp.

// Should we have an order on this side? `share` is the part of the waiting shares that is
// on our side, from 0 to 1. `quoting` says whether we have an order there already.
[[nodiscard]] bool keep_quoting(bool quoting, double share, double enter, double leave);

struct BestPrices {
    Price bid = 0;
    Price ask = 0;
};

// Profit in cents per share of crossing the spread to get in and again to get out.
// `side` is the side of the first trade. `fee` is in cents per share per trade.
[[nodiscard]] double round_trip(Side side, const BestPrices& in, const BestPrices& out,
                                double fee);

// Joins the best prices, but is slow to give up a place in the queue.
class PatientStrategy : public Strategy {
public:
    PatientStrategy(Quantity order_size, std::int64_t max_inventory, double enter, double leave)
        : order_size_(order_size), max_inventory_(max_inventory), enter_(enter), leave_(leave) {}

    [[nodiscard]] Quotes quotes(const OrderBook& market, std::int64_t inventory) override;

private:
    std::int64_t order_size_;
    std::int64_t max_inventory_;
    double enter_;
    double leave_;
    bool buying_ = false;
    bool selling_ = false;
};

// Crosses the spread when one side holds at least `threshold` of the waiting shares, holds
// for `hold`, and crosses back. One trade at a time; each order takes `latency` to arrive.
class TakerTest {
public:
    TakerTest(double threshold, Nanoseconds latency, Nanoseconds hold, double fee)
        : threshold_(threshold), latency_(latency), hold_(hold), fee_(fee) {}

    // Call after every message, with the book up to date.
    void after_message(Nanoseconds now, const OrderBook& market);

    [[nodiscard]] std::int64_t trades() const { return trades_; }
    [[nodiscard]] double midpoint_gain() const { return midpoint_gain_; }  // total, cents
    [[nodiscard]] double profit() const { return profit_; }                // total, cents

private:
    enum class State : std::uint8_t { Idle, Entering, Holding };

    double threshold_;
    Nanoseconds latency_;
    Nanoseconds hold_;
    double fee_;
    State state_ = State::Idle;
    Side side_ = Side::Buy;
    Nanoseconds due_ = 0;  // when our next order reaches the exchange
    BestPrices current_;
    BestPrices entry_;
    std::int64_t trades_ = 0;
    double midpoint_gain_ = 0;
    double profit_ = 0;
};

}  // namespace lob::sim
