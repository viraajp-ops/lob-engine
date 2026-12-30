#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "lob/itch.hpp"

namespace lob::ofi {

using Shares = std::int64_t;  // signed, because imbalances can be negative

// The best bid and ask. Prices are in cents (ticks), quantities in shares.
struct Quote {
    Price bid_price;
    Shares bid_qty;
    Price ask_price;
    Shares ask_qty;
    bool operator==(const Quote&) const = default;
};

// Queue sizes next to price changes, summed so that Python can average them
// over any window.
struct Depth {
    Shares bid_sum = 0;
    std::int64_t bid_count = 0;
    Shares ask_sum = 0;
    std::int64_t ask_count = 0;
};

// The research rules, written in src/ofi_rules.cpp.
[[nodiscard]] Shares contribution(const Quote& before, const Quote& after);
[[nodiscard]] bool price_changed(const Quote& before, const Quote& after);
void add_depth(const Quote& before, const Quote& after, Depth& depth);

// Everything measured in one interval.
struct Row {
    std::int64_t start = 0;      // seconds since midnight
    double mid_start = 0;        // midpoint in ticks when the interval begins
    double mid_end = 0;          // and when it ends
    Shares ofi = 0;
    Shares ofi_same_price = 0;   // leaves out updates that changed a best price
    Shares trade_imbalance = 0;  // bought minus sold, visible orders only
    Shares volume = 0;
    std::int64_t updates = 0;    // changes of the best bid or ask
    Shares queue_sum = 0;        // bid + ask size, summed over the updates
    Depth depth;
    Price spread_end = 0;
    Shares bid_qty_end = 0;
    Shares ask_qty_end = 0;
    bool bad = false;            // a side was empty or the book was crossed
};

// Turns one stock's ITCH messages into rows of equal length, from 9:30 to 16:00.
class Extractor {
public:
    explicit Extractor(std::string_view symbol, std::int64_t interval_seconds = 10);
    Extractor(const Extractor&) = delete;  // the listener points at this object
    Extractor& operator=(const Extractor&) = delete;

    void on_message(std::span<const std::uint8_t> message);
    // Closes the day and returns all rows. Call once.
    [[nodiscard]] std::vector<Row> finish();
    [[nodiscard]] const itch::Stats& stats() const { return builder_.stats(); }

    static constexpr std::int64_t kOpen = 34'200;   // 9:30 in seconds since midnight
    static constexpr std::int64_t kClose = 57'600;  // 16:00

private:
    void advance_to(std::size_t interval);
    void begin_row();
    void end_row();
    void on_trade(const sim::MarketEvent& event);
    void on_quote(const std::optional<Quote>& now);

    itch::BookBuilder builder_;
    std::int64_t interval_seconds_;
    std::size_t row_count_;
    std::vector<Row> rows_;
    std::optional<Quote> quote_;      // current quote; empty if one-sided or crossed
    double last_mid_ = 0;             // midpoint of the last usable quote
    bool in_hours_ = false;
};

}  // namespace lob::ofi
