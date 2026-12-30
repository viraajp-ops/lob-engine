#include "lob/signal_test.hpp"

namespace lob::sim {
bool keep_quoting([[maybe_unused]] bool quoting, [[maybe_unused]] double share,
                  [[maybe_unused]] double enter, [[maybe_unused]] double leave) {
    if(!quoting){
        return share >= enter;
    }
    else{
        return share >= leave;
    }
}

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
