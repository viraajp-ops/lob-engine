// Milestone 6: trades the queue-imbalance signal on one stock-day, passively and by
// crossing the spread. Prints one CSV row per experiment. The list is fixed in NOTES.md.
// Usage: signal_study DAY SYMBOL FILE

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <span>
#include <vector>

#include "lob/backtest_runner.hpp"
#include "lob/imbalance_strategy.hpp"
#include "lob/itch.hpp"
#include "lob/signal_test.hpp"

using namespace lob::sim;

namespace {

constexpr std::array<Nanoseconds, 3> kLatencies = {0, 100'000, 10'000'000};
constexpr std::size_t kOneSecond = 2;   // positions in FillAnalysis::kHorizons
constexpr std::size_t kTenSeconds = 3;

double cents(Money total, std::int64_t shares) {
    return shares == 0 ? 0.0 : static_cast<double>(total) / 100.0 / static_cast<double>(shares);
}

std::unique_ptr<Strategy> make(int kind, const Config& config) {
    const std::int64_t limit = 5 * std::int64_t{config.order_size};
    if (kind == 0) return std::make_unique<JoinBest>(config.order_size, limit);
    if (kind == 1) return std::make_unique<ImbalanceStrategy>(config.order_size, limit, 0.5, 0.0);
    return std::make_unique<PatientStrategy>(config.order_size, limit, 0.5, 0.2);
}

void print(char** argv, const char* name, Nanoseconds latency, std::int64_t shares,
           double at_fill, double after_1s, double after_10s, double after_costs, double net) {
    std::printf("%s,%s,%s,%llu,%lld,%.4f,%.4f,%.4f,%.4f,%.2f\n", argv[1], argv[2], name,
                static_cast<unsigned long long>(latency / 1'000), static_cast<long long>(shares),
                at_fill, after_1s, after_10s, after_costs, net);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 4) {
        std::fputs("usage: signal_study DAY SYMBOL FILE\n", stderr);
        return 1;
    }
    const auto bytes = read_file(argv[3]);
    if (!bytes) {
        std::perror(argv[3]);
        return 1;
    }

    const std::array<const char*, 3> names = {"join_best", "filter_0.5", "patient"};
    for (const Nanoseconds latency : kLatencies) {
        for (int kind = 0; kind < 3; ++kind) {
            Config config;
            config.latency = latency;
            const auto strategy = make(kind, config);
            const Result r = run_backtest(*bytes, argv[2], *strategy, config);
            if (r.samples.empty()) {
                std::fprintf(stderr, "error: no usable quotes for %s\n", argv[2]);
                return 1;
            }
            const FillAnalysis::Markout& one = r.analysis.markout(kOneSecond);
            const FillAnalysis::Markout& ten = r.analysis.markout(kTenSeconds);
            const double value = cents(ten.total, ten.shares);
            print(argv, names[static_cast<std::size_t>(kind)], latency, r.shares_traded,
                  cents(r.analysis.spread_earned(), r.shares_traded), cents(one.total, one.shares),
                  value, value + static_cast<double>(config.rebate_per_share) / 100.0,
                  static_cast<double>(r.net_profit()) / 10'000.0);
        }
    }

    // All latencies of the taker in one pass over the file.
    std::vector<TakerTest> takers;
    for (const Nanoseconds latency : kLatencies) {
        takers.emplace_back(0.9, latency, 10 * Config::kSecond, 0.30);
    }
    lob::itch::BookBuilder builder(argv[2]);
    for (std::size_t at = 0; at + 2 <= bytes->size();) {
        const std::size_t length = lob::itch::read_be<2>(bytes->data() + at);
        if (length == 0 || at + 2 + length > bytes->size()) break;
        const std::span<const std::uint8_t> message(bytes->data() + at + 2, length);
        builder.on_message(message);
        if (builder.is_ours(message) && length >= 11) {
            const Nanoseconds now = lob::itch::read_be<6>(message.data() + 5);
            for (TakerTest& taker : takers) taker.after_message(now, builder.book());
        }
        at += 2 + length;
    }
    for (std::size_t i = 0; i < takers.size(); ++i) {
        const double n = takers[i].trades() == 0 ? 1.0 : static_cast<double>(takers[i].trades());
        const double gain = takers[i].midpoint_gain() / n;
        const double profit = takers[i].profit() / n;
        // Columns: a taker has no resting fill, so the first two values are left at zero.
        print(argv, "taker_0.9", kLatencies[i], 100 * takers[i].trades(), 0.0, 0.0, gain, profit,
              takers[i].profit());  // 100 shares x cents = dollars
    }
    return 0;
}
