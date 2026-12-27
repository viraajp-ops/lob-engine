#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>

#include "lob/portfolio.hpp"
#include "lob/queue_simulator.hpp"

namespace lob::sim {

// Explains trading profit (before rebates) by splitting it into two parts:
//   spread earned:    how much better than the midpoint our fills were
//   inventory profit: what the shares we held gained or lost as the midpoint moved
// The two always add up exactly to the total.
//
// It also measures markouts: how good our fills look a while later. If the price
// tends to move against us after a fill, the markout falls below the spread earned.
class FillAnalysis {
public:
    static constexpr std::array<Nanoseconds, 5> kHorizons = {
        10'000'000, 100'000'000, 1'000'000'000, 10'000'000'000, 60'000'000'000};

    struct Markout {
        Money total = 0;
        std::int64_t shares = 0;  // fills too close to the end of the day are left out
    };

    struct KindStats {
        std::int64_t shares = 0;
        Money spread_earned = 0;
        Markout after_one_second;
    };

    void on_fill(const Fill& fill);
    // Call with the best prices after every message. `inventory` is what we hold now.
    void on_quote(Nanoseconds now, Price bid, Price ask, std::int64_t inventory);

    [[nodiscard]] Money spread_earned() const { return spread_earned_; }
    [[nodiscard]] Money inventory_profit() const { return inventory_profit_; }
    [[nodiscard]] const KindStats& by_kind(FillKind kind) const {
        return kinds_[static_cast<std::size_t>(kind)];
    }
    [[nodiscard]] const Markout& markout(std::size_t horizon) const { return markouts_[horizon]; }

private:
    // Prices here are bid + ask, which is twice the midpoint, so half cents stay exact.
    static constexpr Money kMoneyPerHalfTick = kMoneyPerTick / 2;

    // What a fill is worth if the midpoint is `twice_mid / 2`: positive is good for us.
    [[nodiscard]] static Money value(const Fill& fill, Price twice_mid);

    Price twice_mid_ = 0;
    bool has_mid_ = false;
    Money spread_earned_ = 0;
    Money inventory_profit_ = 0;
    std::array<std::deque<Fill>, kHorizons.size()> waiting_;  // fills not yet old enough
    std::array<Markout, kHorizons.size()> markouts_;
    std::array<KindStats, 3> kinds_;  // indexed by FillKind
};

}  // namespace lob::sim
