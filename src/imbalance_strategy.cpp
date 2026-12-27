#include "lob/imbalance_strategy.hpp"

namespace lob::sim {

Quotes ImbalanceStrategy::quotes(const OrderBook& market, std::int64_t inventory) {
    Quotes wanted;
    const auto bid = market.best_bid();
    const auto ask = market.best_ask();
    if (!bid || !ask) return wanted;

    const double bid_shares = static_cast<double>(market.quantity_at(Side::Buy, *bid));
    const double ask_shares = static_cast<double>(market.quantity_at(Side::Sell, *ask));
    const double imbalance = bid_shares / (bid_shares + ask_shares);

    // From -skew_ (short to the limit) to +skew_ (long to the limit).
    const double lean = skew_ * static_cast<double>(inventory) / static_cast<double>(max_inventory_);

    const bool can_buy = inventory + order_size_ <= max_inventory_;
    const bool can_sell = inventory - order_size_ >= -max_inventory_;
    
    if(can_buy && imbalance >= threshold_ + lean){
        wanted.bid = bid;
    }
    if(can_sell && 1.0 - imbalance >= threshold_ - lean){
        wanted.ask = ask;
    }
    return wanted;
}

}  // namespace lob::sim
