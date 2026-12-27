#include "lob/itch.hpp"

#include <algorithm>

namespace lob::itch {

namespace {

// Length of each message type we use, including the type byte. 0 means "ignore it".
std::size_t expected_length(std::uint8_t type) {
    switch (type) {
        case 'R': return 39;  // stock directory
        case 'A': return 36;  // add order
        case 'F': return 40;  // add order with participant id
        case 'E': return 31;  // order executed
        case 'C': return 36;  // order executed at a different price
        case 'X': return 23;  // order partly cancelled
        case 'D': return 19;  // order deleted
        case 'U': return 35;  // order replaced
        default: return 0;
    }
}

Quantity read_shares(const std::uint8_t* bytes) {
    return static_cast<Quantity>(read_be<4>(bytes));
}

}  // namespace

BookBuilder::BookBuilder(std::string_view symbol, Price max_tick)
    : symbol_(symbol), book_(0, max_tick) {
    symbol_.resize(8, ' ');
}

bool BookBuilder::is_ours(std::span<const std::uint8_t> message) const {
    return locate_known_ && message.size() >= 3 && read_be<2>(message.data() + 1) == locate_;
}

void BookBuilder::on_message(std::span<const std::uint8_t> message) {
    if (message.empty()) return;
    const std::uint8_t* m = message.data();
    const std::size_t length = expected_length(m[0]);
    if (length == 0) return;
    if (message.size() != length) {
        ++stats_.malformed;
        return;
    }
    if (m[0] == 'R') {
        on_directory(m);
        return;
    }
    if (!is_ours(message)) return;

    // Every message starts: type (1), locate (2), tracking (2), timestamp (6).
    const OrderId id = read_be<8>(m + 11);
    time_ = read_be<6>(m + 5);
    switch (m[0]) {
        case 'A':
        case 'F':
            if (m[19] != 'B' && m[19] != 'S') {
                ++stats_.malformed;
                return;
            }
            add(id, m[19] == 'B' ? Side::Buy : Side::Sell, read_be<4>(m + 32), read_shares(m + 20));
            break;
        case 'E':
        case 'C':
            stats_.executed_shares += read_shares(m + 19);
            reduce(id, read_shares(m + 19), sim::EventKind::Execute);
            break;
        case 'X':
            reduce(id, read_shares(m + 19), sim::EventKind::Cancel);
            break;
        case 'D':
            remove(id);
            break;
        case 'U':
            replace(id, read_be<8>(m + 19), read_be<4>(m + 31), read_shares(m + 27));
            break;
        default:
            break;
    }
}

void BookBuilder::on_directory(const std::uint8_t* m) {
    const bool same = std::equal(symbol_.begin(), symbol_.end(), m + 11, [](char a, std::uint8_t b) {
        return static_cast<std::uint8_t>(a) == b;
    });
    if (same) {
        locate_ = read_be<2>(m + 1);
        locate_known_ = true;
    }
}

void BookBuilder::add(OrderId id, Side side, std::uint64_t price, Quantity qty) {
    const Price units = static_cast<Price>(price);
    const Price tick = units / kUnitsPerTick;
    if (units % kUnitsPerTick != 0 || !book_.in_range(tick)) {
        ++stats_.outside;
        outside_[id] = side;
        return;
    }
    if (listener_) listener_({sim::EventKind::Add, time_, id, side, tick, qty});
    record(book_.add({id, side, tick, qty}));
}

// Tells the listener that `qty` shares of a resting order are about to go.
void BookBuilder::notify(sim::EventKind kind, OrderId id, Quantity qty) const {
    if (!listener_) return;
    const Order* order = book_.find(id);
    if (order != nullptr) listener_({kind, time_, id, order->side, order->price, qty});
}

void BookBuilder::reduce(OrderId id, Quantity qty, sim::EventKind kind) {
    if (outside_.contains(id)) return;
    notify(kind, id, qty);
    record(book_.reduce(id, qty));
}

void BookBuilder::remove(OrderId id) {
    if (outside_.erase(id) > 0) return;
    if (const Order* order = book_.find(id)) notify(sim::EventKind::Cancel, id, order->qty);
    record(book_.cancel(id));
}

void BookBuilder::replace(OrderId old_id, OrderId new_id, std::uint64_t price, Quantity qty) {
    // The message doesn't repeat the side, so look it up before removing the old order.
    Side side = Side::Buy;
    if (const Order* old = book_.find(old_id)) {
        side = old->side;
    } else if (const auto it = outside_.find(old_id); it != outside_.end()) {
        side = it->second;
    } else {
        ++stats_.failed;
        return;
    }
    remove(old_id);
    add(new_id, side, price, qty);
}

}  // namespace lob::itch
