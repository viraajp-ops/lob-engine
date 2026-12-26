#include "lob/matching_engine.hpp"

#include <algorithm>

namespace lob {

namespace {

// Would an incoming order at `taker_price` trade with a resting order at `maker_price`?
bool crosses(Side taker_side, Price taker_price, Price maker_price) {
    if (taker_side == Side::Buy) return taker_price >= maker_price;
    return taker_price <= maker_price;
}

}  // namespace

bool MatchingEngine::submit(const Order& order, OrderType type, std::vector<Trade>& trades) {
    if (order.qty == 0 || book_.contains(order.id)) return false;
    if (type == OrderType::Limit && !book_.in_range(order.price)) return false;

    const Side opposite = (order.side == Side::Buy) ? Side::Sell : Side::Buy;
    Quantity remaining = order.qty;

    while (remaining > 0) {
        const Order* maker = book_.best_order(opposite);
        if (maker == nullptr) break;  // nothing left to trade with
        if (type != OrderType::Market && !crosses(order.side, order.price, maker->price)) break;

        const Quantity fill = std::min(remaining, maker->qty);
        trades.push_back({maker->id, order.id, maker->price, fill});
        book_.reduce(maker->id, fill);  // may delete the order: don't use `maker` after this
        remaining -= fill;
    }

    if (remaining > 0 && type == OrderType::Limit) {
        Order resting = order;
        resting.qty = remaining;
        book_.add(resting);
    }
    return true;
}

bool MatchingEngine::cancel(OrderId id) { return book_.cancel(id); }

}  // namespace lob
