#pragma once

#include <cstdint>
#include <vector>

#include "lob/order_book.hpp"

namespace lob {

enum class OrderType : std::uint8_t { Limit, Market, IOC };

struct Trade {
    OrderId maker_id;  // the order that was resting in the book
    OrderId taker_id;  // the incoming order
    Price price;       // always the maker's price
    Quantity qty;

    bool operator==(const Trade&) const = default;
};

class MatchingEngine {
public:
    // Limit orders priced outside min_price..max_price are rejected.
    explicit MatchingEngine(Price min_price = 0, Price max_price = 20'000)
        : book_(min_price, max_price) {}

    // Appends any fills to `trades`. Returns false, changing nothing, if qty is 0
    // or the id is already resting. Market orders ignore order.price.
    bool submit(const Order& order, OrderType type, std::vector<Trade>& trades);
    bool cancel(OrderId id);

    [[nodiscard]] const OrderBook& book() const { return book_; }

private:
    OrderBook book_;
};

}  // namespace lob
