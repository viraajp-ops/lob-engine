#include "lob/fill_analysis.hpp"

namespace lob::sim {

Money FillAnalysis::value(const Fill& fill, Price twice_mid) {
    const std::int64_t shares = fill.qty;
    const Price edge = twice_mid - 2 * fill.price; 
    if(fill.side == Side::Buy){
        return edge * shares * kMoneyPerHalfTick;
    }
    else{
        return -edge * shares * kMoneyPerHalfTick;
    }
}

void FillAnalysis::on_fill(const Fill& fill) {
    if (!has_mid_) return;
    spread_earned_ += value(fill, twice_mid_);
    KindStats& kind = kinds_[static_cast<std::size_t>(fill.kind)];
    kind.shares += fill.qty;
    kind.spread_earned += value(fill, twice_mid_);
    for (std::deque<Fill>& queue : waiting_) queue.push_back(fill);
}

void FillAnalysis::on_quote(Nanoseconds now, Price bid, Price ask, std::int64_t inventory) {
    // Until this message, the old midpoint was still in force, so use it for markouts.
    for (std::size_t h = 0; h < kHorizons.size(); ++h) {
        while (!waiting_[h].empty() && waiting_[h].front().time + kHorizons[h] <= now) {
            const Fill& fill = waiting_[h].front();
            markouts_[h].total += value(fill, twice_mid_);
            markouts_[h].shares += fill.qty;
            if (kHorizons[h] == 1'000'000'000) {
                Markout& second = kinds_[static_cast<std::size_t>(fill.kind)].after_one_second;
                second.total += value(fill, twice_mid_);
                second.shares += fill.qty;
            }
            waiting_[h].pop_front();
        }
    }

    const Price new_twice_mid = bid + ask;

    if(has_mid_){
        inventory_profit_ += inventory * (new_twice_mid - twice_mid_) * kMoneyPerHalfTick;
    }

    twice_mid_ = new_twice_mid;
    has_mid_ = true;
}

}  // namespace lob::sim
