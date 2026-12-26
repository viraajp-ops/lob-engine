#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>

#include "brute_force_engine.hpp"
#include "lob/matching_engine.hpp"

namespace {

using lob::OrderId;
using lob::OrderType;
using lob::Price;
using lob::Quantity;
using lob::Side;

#ifdef NDEBUG
constexpr int kOperations = 2'000'000;  // per seed, release build
#else
constexpr int kOperations = 100'000;  // per seed, sanitizer build
#endif

class RandomFlow : public ::testing::TestWithParam<std::uint64_t> {};

TEST_P(RandomFlow, MatchesBruteForce) {
    std::mt19937_64 rng(GetParam());
    std::uniform_int_distribution<int> percent(0, 99);
    std::uniform_int_distribution<Price> price(9'990, 10'010);  // narrow, so orders often cross
    std::uniform_int_distribution<Quantity> quantity(0, 50);    // 0 is invalid on purpose
    std::uniform_int_distribution<OrderId> age(0, 200);

    lob::MatchingEngine engine;
    BruteForceEngine reference;
    std::vector<lob::Trade> trades;
    std::vector<lob::Trade> expected;
    OrderId next_id = 1'000;
    std::uint64_t total_trades = 0;
    std::size_t max_size = 0;

    for (int op = 0; op < kOperations; ++op) {
        trades.clear();
        expected.clear();
        bool ok = false;
        bool expected_ok = false;

        if (percent(rng) < 20) {  // cancel: usually a live order, sometimes an id that may be gone
            const bool live = reference.size() > 0 && percent(rng) < 90;
            const OrderId id = live ? reference.id_at(rng() % reference.size()) : next_id - age(rng);
            ok = engine.cancel(id);
            expected_ok = reference.cancel(id);
        } else {
            const int kind = percent(rng);
            const OrderType type = kind < 80   ? OrderType::Limit
                                   : kind < 95 ? OrderType::IOC
                                               : OrderType::Market;
            const bool reuse_id = percent(rng) == 0;  // sometimes a duplicate id
            const OrderId id = reuse_id ? next_id - age(rng) : ++next_id;
            const Side side = percent(rng) < 50 ? Side::Buy : Side::Sell;
            const lob::Order order{id, side, price(rng), quantity(rng)};
            ok = engine.submit(order, type, trades);
            expected_ok = reference.submit(order, type, expected);
        }
        total_trades += trades.size();
        max_size = std::max(max_size, reference.size());

        const auto bid = engine.book().best_bid();
        const auto ask = engine.book().best_ask();
        ASSERT_EQ(ok, expected_ok) << "seed " << GetParam() << ", operation " << op;
        ASSERT_EQ(trades, expected) << "seed " << GetParam() << ", operation " << op;
        ASSERT_EQ(bid, reference.best_price(Side::Buy)) << "seed " << GetParam() << ", op " << op;
        ASSERT_EQ(ask, reference.best_price(Side::Sell)) << "seed " << GetParam() << ", op " << op;
        ASSERT_EQ(engine.book().size(), reference.size()) << "seed " << GetParam() << ", op " << op;
        if (bid && ask) {
            ASSERT_LT(*bid, *ask) << "crossed book: seed " << GetParam() << ", operation " << op;
        }
    }
    EXPECT_GT(total_trades, 0u);  // guards against a test that never trades
    std::cout << kOperations << " operations, " << total_trades << " trades, largest book "
              << max_size << " orders\n";
}

INSTANTIATE_TEST_SUITE_P(Seeds, RandomFlow, ::testing::Values(1u, 2u, 3u, 4u, 5u));

}  // namespace
