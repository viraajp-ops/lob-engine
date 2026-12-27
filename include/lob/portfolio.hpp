#pragma once

#include <cstdint>

#include "lob/queue_simulator.hpp"

namespace lob::sim {

// Money in units of 1/10000 of a dollar, so $1.00 is 10,000. Integers keep it exact.
using Money = std::int64_t;

inline constexpr Money kMoneyPerTick = 100;  // book prices are in cents

// Cash and inventory of our simulated trading.
class Portfolio {
public:
    // `rebate_per_share` is what the exchange pays us for each share filled while
    // resting; use a negative number for a fee.
    explicit Portfolio(Money rebate_per_share = 0) : rebate_per_share_(rebate_per_share) {}

    void on_fill(const Fill& fill);

    [[nodiscard]] Money cash() const { return cash_; }                   // includes rebates
    [[nodiscard]] std::int64_t inventory() const { return inventory_; }  // negative: short
    [[nodiscard]] Money rebates() const { return rebates_; }
    [[nodiscard]] std::int64_t shares_traded() const { return shares_traded_; }

    // Total profit if our inventory were worth the midpoint of `bid` and `ask`.
    [[nodiscard]] Money profit(Price bid, Price ask) const;

private:
    Money rebate_per_share_;
    Money cash_ = 0;
    Money rebates_ = 0;
    std::int64_t inventory_ = 0;
    std::int64_t shares_traded_ = 0;
};

}  // namespace lob::sim
