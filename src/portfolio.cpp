#include "lob/portfolio.hpp"

namespace lob::sim {

void Portfolio::on_fill(const Fill& fill) {
    const std::int64_t shares = fill.qty;
    const Money value = fill.price * kMoneyPerTick * shares;

    if(fill.side == Side::Buy){
        cash_ -= value;
        inventory_ += shares;
    } 
    else{
        cash_ += value;
        inventory_ -= shares;
    }

    const Money rebate = rebate_per_share_ * shares;
    rebates_ += rebate;
    cash_ += rebate;
    shares_traded_ += shares;
}

Money Portfolio::profit(Price bid, Price ask) const {
    // The midpoint can be half a cent, so add bid and ask first and halve at the end.
    return cash_ + inventory_ * (bid + ask) * kMoneyPerTick / 2;
}

}  // namespace lob::sim
