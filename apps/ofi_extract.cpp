// Writes one CSV row per interval for one stock and one day.
// Usage: ofi_extract DAY SYMBOL FILE.itch [INTERVAL_SECONDS] > OUTPUT.csv

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <vector>

#include "lob/ofi.hpp"

int main(int argc, char** argv) {
    const long seconds = argc == 5 ? std::strtol(argv[4], nullptr, 10) : 10;
    if (argc < 4 || argc > 5 || seconds < 1 || 1800 % seconds != 0) {
        std::fputs("usage: ofi_extract DAY SYMBOL FILE.itch [INTERVAL_SECONDS] > OUTPUT.csv\n"
                   "INTERVAL_SECONDS must divide 1800, so half hours split evenly\n", stderr);
        return 1;
    }
    std::FILE* input = std::fopen(argv[3], "rb");
    if (input == nullptr) {
        std::perror(argv[3]);
        return 1;
    }
    lob::ofi::Extractor extractor(argv[2], seconds);
    std::vector<std::uint8_t> buffer(65'535);
    while (std::fread(buffer.data(), 1, 2, input) == 2) {
        const std::size_t length = lob::itch::read_be<2>(buffer.data());
        if (length == 0) break;
        if (std::fread(buffer.data(), 1, length, input) != length) {
            std::fputs("error: input ended mid-message\n", stderr);
            return 1;
        }
        extractor.on_message(std::span<const std::uint8_t>(buffer.data(), length));
    }
    std::fclose(input);
    if (extractor.stats().applied == 0 || extractor.stats().failed != 0 ||
        extractor.stats().malformed != 0) {
        std::fputs("error: the book did not rebuild cleanly; run itch_check\n", stderr);
        return 1;
    }

    std::puts("day,symbol,start,mid_start,mid_end,ofi,ofi_same_price,trade_imbalance,volume,"
              "updates,queue_sum,depth_bid_sum,depth_bid_count,depth_ask_sum,depth_ask_count,"
              "spread_end,bid_qty_end,ask_qty_end,bad");
    using ll = long long;
    for (const lob::ofi::Row& r : extractor.finish()) {
        std::printf("%s,%s,%lld,%.1f,%.1f,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,"
                    "%lld,%lld,%lld,%d\n",
                    argv[1], argv[2], ll{r.start}, r.mid_start, r.mid_end, ll{r.ofi},
                    ll{r.ofi_same_price}, ll{r.trade_imbalance}, ll{r.volume}, ll{r.updates},
                    ll{r.queue_sum}, ll{r.depth.bid_sum}, ll{r.depth.bid_count},
                    ll{r.depth.ask_sum}, ll{r.depth.ask_count}, ll{r.spread_end},
                    ll{r.bid_qty_end}, ll{r.ask_qty_end}, r.bad ? 1 : 0);
    }
    return std::fflush(stdout) == 0 ? 0 : 1;
}
