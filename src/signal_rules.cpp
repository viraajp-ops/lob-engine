#include "lob/signal_test.hpp"

namespace lob::sim {
bool keep_quoting(bool quoting, double share,
                  double enter, double leave) {
    if(!quoting){
        return share >= enter;
    }
    else{
        return share >= leave;
    }
}

double round_trip(Side side, const BestPrices& in,
                  const BestPrices& out, double fee) {
    if(side == Side::Buy){
        return static_cast<double>(out.bid) - static_cast<double>(in.ask) - 2.0*fee;
    }
    else{
        return static_cast<double>(in.bid) - static_cast<double>(out.ask) - 2.0*fee;
    }
}

}  // namespace lob::sim
