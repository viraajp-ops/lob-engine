#include "lob/queue_simulator.hpp"

#include <algorithm>

namespace lob::sim {

namespace {

// Is price `a` better than `b` for an order on `side`? Higher for buys, lower for sells.
bool better(Side side, Price a, Price b) { return side == Side::Buy ? a > b : a < b; }

}  // namespace

std::uint64_t QueueSimulator::place(Side side, Price price, Quantity qty, Nanoseconds now) {
    const std::uint64_t number = next_number_++;
    if (qty == 0) return number;
    orders_.push_back(OwnOrder{number, side, price, qty, now + latency_});
    return number;
}

void QueueSimulator::cancel(std::uint64_t order, Nanoseconds now) {
    for (OwnOrder& own : orders_) {
        if (own.number == order) own.cancelled_at = std::min(own.cancelled_at, now + latency_);
    }
}

std::optional<std::uint64_t> QueueSimulator::shares_ahead(std::uint64_t order) const {
    for (const OwnOrder& own : orders_) {
        if (own.number == order && own.in_book) return own.ahead;
    }
    return std::nullopt;
}

bool QueueSimulator::is_open(std::uint64_t order) const {
    return std::any_of(orders_.begin(), orders_.end(),
                       [order](const OwnOrder& own) { return own.number == order; });
}

void QueueSimulator::on_event(const MarketEvent& event, std::vector<Fill>& fills) {
    advance_to(event.time);
    switch (event.kind) {
        case EventKind::Add: on_add(event, fills); break;
        case EventKind::Execute: on_execute(event, fills); break;
        case EventKind::Cancel: on_cancel(event); break;
    }
    std::erase_if(orders_, [](const OwnOrder& own) { return own.remaining == 0; });
}

// Lets our requests that have arrived by `now` take effect.
void QueueSimulator::advance_to(Nanoseconds now) {
    std::erase_if(orders_, [&](OwnOrder& own) {
        if (own.cancelled_at <= now) return true;
        if (own.in_book || own.arrives_at > now) return false;
        return !join_queue(own);
    });
}

bool QueueSimulator::join_queue(OwnOrder& own) {
    const auto opposite = own.side == Side::Buy ? market_.best_ask() : market_.best_bid();
    if (opposite && !better(own.side, *opposite, own.price)) {  // post-only: would trade
        ++rejected_;
        return false;
    }
    // TODO 1: set own.ahead to the real shares already waiting at our side and price.
    //         market_.quantity_at(side, price) gives you that number.
    own.ahead = market_.quantity_at(own.side, own.price);
    own.sequence = next_sequence_++;
    if (front_of_queue_) {
        own.ahead = 0;
        own.sequence = 0;  // earlier than every real order
    }
    own.in_book = true;
    return true;
}

// Did this real order join the queue before ours?
bool QueueSimulator::is_ahead_of(const MarketEvent& event, const OwnOrder& own) const {
    const auto found = arrival_.find(event.id);
    return found != arrival_.end() && found->second < own.sequence;
}

Quantity QueueSimulator::fill(OwnOrder& own, Quantity available, Nanoseconds time,
                              std::vector<Fill>& fills, FillKind kind) {
    const Quantity qty = std::min(own.remaining, available);
    if (qty == 0) return 0;
    own.remaining -= qty;
    fills.push_back({own.number, own.side, own.price, qty, time, kind});
    return qty;
}

void QueueSimulator::on_add(const MarketEvent& event, std::vector<Fill>& fills) {
    arrival_[event.id] = next_sequence_++;

    // A real order that would have crossed ours would have traded with us.
    Quantity available = event.qty;
    for (OwnOrder& own : orders_) {
        if (!own.in_book || own.side == event.side) continue;
        if (better(own.side, event.price, own.price)) continue;  // doesn't reach our price
        available -= fill(own, available, event.time, fills, FillKind::Crossed);
    }
}

void QueueSimulator::on_cancel(const MarketEvent& event) {
    for (OwnOrder& own : orders_) {
        if (!own.in_book || own.side != event.side || own.price != event.price) continue;
        if (is_ahead_of(event, own)) {
            own.ahead -= std::min<std::uint64_t>(own.ahead, event.qty);
        }
    }
}

void QueueSimulator::on_execute(const MarketEvent& event, std::vector<Fill>& fills) {
    Quantity available = event.qty;  // shared by all our orders, so none is filled twice
    for (OwnOrder& own : orders_) {
        if (!own.in_book || own.side != event.side) continue;
        if (better(own.side, event.price, own.price)) continue;  // traded at a better price

        if (event.price != own.price) {
            // Traded at a worse price than ours, so it would have reached us first.
            available -= fill(own, available, event.time, fills, FillKind::Swept);
        } else {
            if (is_ahead_of(event, own)) {
                own.ahead -= std::min<std::uint64_t>(own.ahead, event.qty);
            } else if (own.ahead == 0) {
                available -= fill(own, available, event.time, fills);
            }
        }
    }
}

}  // namespace lob::sim
