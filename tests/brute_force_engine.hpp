#pragma once

#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>

#include "lob/matching_engine.hpp"

// Deliberately slow and simple: one vector of resting orders, oldest first.
// It shares no logic with the real engine, so the two are unlikely to share a bug.
class BruteForceEngine {
public:
    bool submit(lob::Order order, lob::OrderType type, std::vector<lob::Trade>& trades) {
        if (order.qty == 0 || find(order.id) != orders_.end()) return false;
        while (order.qty > 0) {
            const std::optional<std::size_t> best = find_best(opposite(order.side));
            if (!best) break;
            lob::Order& maker = orders_[*best];
            const bool price_ok = order.side == lob::Side::Buy ? maker.price <= order.price
                                                               : maker.price >= order.price;
            if (type != lob::OrderType::Market && !price_ok) break;
            const lob::Quantity fill = std::min(order.qty, maker.qty);
            trades.push_back({maker.id, order.id, maker.price, fill});
            order.qty -= fill;
            maker.qty -= fill;
            if (maker.qty == 0) orders_.erase(find(maker.id));
        }
        if (order.qty > 0 && type == lob::OrderType::Limit) orders_.push_back(order);
        return true;
    }

    bool cancel(lob::OrderId id) {
        const auto it = find(id);
        if (it == orders_.end()) return false;
        orders_.erase(it);
        return true;
    }

    std::optional<lob::Price> best_price(lob::Side side) const {
        const std::optional<std::size_t> best = find_best(side);
        if (!best) return std::nullopt;
        return orders_[*best].price;
    }

    std::size_t size() const { return orders_.size(); }
    lob::OrderId id_at(std::size_t position) const { return orders_[position].id; }

private:
    static lob::Side opposite(lob::Side side) {
        return side == lob::Side::Buy ? lob::Side::Sell : lob::Side::Buy;
    }

    std::vector<lob::Order>::iterator find(lob::OrderId id) {
        return std::find_if(orders_.begin(), orders_.end(),
                            [id](const lob::Order& o) { return o.id == id; });
    }

    // Position of the best-priced order on `side`; the oldest one if prices tie.
    std::optional<std::size_t> find_best(lob::Side side) const {
        std::optional<std::size_t> best;
        for (std::size_t i = 0; i < orders_.size(); ++i) {
            if (orders_[i].side != side) continue;
            // Strict comparison: on a tie the earlier (older) order keeps its place.
            const bool better = !best || (side == lob::Side::Buy
                                              ? orders_[i].price > orders_[*best].price
                                              : orders_[i].price < orders_[*best].price);
            if (better) best = i;
        }
        return best;
    }

    std::vector<lob::Order> orders_;
};
