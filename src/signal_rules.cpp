#include "lob/signal_test.hpp"

namespace lob::sim {

// TODO 1: two thresholds instead of one, so that we do not step out and back in.
//   Not quoting yet:  start only if share is at least `enter`.
//   Already quoting:  stay as long as share is at least `leave` (which is lower).
//   Example with enter 0.5 and leave 0.2: at a share of 0.3 we stay if we are in the
//   queue, but we do not join if we are not.
bool keep_quoting([[maybe_unused]] bool quoting, [[maybe_unused]] double share,
                  [[maybe_unused]] double enter, [[maybe_unused]] double leave) {
    if(!quoting){
        return share >= enter;
    }
    else{
        return share >= leave;
    }
}

// TODO 2: profit in cents per share. We cross the spread both times, so:
//   first trade is a Buy:   we pay the ask on the way in and get the bid on the way out.
//   first trade is a Sell:  we get the bid on the way in and pay the ask on the way out.
//   The fee is paid twice. Prices are integers in cents: use static_cast<double>(...).
double round_trip([[maybe_unused]] Side side, [[maybe_unused]] const BestPrices& in,
                  [[maybe_unused]] const BestPrices& out, [[maybe_unused]] double fee) {
    if(side == Side::Buy){
        return static_cast<double>(out.bid) - static_cast<double>(in.ask) - 2.0*fee;
    }
    else{
        return static_cast<double>(in.bid) - static_cast<double>(out.ask) - 2.0*fee;
    }
}

}  // namespace lob::sim
