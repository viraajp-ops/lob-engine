#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

#include "lob/market_event.hpp"
#include "lob/order_book.hpp"

namespace lob::itch {

// Reads an N-byte big-endian unsigned integer. Shifting bytes works on any CPU and,
// unlike casting the pointer to a struct, has no alignment or aliasing problems.
template <std::size_t N>
[[nodiscard]] std::uint64_t read_be(const std::uint8_t* bytes) {
    static_assert(N >= 1 && N <= 8);
    std::uint64_t value = 0;
    for (std::size_t i = 0; i < N; ++i) value = (value << 8) | bytes[i];
    return value;
}

struct Stats {
    std::uint64_t applied = 0;    // book changes made (a replace counts as two)
    std::uint64_t failed = 0;     // updates the book rejected: should be 0
    std::uint64_t malformed = 0;  // wrong length or side: should be 0
    std::uint64_t outside = 0;    // orders priced outside the book's range
    std::uint64_t executed_shares = 0;
};

// Rebuilds one stock's book from ITCH 5.0 messages. ITCH reports what already
// happened at the exchange, so this updates OrderBook directly and never matches.
class BookBuilder {
public:
    static constexpr Price kUnitsPerTick = 100;  // ITCH prices have 4 decimals; 1 tick = 1 cent

    // Prices in the book are in cents, from 0 to max_tick.
    explicit BookBuilder(std::string_view symbol, Price max_tick = 200'000);

    // Called just before every change to the book, so it still sees the old book.
    using Listener = std::function<void(const sim::MarketEvent&)>;
    void set_listener(Listener listener) { listener_ = std::move(listener); }

    void on_message(std::span<const std::uint8_t> message);

    // True if the message is about our stock (known once its 'R' message was seen).
    [[nodiscard]] bool is_ours(std::span<const std::uint8_t> message) const;
    [[nodiscard]] const OrderBook& book() const { return book_; }
    [[nodiscard]] const Stats& stats() const { return stats_; }

private:
    void on_directory(const std::uint8_t* m);
    void add(OrderId id, Side side, std::uint64_t price, Quantity qty);
    void reduce(OrderId id, Quantity qty, sim::EventKind kind);
    void notify(sim::EventKind kind, OrderId id, Quantity qty) const;
    void remove(OrderId id);
    void replace(OrderId old_id, OrderId new_id, std::uint64_t price, Quantity qty);
    void record(bool ok) { ok ? ++stats_.applied : ++stats_.failed; }

    std::string symbol_;  // padded with spaces to 8 characters, as in ITCH
    std::uint64_t locate_ = 0;
    bool locate_known_ = false;
    OrderBook book_;
    Listener listener_;
    sim::Nanoseconds time_ = 0;  // of the current message, since midnight
    // Orders too far from the market for the price array, such as $199,999.99 offers.
    // Remembering them lets us tell a harmless update from a real error.
    std::unordered_map<OrderId, Side> outside_;
    Stats stats_;
};

}  // namespace lob::itch
