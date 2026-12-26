#include "lob/order_book.hpp"

#include <iterator>

namespace lob {

bool OrderBook::contains(OrderId id) const { return index_.contains(id); }

std::size_t OrderBook::size() const { return index_.size(); }

std::optional<Price> OrderBook::best_bid() const {
    if (bids_.empty()) return std::nullopt;
    return bids_.begin()->first;  // map is sorted, so the first key is the best price
}

std::optional<Price> OrderBook::best_ask() const {
    if(asks_.empty()) return std::nullopt;
    return asks_.begin()->first;
}

bool OrderBook::add(const Order& order) {
 
    if(order.qty == 0 || contains(order.id)) return false;

    Level& level = (order.side == Side::Buy) ? bids_[order.price] : asks_[order.price];

    level.push_back(order);
    
    index_[order.id]=std::prev(level.end());

    return true;
}

const Order* OrderBook::best_order(Side side) const {
    if (side == Side::Buy) {
        if (bids_.empty()) return nullptr;
        const Level& level = bids_.begin()->second;
        return &level.front();  // oldest order at the best price
    }
    else{
        if(asks_.empty()) return nullptr;
        const Level& level = asks_.begin()->second;
        return &level.front();
    }
    return nullptr;
}

bool OrderBook::cancel(OrderId id) {
    const auto found = index_.find(id);
    if (found == index_.end()) return false;

    const Level::iterator it = found->second;  // points at the order in its list
    const Side side = it->side;                // copy these now: after erase(it),
    const Price price = it->price;             // reading *it is a use-after-free

    if (side == Side::Buy) {
        const auto level_it = bids_.find(price);
        level_it->second.erase(it);
        if(level_it->second.empty()) bids_.erase(level_it);
    } else {
        const auto level_it = asks_.find(price);
        level_it->second.erase(it);
        if(level_it->second.empty()) asks_.erase(level_it);
    }

    index_.erase(found);
    return true;
}


bool OrderBook::reduce(OrderId id, Quantity qty) {
    const auto found = index_.find(id);
    if (found == index_.end()) return false;

    Order& order = *found->second;  // the real order in the book, not a copy
    if(qty==0 || qty>order.qty) return false;
    else if(qty == order.qty) return cancel(id);
    else order.qty-=qty;

    return true;
}


std::uint64_t OrderBook::quantity_at(Side side, Price price) const {
    std::uint64_t total = 0;
    if (side == Side::Buy) {
        const auto level_it = bids_.find(price);  // don't use bids_[price]: it would create a level
        if (level_it == bids_.end()) return 0;
        for (const Order& order : level_it->second) total += order.qty;
    } 
    else {
        const auto level_it = asks_.find(price);  // don't use bids_[price]: it would create a level
        if (level_it == asks_.end()) return 0;
        for (const Order& order : level_it->second) total += order.qty;
    }
    return total;
}

}  // namespace lob
