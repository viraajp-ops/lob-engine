#pragma once

#include <cstdint>

#include "lob/order_book.hpp"

namespace lob::sim {

using Nanoseconds = std::uint64_t;

enum class EventKind : std::uint8_t { Add, Execute, Cancel };

// One change to a real order in the recorded market. For Execute and Cancel, `side`
// and `price` are those of the resting order, and `qty` is the amount removed.
// A replace is a Cancel followed by an Add.
struct MarketEvent {
    EventKind kind;
    Nanoseconds time;
    OrderId id;
    Side side;
    Price price;
    Quantity qty;
};

}  // namespace lob::sim
