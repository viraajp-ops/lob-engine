#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "lob/fill_analysis.hpp"
#include "lob/portfolio.hpp"
#include "lob/queue_simulator.hpp"

namespace lob::sim {

// The prices a strategy wants to quote right now; nullopt means no order on that side.
struct Quotes {
    std::optional<Price> bid;
    std::optional<Price> ask;
};

class Strategy {
public:
    Strategy() = default;
    Strategy(const Strategy&) = delete;
    Strategy& operator=(const Strategy&) = delete;
    virtual ~Strategy() = default;

    // Called after every message while both sides of the market have orders.
    [[nodiscard]] virtual Quotes quotes(const OrderBook& market, std::int64_t inventory) = 0;
};

// Always joins the best bid and best ask, unless that could push inventory past the limit.
class JoinBest : public Strategy {
public:
    JoinBest(Quantity order_size, std::int64_t max_inventory)
        : order_size_(order_size), max_inventory_(max_inventory) {}

    [[nodiscard]] Quotes quotes(const OrderBook& market, std::int64_t inventory) override;

private:
    std::int64_t order_size_;
    std::int64_t max_inventory_;
};

struct Config {
    static constexpr Nanoseconds kSecond = 1'000'000'000;

    Quantity order_size = 100;
    Nanoseconds latency = 100'000;                     // 100 microseconds
    Money rebate_per_share = 20;                       // $0.0020 received when resting
    Money taker_fee_per_share = 30;                    // $0.0030 paid to close at the end
    Nanoseconds start = (9 * 60 + 35) * 60 * kSecond;  // 09:35
    Nanoseconds stop = (15 * 60 + 55) * 60 * kSecond;  // 15:55
    bool front_of_queue = false;                       // unrealistic: pretend nobody is ahead
};

struct Sample {  // taken once a minute, for charts
    Nanoseconds time;
    Money profit;
    std::int64_t inventory;
    Price bid;
    Price ask;
};

struct Result {
    std::vector<Fill> fills;
    std::vector<Sample> samples;
    FillAnalysis analysis;
    Money profit_at_mid = 0;  // with leftover inventory valued at the midpoint
    Money closing_cost = 0;   // half the spread plus fees to get rid of it
    Money rebates = 0;        // already included in profit_at_mid
    std::int64_t final_inventory = 0;
    std::int64_t largest_inventory = 0;  // largest position held, long or short
    std::int64_t shares_traded = 0;
    std::uint64_t orders_sent = 0;
    std::uint64_t rejected = 0;

    [[nodiscard]] Money net_profit() const { return profit_at_mid - closing_cost; }
};

// Runs one strategy through one day of market events.
class Backtester {
public:
    // `market` and `strategy` must outlive the backtester.
    Backtester(const OrderBook& market, Strategy& strategy, const Config& config);

    void before_change(const MarketEvent& event);  // call before each change to the book
    void after_message(Nanoseconds now);           // call once the book is up to date
    [[nodiscard]] Result finish();                 // call once, at the end

private:
    struct Quote {  // the order we currently have on one side
        std::uint64_t order = 0;
        Price price = 0;
        bool active = false;
    };

    void update_quote(Quote& quote, Side side, std::optional<Price> wanted, Nanoseconds now);
    void close_books();

    const OrderBook& market_;
    Strategy& strategy_;
    Config config_;
    QueueSimulator simulator_;
    Portfolio portfolio_;
    Quote bid_;
    Quote ask_;
    Result result_;
    std::vector<Fill> new_fills_;
    Nanoseconds next_sample_ = 0;
    Price last_bid_ = 0;  // last prices seen with both sides present
    Price last_ask_ = 0;
    bool stopped_ = false;
};

}  // namespace lob::sim
