#include "lob/signal_test.hpp"

namespace lob::sim {

namespace {

// Share of the waiting quantity that is on the bid, from 0 to 1.
double bid_share(const OrderBook& market, Price bid, Price ask) {
    const double buyers = static_cast<double>(market.quantity_at(Side::Buy, bid));
    const double sellers = static_cast<double>(market.quantity_at(Side::Sell, ask));
    return buyers / (buyers + sellers);
}

}  // namespace

Quotes PatientStrategy::quotes(const OrderBook& market, std::int64_t inventory) {
    Quotes wanted;
    const auto bid = market.best_bid();
    const auto ask = market.best_ask();
    if (!bid || !ask) return wanted;
    const double share = bid_share(market, *bid, *ask);
    buying_ = keep_quoting(buying_, share, enter_, leave_);
    selling_ = keep_quoting(selling_, 1.0 - share, enter_, leave_);
    if (buying_ && inventory + order_size_ <= max_inventory_) wanted.bid = bid;
    if (selling_ && inventory - order_size_ >= -max_inventory_) wanted.ask = ask;
    return wanted;
}

void TakerTest::after_message(Nanoseconds now, const OrderBook& market) {
    const Config hours;  // the same trading hours as the passive strategies
    // Until this message the previous prices were in force, so orders due by now get those.
    if (state_ == State::Entering && due_ <= now) {
        entry_ = current_;
        state_ = State::Holding;
        due_ += hold_;
    }
    if (state_ == State::Holding && due_ <= now) {
        const double move = static_cast<double>(current_.bid + current_.ask - entry_.bid -
                                                entry_.ask) / 2.0;
        midpoint_gain_ += side_ == Side::Buy ? move : -move;
        profit_ += round_trip(side_, entry_, current_, fee_);
        ++trades_;
        state_ = State::Idle;
    }

    const auto bid = market.best_bid();
    const auto ask = market.best_ask();
    if (!bid || !ask || *bid >= *ask) return;
    current_ = {*bid, *ask};
    if (state_ != State::Idle || now < hours.start || now + latency_ + hold_ >= hours.stop) return;
    const double share = bid_share(market, *bid, *ask);
    if (share < threshold_ && 1.0 - share < threshold_) return;
    side_ = share >= threshold_ ? Side::Buy : Side::Sell;
    state_ = State::Entering;
    due_ = now + latency_;
}

}  // namespace lob::sim
