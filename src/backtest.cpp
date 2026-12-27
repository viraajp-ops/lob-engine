#include "lob/backtest.hpp"

#include <algorithm>
#include <cstdlib>

namespace lob::sim {

Quotes JoinBest::quotes(const OrderBook& market, std::int64_t inventory) {
    Quotes wanted;
    if(inventory + order_size_ <= max_inventory_) wanted.bid = market.best_bid();
    if(inventory - order_size_ >= -max_inventory_) wanted.ask = market.best_ask();
    return wanted;
}

Backtester::Backtester(const OrderBook& market, Strategy& strategy, const Config& config)
    : market_(market),
      strategy_(strategy),
      config_(config),
      simulator_(market, config.latency, config.front_of_queue),
      portfolio_(config.rebate_per_share),
      next_sample_(config.start) {}

void Backtester::before_change(const MarketEvent& event) {
    if (stopped_) return;
    new_fills_.clear();
    simulator_.on_event(event, new_fills_);
    for (const Fill& fill : new_fills_) {
        portfolio_.on_fill(fill);
        result_.analysis.on_fill(fill);
        result_.fills.push_back(fill);
        result_.largest_inventory =
            std::max<std::int64_t>(result_.largest_inventory, std::abs(portfolio_.inventory()));
    }
}

void Backtester::after_message(Nanoseconds now) {
    if (stopped_ || now < config_.start) return;
    if (now >= config_.stop) {
        close_books();
        return;
    }
    const auto bid = market_.best_bid();
    const auto ask = market_.best_ask();
    if (!bid || !ask || *bid >= *ask) return;
    last_bid_ = *bid;
    last_ask_ = *ask;
    result_.analysis.on_quote(now, *bid, *ask, portfolio_.inventory());

    if (now >= next_sample_) {
        result_.samples.push_back(
            {now, portfolio_.profit(*bid, *ask), portfolio_.inventory(), *bid, *ask});
        next_sample_ = (now / (60 * Config::kSecond) + 1) * 60 * Config::kSecond;
    }

    const Quotes wanted = strategy_.quotes(market_, portfolio_.inventory());
    update_quote(bid_, Side::Buy, wanted.bid, now);
    update_quote(ask_, Side::Sell, wanted.ask, now);
}

void Backtester::update_quote(Quote& quote, Side side, std::optional<Price> wanted,
                              Nanoseconds now) {
    if (quote.active && !simulator_.is_open(quote.order)) quote.active = false;  // filled or rejected
    if (quote.active && wanted != quote.price) {
        simulator_.cancel(quote.order, now);
        quote.active = false;
    }
    if (!quote.active && wanted) {
        quote = {simulator_.place(side, *wanted, config_.order_size, now), *wanted, true};
        ++result_.orders_sent;
    }
}

// Works out the final numbers, closing any inventory at the last prices we saw.
void Backtester::close_books() {
    stopped_ = true;
    const std::int64_t inventory = portfolio_.inventory();
    const std::int64_t shares = std::abs(inventory);
    result_.final_inventory = inventory;
    result_.profit_at_mid = portfolio_.profit(last_bid_, last_ask_);
    result_.closing_cost = shares * (last_ask_ - last_bid_) * kMoneyPerTick / 2 +
                           shares * config_.taker_fee_per_share;
    result_.rebates = portfolio_.rebates();
    result_.shares_traded = portfolio_.shares_traded();
    result_.rejected = simulator_.rejected();
}

Result Backtester::finish() {
    if (!stopped_) close_books();
    return result_;
}

}  // namespace lob::sim
