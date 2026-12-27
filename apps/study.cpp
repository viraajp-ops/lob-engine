// Runs a fixed list of experiments on one stock-day and prints one CSV row for each.
// The list was chosen before looking at the test day, so don't change it afterwards.
// Usage: study DAY SYMBOL FILE

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "lob/backtest_runner.hpp"
#include "lob/imbalance_strategy.hpp"

using namespace lob::sim;

namespace {

struct Experiment {
    const char* name;
    Config config;
    double threshold;  // 0 means: always join the best prices
};

std::vector<Experiment> experiments() {
    const Config base;  // 100 shares, 100 microseconds, $0.0020 rebate
    std::vector<Experiment> list = {{"base", base, 0.0}};

    Config front = base;
    front.front_of_queue = true;
    list.push_back({"always_first", front, 0.0});

    Config instant = base;
    instant.latency = 0;
    list.push_back({"latency_0", instant, 0.0});

    Config slow = base;
    slow.latency = 10'000'000;
    list.push_back({"latency_10ms", slow, 0.0});

    list.push_back({"imbalance_0.5", base, 0.5});

    Config small = base;
    small.order_size = 10;
    list.push_back({"size_10", small, 0.0});
    return list;
}

double cents_per_share(Money total, std::int64_t shares) {
    return shares == 0 ? 0.0 : static_cast<double>(total) / 100.0 / static_cast<double>(shares);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 4) {
        std::fputs("usage: study DAY SYMBOL FILE\n", stderr);
        return 1;
    }
    const auto bytes = read_file(argv[3]);
    if (!bytes) {
        std::perror(argv[3]);
        return 1;
    }
    for (const Experiment& e : experiments()) {
        // The limit is always five orders, so small orders also mean a small position.
        ImbalanceStrategy strategy(e.config.order_size, 5 * std::int64_t{e.config.order_size},
                                   e.threshold, 0.0);
        const Result r = run_backtest(*bytes, argv[2], strategy, e.config);
        if (r.samples.empty()) {
            std::fprintf(stderr, "error: no usable quotes for %s in %s\n", argv[2], argv[3]);
            return 1;
        }
        std::printf("%s,%s,%s,%lld,%.4f", argv[1], argv[2], e.name,
                    static_cast<long long>(r.shares_traded),
                    cents_per_share(r.analysis.spread_earned(), r.shares_traded));
        for (std::size_t h = 0; h < FillAnalysis::kHorizons.size(); ++h) {
            const FillAnalysis::Markout& m = r.analysis.markout(h);
            std::printf(",%.4f", cents_per_share(m.total, m.shares));
        }
        std::printf(",%.2f,%.2f\n", static_cast<double>(r.profit_at_mid - r.rebates) / 10'000.0,
                    static_cast<double>(r.net_profit()) / 10'000.0);
    }
    return 0;
}
