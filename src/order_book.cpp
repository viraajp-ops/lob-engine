#include "lob/order_book.hpp"

namespace lob {

// ---------- Memory pool ----------

OrderBook::NodeIndex OrderBook::allocate(const Order& order, Level* level) {
    if (free_head_ == kNone) {  // no released slot to reuse: grow the pool
        pool_.push_back(Node{order, level, kNone, kNone});
        return static_cast<NodeIndex>(pool_.size() - 1);
    }
    const NodeIndex index = free_head_;
    free_head_ = pool_[index].next;
    pool_[index] = Node{order, level, kNone, kNone};
    return index;
}

void OrderBook::release(NodeIndex index) {
    pool_[index].next = free_head_;
    free_head_ = index;
}

// ---------- Intrusive queue ----------

void OrderBook::link_at_back(NodeIndex index) {
    Node& node = pool_[index];
    Level& level = *node.level;
    node.prev = level.tail;
    if (level.tail == kNone) {
        level.head = index;  // the queue was empty
    } else {
        pool_[level.tail].next = index;
    }
    level.tail = index;
}

void OrderBook::unlink(NodeIndex index) {
    const Node& node = pool_[index];
    Level& level = *node.level;
    if (node.prev == kNone) {
        level.head=node.next;
    } else {
        pool_[node.prev].next = node.next;
    }
    if (node.next == kNone) {
        level.tail=node.prev;
    } else {
        pool_[node.next].prev = node.prev;
    }
}

// ---------- Changes ----------

bool OrderBook::add(const Order& order) {
    if (order.qty == 0 || contains(order.id)) return false;
    Level& level = (order.side == Side::Buy) ? bids_[order.price] : asks_[order.price];
    const NodeIndex index = allocate(order, &level);
    link_at_back(index);
    index_[order.id] = index;
    return true;
}

bool OrderBook::cancel(OrderId id) {
    const auto found = index_.find(id);
    if (found == index_.end()) return false;

    const NodeIndex index = found->second;
    const Node& node = pool_[index];
    unlink(index);
    if (node.level->head == kNone) {  // the level is now empty
        if (node.order.side == Side::Buy) {
            bids_.erase(node.order.price);
        } else {
            asks_.erase(node.order.price);
        }
    }
    release(index);
    index_.erase(found);
    return true;
}

bool OrderBook::reduce(OrderId id, Quantity qty) {
    const auto found = index_.find(id);
    if (found == index_.end()) return false;
    Order& order = pool_[found->second].order;
    if (qty == 0 || qty > order.qty) return false;
    if (qty == order.qty) return cancel(id);
    order.qty -= qty;
    return true;
}

// ---------- Queries ----------

bool OrderBook::contains(OrderId id) const { return index_.contains(id); }

std::size_t OrderBook::size() const { return index_.size(); }

std::optional<Price> OrderBook::best_bid() const {
    if (bids_.empty()) return std::nullopt;
    return bids_.begin()->first;
}

std::optional<Price> OrderBook::best_ask() const {
    if (asks_.empty()) return std::nullopt;
    return asks_.begin()->first;
}

const Order* OrderBook::best_order(Side side) const {
    if (side == Side::Buy) {
        if (bids_.empty()) return nullptr;
        return &pool_[bids_.begin()->second.head].order;
    }
    if (asks_.empty()) return nullptr;
    return &pool_[asks_.begin()->second.head].order;
}

std::uint64_t OrderBook::quantity_at(Side side, Price price) const {
    NodeIndex index = kNone;
    if (side == Side::Buy) {
        const auto level = bids_.find(price);
        if (level != bids_.end()) index = level->second.head;
    } else {
        const auto level = asks_.find(price);
        if (level != asks_.end()) index = level->second.head;
    }
    std::uint64_t total = 0;
    for (; index != kNone; index = pool_[index].next) total += pool_[index].order.qty;
    return total;
}

}  // namespace lob
