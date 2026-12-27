// Runs the join-the-best-price strategy over one stock-day of ITCH data.
// Usage: backtest SYMBOL FILE [LATENCY_US] [REBATE] [CSV]
//   REBATE is in 1/10000 of a dollar per share: 20 means $0.0020.

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <string>
#include <vector>

#include "lob/backtest.hpp"
#include "lob/itch.hpp"

namespace {

using lob::itch::BookBuilder;
using lob::itch::read_be;
using namespace lob::sim;

constexpr std::int64_t kMaxInventory = 500;

bool read_file(const char* path, std::vector<std::uint8_t>& bytes) {
    std::FILE* file = std::fopen(path, "rb");
    if (file == nullptr) return false;
    std::vector<std::uint8_t> chunk(1 << 20);
    std::size_t count = 0;
    while ((count = std::fread(chunk.data(), 1, chunk.size(), file)) > 0) {
        bytes.insert(bytes.end(), chunk.data(), chunk.data() + count);
    }
    const bool ok = std::ferror(file) == 0;
    std::fclose(file);
    return ok;
}

Result run(const std::vector<std::uint8_t>& bytes, const char* symbol, const Config& config) {
    BookBuilder builder(symbol);
    JoinBest strategy(config.order_size, kMaxInventory);
    Backtester backtester(builder.book(), strategy, config);
    builder.set_listener([&](const MarketEvent& event) { backtester.before_change(event); });

    for (std::size_t at = 0; at + 2 <= bytes.size();) {
        const std::size_t length = read_be<2>(bytes.data() + at);
        if (length == 0 || at + 2 + length > bytes.size()) break;
        const std::span<const std::uint8_t> message(bytes.data() + at + 2, length);
        builder.on_message(message);
        if (builder.is_ours(message) && length >= 11) {
            backtester.after_message(read_be<6>(message.data() + 5));
        }
        at += 2 + length;
    }
    return backtester.finish();
}

double dollars(Money money) { return static_cast<double>(money) / 10'000.0; }

void print(const char* name, const Result& r) {
    std::printf("\n%s\n", name);
    std::printf("  orders sent %llu, rejected %llu, fills %zu, shares traded %lld\n",
                static_cast<unsigned long long>(r.orders_sent),
                static_cast<unsigned long long>(r.rejected), r.fills.size(),
                static_cast<long long>(r.shares_traded));
    std::printf("  inventory: final %lld, largest %lld\n", static_cast<long long>(r.final_inventory),
                static_cast<long long>(r.largest_inventory));
    std::printf("  trading profit %.2f + rebates %.2f - closing cost %.2f = net %.2f dollars\n",
                dollars(r.profit_at_mid - r.rebates), dollars(r.rebates), dollars(r.closing_cost),
                dollars(r.net_profit()));
    if (r.shares_traded > 0) {
        std::printf("  net per share traded: %.4f dollars\n",
                    dollars(r.net_profit()) / static_cast<double>(r.shares_traded));
        const FillAnalysis& a = r.analysis;
        std::printf("  trading profit = spread earned %.2f + inventory profit %.2f\n",
                    dollars(a.spread_earned()), dollars(a.inventory_profit()));
        std::printf("  cents per share: %.3f at the fill", 100.0 * dollars(a.spread_earned()) /
                                                               static_cast<double>(r.shares_traded));
        const char* const names[] = {"10 ms", "100 ms", "1 s", "10 s", "60 s"};
        for (std::size_t h = 0; h < FillAnalysis::kHorizons.size(); ++h) {
            const FillAnalysis::Markout& m = a.markout(h);
            if (m.shares == 0) continue;
            std::printf(", %.3f after %s",
                        100.0 * dollars(m.total) / static_cast<double>(m.shares), names[h]);
        }
        std::printf("\n");
    }
}

bool write_csv(const std::string& path, const Result& r) {
    std::FILE* file = std::fopen(path.c_str(), "w");
    if (file == nullptr) return false;
    std::fputs("seconds,profit,inventory,bid,ask\n", file);
    for (const Sample& s : r.samples) {
        std::fprintf(file, "%llu,%.4f,%lld,%.2f,%.2f\n",
                     static_cast<unsigned long long>(s.time / Config::kSecond), dollars(s.profit),
                     static_cast<long long>(s.inventory), static_cast<double>(s.bid) / 100.0,
                     static_cast<double>(s.ask) / 100.0);
    }
    return std::fclose(file) == 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fputs("usage: backtest SYMBOL FILE [LATENCY_US] [REBATE] [CSV]\n", stderr);
        return 1;
    }
    Config config;
    if (argc > 3) config.latency = std::strtoull(argv[3], nullptr, 10) * 1'000;
    if (argc > 4) config.rebate_per_share = std::strtoll(argv[4], nullptr, 10);

    std::vector<std::uint8_t> bytes;
    if (!read_file(argv[2], bytes)) {
        std::perror(argv[2]);
        return 1;
    }
    std::printf("%s, latency %llu us, rebate %.4f dollars per share, %u-share orders, limit %lld\n",
                argv[1], static_cast<unsigned long long>(config.latency / 1'000),
                dollars(config.rebate_per_share), config.order_size,
                static_cast<long long>(kMaxInventory));

    const Result realistic = run(bytes, argv[1], config);
    print("Realistic: we wait behind everyone already in the queue", realistic);

    Config naive = config;
    naive.front_of_queue = true;
    print("Naive: we pretend to be first in the queue", run(bytes, argv[1], naive));

    if (argc > 5 && !write_csv(argv[5], realistic)) {
        std::perror(argv[5]);
        return 1;
    }
    return 0;
}
