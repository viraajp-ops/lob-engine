#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <unordered_map>
#include <vector>

#include "lob/price.hpp"

namespace lob {

using OrderId = std::uint64_t;
using Quantity = std::uint32_t;

enum class Side : std::uint8_t { Buy, Sell };

struct Order {
    OrderId id;
    Side side;
    Price price;
    Quantity qty;
};

class OrderBook {
public:
    OrderBook() = default;
    OrderBook(const OrderBook&) = delete;  // index_ would point into the old book
    OrderBook& operator=(const OrderBook&) = delete;

    bool add(const Order& order);           // false: duplicate id or qty == 0
    bool cancel(OrderId id);                // false: unknown id
    bool reduce(OrderId id, Quantity qty);  // false: unknown id, qty == 0 or qty > remaining

    [[nodiscard]] bool contains(OrderId id) const;
    [[nodiscard]] std::size_t size() const;
    [[nodiscard]] std::optional<Price> best_bid() const;
    [[nodiscard]] std::optional<Price> best_ask() const;
    [[nodiscard]] const Order* best_order(Side side) const;  // oldest at best price, or nullptr
    [[nodiscard]] std::uint64_t quantity_at(Side side, Price price) const;

private:
    using NodeIndex = std::uint32_t;
    static constexpr NodeIndex kNone = 0xFFFF'FFFF;  // plays the role of nullptr

    struct Level {  // one price: a queue of orders, oldest at head
        NodeIndex head = kNone;
        NodeIndex tail = kNone;
    };

    struct Node {  // one order plus its links to its neighbours in the queue
        Order order;
        Level* level;
        NodeIndex prev;
        NodeIndex next;
    };

    NodeIndex allocate(const Order& order, Level* level);
    void release(NodeIndex index);
    void link_at_back(NodeIndex index);
    void unlink(NodeIndex index);

    std::map<Price, Level, std::greater<>> bids_;  // highest price first
    std::map<Price, Level> asks_;                  // lowest price first
    std::unordered_map<OrderId, NodeIndex> index_;
    std::vector<Node> pool_;       // every order lives here, side by side
    NodeIndex free_head_ = kNone;  // released slots, chained through Node::next
};

}  // namespace lob
