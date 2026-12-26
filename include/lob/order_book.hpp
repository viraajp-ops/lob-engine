#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "lob/id_map.hpp"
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
    // Only prices from min_price to max_price (inclusive) can rest in the book.
    explicit OrderBook(Price min_price = 0, Price max_price = 20'000);
    OrderBook(const OrderBook&) = delete;
    OrderBook& operator=(const OrderBook&) = delete;

    bool add(const Order& order);           // false: duplicate id, qty == 0 or price out of range
    bool cancel(OrderId id);                // false: unknown id
    bool reduce(OrderId id, Quantity qty);  // false: unknown id, qty == 0 or qty > remaining

    [[nodiscard]] bool in_range(Price price) const;
    [[nodiscard]] bool contains(OrderId id) const;
    [[nodiscard]] const Order* find(OrderId id) const;  // nullptr: unknown id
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
        NodeIndex prev;
        NodeIndex next;
    };

    struct Ladder {  // one side of the book: a level for every possible price
        std::vector<Level> levels;
        std::size_t best = 0;    // slot of the best price; only valid if orders > 0
        std::size_t orders = 0;  // resting orders on this side
    };

    [[nodiscard]] std::size_t slot(Price price) const {
        return static_cast<std::size_t>(price - min_price_);
    }
    [[nodiscard]] Ladder& ladder(Side side) { return side == Side::Buy ? bids_ : asks_; }
    [[nodiscard]] const Ladder& ladder(Side side) const {
        return side == Side::Buy ? bids_ : asks_;
    }

    NodeIndex allocate(const Order& order);
    void release(NodeIndex index);
    void link_at_back(Level& level, NodeIndex index);
    void unlink(Level& level, NodeIndex index);
    static void find_next_best(Ladder& side_ladder, Side side);

    Price min_price_;
    Price max_price_;
    Ladder bids_;
    Ladder asks_;
    IdMap index_;
    std::vector<Node> pool_;       // every order lives here, side by side
    NodeIndex free_head_ = kNone;  // released slots, chained through Node::next
};

}  // namespace lob
