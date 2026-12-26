#include "lob/order_book.hpp"

namespace lob {

OrderBook::OrderBook(Price min_price, Price max_price)
    : min_price_(min_price), max_price_(max_price) {
    const std::size_t count = slot(max_price) + 1;
    bids_.levels.resize(count);
    asks_.levels.resize(count);
}

// ---------- Memory pool ----------

OrderBook::NodeIndex OrderBook::allocate(const Order& order) {
    if (free_head_ == kNone) {  // no released slot to reuse: grow the pool
        pool_.push_back(Node{order, kNone, kNone});
        return static_cast<NodeIndex>(pool_.size() - 1);
    }
    const NodeIndex index = free_head_;
    free_head_ = pool_[index].next;
    pool_[index] = Node{order, kNone, kNone};
    return index;
}

void OrderBook::release(NodeIndex index) {
    pool_[index].next = free_head_;
    free_head_ = index;
}

// ---------- Intrusive queue ----------

void OrderBook::link_at_back(Level& level, NodeIndex index) {
    pool_[index].prev = level.tail;
    if (level.tail == kNone) {
        level.head = index;  // the queue was empty
    } else {
        pool_[level.tail].next = index;
    }
    level.tail = index;
}

void OrderBook::unlink(Level& level, NodeIndex index) {
    const Node& node = pool_[index];
    if (node.prev == kNone) {
        level.head = node.next;
    } else {
        pool_[node.prev].next = node.next;
    }
    if (node.next == kNone) {
        level.tail = node.prev;
    } else {
        pool_[node.next].prev = node.prev;
    }
}

// ---------- Best price ----------
// Called when the best level has just become empty but the side still has orders.
void OrderBook::find_next_best(Ladder& side_ladder, Side side) {
    while (side_ladder.levels[side_ladder.best].head == kNone) {
        if(side==Side::Buy) side_ladder.best--;
        else side_ladder.best++;
    }
}

// ---------- Changes ----------

bool OrderBook::add(const Order& order) {
    if (order.qty == 0 || !in_range(order.price) || contains(order.id)) return false;

    Ladder& side_ladder = ladder(order.side);
    const std::size_t s = slot(order.price);
    const NodeIndex index = allocate(order);
    link_at_back(side_ladder.levels[s], index);
    index_.insert(order.id, index);

    const bool better = order.side == Side::Buy ? s > side_ladder.best : s < side_ladder.best;
    if (side_ladder.orders == 0 || better) side_ladder.best = s;
    ++side_ladder.orders;
    return true;
}

bool OrderBook::cancel(OrderId id) {
    const NodeIndex index = index_.find(id);
    if (index == IdMap::kNotFound) return false;

    const Order& order = pool_[index].order;
    Ladder& side_ladder = ladder(order.side);
    const std::size_t s = slot(order.price);
    Level& level = side_ladder.levels[s];

    unlink(level, index);
    --side_ladder.orders;
    if (level.head == kNone && s == side_ladder.best && side_ladder.orders > 0) {
        find_next_best(side_ladder, order.side);
    }
    release(index);
    index_.erase(id);
    return true;
}

bool OrderBook::reduce(OrderId id, Quantity qty) {
    const NodeIndex index = index_.find(id);
    if (index == IdMap::kNotFound) return false;
    Order& order = pool_[index].order;
    if (qty == 0 || qty > order.qty) return false;
    if (qty == order.qty) return cancel(id);
    order.qty -= qty;
    return true;
}

// ---------- Queries ----------

bool OrderBook::in_range(Price price) const { return price >= min_price_ && price <= max_price_; }

bool OrderBook::contains(OrderId id) const { return index_.find(id) != IdMap::kNotFound; }

const Order* OrderBook::find(OrderId id) const {
    const NodeIndex index = index_.find(id);
    return index == IdMap::kNotFound ? nullptr : &pool_[index].order;
}

std::size_t OrderBook::size() const { return index_.size(); }

std::optional<Price> OrderBook::best_bid() const {
    if (bids_.orders == 0) return std::nullopt;
    return min_price_ + static_cast<Price>(bids_.best);
}

std::optional<Price> OrderBook::best_ask() const {
    if (asks_.orders == 0) return std::nullopt;
    return min_price_ + static_cast<Price>(asks_.best);
}

const Order* OrderBook::best_order(Side side) const {
    const Ladder& side_ladder = ladder(side);
    if (side_ladder.orders == 0) return nullptr;
    return &pool_[side_ladder.levels[side_ladder.best].head].order;
}

std::uint64_t OrderBook::quantity_at(Side side, Price price) const {
    if (!in_range(price)) return 0;
    std::uint64_t total = 0;
    for (NodeIndex i = ladder(side).levels[slot(price)].head; i != kNone; i = pool_[i].next) {
        total += pool_[i].order.qty;
    }
    return total;
}

}  // namespace lob
