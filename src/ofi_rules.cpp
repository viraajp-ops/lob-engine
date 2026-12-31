#include "lob/ofi.hpp"

namespace lob::ofi {

Shares contribution(const Quote& before, const Quote& after) {
    Shares res=0;
    if (after.bid_price >= before.bid_price) res += after.bid_qty;
    if (after.bid_price <= before.bid_price) res -= before.bid_qty;
    
    if (after.ask_price <= before.ask_price) res -= after.ask_qty;
    if (after.ask_price >= before.ask_price) res += before.ask_qty;

    return res;
}

bool price_changed(const Quote& before, const Quote& after) {
    if (after.bid_price != before.bid_price || after.ask_price != before.ask_price) return true;
    return false;
}

void add_depth(const Quote& before, const Quote& after, Depth& depth) {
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
