#pragma once

#include <cstdint>

#include "lob/backtest.hpp"

namespace lob::sim {

// Joins the best prices like JoinBest, but steps away from the side that looks about to
// be run over.
//
// Imbalance is the share of the waiting quantity that is on the bid, from 0 to 1. Near 0
// there are far more sellers than buyers, so the price is more likely to fall next and
// buying is risky. Near 1 it is the other way round.
class ImbalanceStrategy : public Strategy {
public:
    // `threshold`: how much of the quantity must be on our side before we quote there.
    //              0 always quotes, like JoinBest; higher values are pickier.
    // `skew`:      how much inventory shifts the threshold. When long we become pickier
    //              about buying and less picky about selling. 0 turns this off.
    ImbalanceStrategy(Quantity order_size, std::int64_t max_inventory, double threshold,
                      double skew)
        : order_size_(order_size),
          max_inventory_(max_inventory),
          threshold_(threshold),
          skew_(skew) {}

    [[nodiscard]] Quotes quotes(const OrderBook& market, std::int64_t inventory) override;

private:
    std::int64_t order_size_;
    std::int64_t max_inventory_;
    double threshold_;
    double skew_;
};

}  // namespace lob::sim
