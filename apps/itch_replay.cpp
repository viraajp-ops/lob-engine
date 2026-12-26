// Rebuilds one stock's order book from a Nasdaq ITCH 5.0 file.
// Usage: gunzip -c FILE.gz | itch_replay SYMBOL

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>
#include <vector>

#include "lob/itch.hpp"

namespace {

using lob::itch::BookBuilder;
using lob::itch::read_be;

void print_book(const lob::OrderBook& book, std::uint64_t nanoseconds) {
    const std::uint64_t seconds = nanoseconds / 1'000'000'000;
    const auto bid = book.best_bid();
    const auto ask = book.best_ask();
    std::printf("  %02d:%02d  ", static_cast<int>(seconds / 3600),
                static_cast<int>(seconds / 60 % 60));
    if (bid) std::printf("bid %.2f", static_cast<double>(*bid) / 100.0);
    if (ask) std::printf("  ask %.2f", static_cast<double>(*ask) / 100.0);
    std::printf("  (%zu orders)\n", book.size());
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fputs("usage: gunzip -c FILE.gz | itch_replay SYMBOL\n", stderr);
        return 1;
    }

    // Pass 1: rebuild the book, and keep a copy of our stock's messages for timing.
    BookBuilder builder(argv[1]);
    std::vector<std::uint8_t> kept;  // each message: 2-byte length, then the message
    std::vector<std::uint8_t> buffer(2 + 65'535);
    std::uint64_t total = 0;
    std::uint64_t ours = 0;
    std::uint64_t crossed = 0;
    std::uint64_t next_print = 0;
    bool market_open = false;
    bool truncated = false;

    while (std::fread(buffer.data(), 1, 2, stdin) == 2) {
        const std::size_t length = read_be<2>(buffer.data());
        if (length == 0) break;  // end-of-session marker
        if (std::fread(buffer.data() + 2, 1, length, stdin) != length) {
            truncated = true;
            break;
        }
        const std::span<const std::uint8_t> message(buffer.data() + 2, length);
        ++total;
        if (message[0] == 'S' && length == 12) {  // system event: regular hours are Q to M
            if (message[11] == 'Q') market_open = true;
            if (message[11] == 'M') market_open = false;
        }
        builder.on_message(message);
        if (!builder.is_ours(message)) continue;

        ++ours;
        kept.insert(kept.end(), buffer.data(), buffer.data() + 2 + length);
        const auto bid = builder.book().best_bid();
        const auto ask = builder.book().best_ask();
        if (market_open && bid && ask && *bid >= *ask) ++crossed;
        const std::uint64_t timestamp = read_be<6>(message.data() + 5);
        if (timestamp >= next_print) {
            print_book(builder.book(), timestamp);
            next_print = (timestamp / 1'800'000'000'000 + 1) * 1'800'000'000'000;  // half-hourly
        }
    }

    const lob::itch::Stats& stats = builder.stats();
    std::printf("\nmessages in file: %llu, for %s: %llu%s\n", static_cast<unsigned long long>(total),
                argv[1], static_cast<unsigned long long>(ours),
                truncated ? "  WARNING: file ended mid-message" : "");
    std::printf("applied %llu, failed %llu, malformed %llu, outside price range %llu\n",
                static_cast<unsigned long long>(stats.applied),
                static_cast<unsigned long long>(stats.failed),
                static_cast<unsigned long long>(stats.malformed),
                static_cast<unsigned long long>(stats.outside));
    std::printf("shares executed against displayed orders: %llu\n",
                static_cast<unsigned long long>(stats.executed_shares));
    std::printf("bid >= ask during market hours: %llu times\n",
                static_cast<unsigned long long>(crossed));
    std::printf("orders left at the end: %zu\n", builder.book().size());
    if (ours == 0) {
        std::puts("no messages found: check the symbol");
        return 1;
    }

    // Pass 2: replay only our messages from memory, so file reading isn't timed.
    std::vector<double> rounds;
    for (int round = 0; round < 11; ++round) {
        BookBuilder replay(argv[1]);
        const auto start = std::chrono::steady_clock::now();
        for (std::size_t at = 0; at < kept.size();) {
            const std::size_t length = read_be<2>(kept.data() + at);
            replay.on_message({kept.data() + at + 2, length});
            at += 2 + length;
        }
        const auto stop = std::chrono::steady_clock::now();
        rounds.push_back(std::chrono::duration<double, std::nano>(stop - start).count() /
                         static_cast<double>(ours));
        if (replay.stats().applied != stats.applied) std::puts("ERROR: replay differs");
    }
    std::sort(rounds.begin(), rounds.end());
    std::printf("in-memory replay: %.1f ns per message, median of %zu rounds (%.1f to %.1f)\n",
                rounds[rounds.size() / 2], rounds.size(), rounds.front(), rounds.back());
    return 0;
}
