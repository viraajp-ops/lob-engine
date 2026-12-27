// Tries many settings of the imbalance strategy on one stock-day.
// Usage: sweep SYMBOL FILE [LATENCY_US] [REBATE]

#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "lob/backtest_runner.hpp"
#include "lob/imbalance_strategy.hpp"

using namespace lob::sim;

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fputs("usage: sweep SYMBOL FILE [LATENCY_US] [REBATE]\n", stderr);
        return 1;
    }
    Config config;
    if (argc > 3) config.latency = std::strtoull(argv[3], nullptr, 10) * 1'000;
    if (argc > 4) config.rebate_per_share = std::strtoll(argv[4], nullptr, 10);
    const auto bytes = read_file(argv[2]);
    if (!bytes) {
        std::perror(argv[2]);
        return 1;
    }

    constexpr std::int64_t kMaxInventory = 500;
    std::printf("%s, latency %llu us\n", argv[1],
                static_cast<unsigned long long>(config.latency / 1'000));
    std::puts("threshold  skew   shares  | cents/share: at fill  after 1 s |  trading $      net $");
    for (const double skew : {0.0, 0.2, 0.4}) {
        for (const double threshold : {0.0, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9}) {
            ImbalanceStrategy strategy(config.order_size, kMaxInventory, threshold, skew);
            const Result r = run_backtest(*bytes, argv[1], strategy, config);
            const FillAnalysis::Markout& second = r.analysis.markout(2);
            const auto cents = [](Money total, std::int64_t shares) {
                return shares == 0 ? 0.0 : static_cast<double>(total) / 100.0 /
                                               static_cast<double>(shares);
            };
            std::printf("%9.1f %5.1f %8lld  | %20.3f %10.3f | %10.2f %10.2f\n", threshold, skew,
                        static_cast<long long>(r.shares_traded),
                        cents(r.analysis.spread_earned(), r.shares_traded),
                        cents(second.total, second.shares),
                        static_cast<double>(r.profit_at_mid - r.rebates) / 10'000.0,
                        static_cast<double>(r.net_profit()) / 10'000.0);
        }
    }
    return 0;
}
