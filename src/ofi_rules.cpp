// The research rules of the project. This is the only file with TODOs.
#include "lob/ofi.hpp"

namespace lob::ofi {

// TODO 1: the signed size that one update adds to order flow imbalance.
//   Bid side:  price went up    -> + the new bid size
//              price went down  -> - the old bid size
//              price unchanged  -> new bid size - old bid size
//   Ask side:  the same three cases with the opposite meaning. More shares offered,
//              or a lower ask, is selling pressure, so it counts as negative.
//   Return bid part + ask part. Both sides can change in one update.
Shares contribution([[maybe_unused]] const Quote& before, [[maybe_unused]] const Quote& after) {
    Shares res=0;
    if (after.bid_price >= before.bid_price) res += after.bid_qty;
    if (after.bid_price <= before.bid_price) res -= before.bid_qty;
    
    if (after.ask_price <= before.ask_price) res -= after.ask_qty;
    if (after.ask_price >= before.ask_price) res += before.ask_qty;

    return res;
}

// TODO 2: true if this update moved the best bid price or the best ask price.
bool price_changed([[maybe_unused]] const Quote& before, [[maybe_unused]] const Quote& after) {
    if (after.bid_price != before.bid_price || after.ask_price != before.ask_price) return true;
    return false;
}

// TODO 3: record the queue size next to a price change.
//   Bid fell -> add the NEW bid size to bid_sum.    Bid rose -> add the OLD bid size.
//   Ask rose -> add the NEW ask size to ask_sum.    Ask fell -> add the OLD ask size.
//   Each time, also add 1 to bid_count or ask_count. No price change: record nothing.
void add_depth([[maybe_unused]] const Quote& before, [[maybe_unused]] const Quote& after, [[maybe_unused]] Depth& depth) {
    ++depth.bid_count;
    if (after.bid_price > before.bid_price) depth.bid_sum += before.bid_qty;
    else if (after.bid_price < before.bid_price) depth.bid_sum += after.bid_qty;
    else --depth.bid_count;

    ++depth.ask_count;
    if (after.ask_price < before.ask_price) depth.ask_sum += before.ask_qty;
    else if (after.ask_price > before.ask_price) depth.ask_sum += after.ask_qty;
    else --depth.ask_count;
}

}  // namespace lob::ofi
