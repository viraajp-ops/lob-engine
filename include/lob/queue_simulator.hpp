#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <unordered_map>
#include <vector>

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

struct Fill {
    std::uint64_t order;  // our order's number, as returned by place()
    Side side;
    Price price;
    Quantity qty;
    Nanoseconds time;
};

// Decides when our simulated orders would have been filled in a recorded market.
// Assumes that nobody else reacts to our orders.
class QueueSimulator {
public:
    // `market` must hold the real book, and must outlive the simulator.
    QueueSimulator(const OrderBook& market, Nanoseconds latency)
        : market_(market), latency_(latency) {}

    // Sends a post-only order. It reaches the book after `latency`, and is dropped
    // there if it would trade immediately.
    std::uint64_t place(Side side, Price price, Quantity qty, Nanoseconds now);

    // Asks for a cancel. The order can still be filled until the request arrives.
    void cancel(std::uint64_t order, Nanoseconds now);

    // Call for every market event, in time order, BEFORE updating the book.
    void on_event(const MarketEvent& event, std::vector<Fill>& fills);

    // Shares ahead of our order, or nullopt if it isn't in the book.
    [[nodiscard]] std::optional<std::uint64_t> shares_ahead(std::uint64_t order) const;
    [[nodiscard]] std::size_t open_orders() const { return orders_.size(); }
    [[nodiscard]] std::uint64_t rejected() const { return rejected_; }

private:
    static constexpr Nanoseconds kNever = std::numeric_limits<Nanoseconds>::max();

    struct OwnOrder {
        std::uint64_t number;
        Side side;
        Price price;
        Quantity remaining;
        Nanoseconds arrives_at;
        Nanoseconds cancelled_at = kNever;
        bool in_book = false;
        std::uint64_t sequence = 0;  // when it joined the queue, relative to real orders
        std::uint64_t ahead = 0;     // real shares in front of it at the same price
    };

    void advance_to(Nanoseconds now);
    [[nodiscard]] bool join_queue(OwnOrder& own);  // false: rejected, would trade at once
    [[nodiscard]] bool is_ahead_of(const MarketEvent& event, const OwnOrder& own) const;

    void on_add(const MarketEvent& event, std::vector<Fill>& fills);
    void on_execute(const MarketEvent& event, std::vector<Fill>& fills);
    void on_cancel(const MarketEvent& event);

    // Fills up to `available` shares of our order and returns how many were filled.
    static Quantity fill(OwnOrder& own, Quantity available, Nanoseconds time,
                         std::vector<Fill>& fills);

    const OrderBook& market_;
    Nanoseconds latency_;
    std::vector<OwnOrder> orders_;  // ours, oldest first; there are only ever a few
    std::unordered_map<OrderId, std::uint64_t> arrival_;  // sequence of each real order
    std::uint64_t next_sequence_ = 0;
    std::uint64_t next_number_ = 1;
    std::uint64_t rejected_ = 0;
};

}  // namespace lob::sim
