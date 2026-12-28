// Checks that one stock's ITCH extract is complete and rebuilds a valid book.
// It prints no prices or volumes, so it is safe to run on held-out days.
// Usage: itch_check SYMBOL FILE

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>
#include <vector>

#include "lob/itch.hpp"

int main(int argc, char** argv) {
    if (argc != 3) {
        std::fputs("usage: itch_check SYMBOL FILE\n", stderr);
        return 1;
    }
    std::FILE* input = std::fopen(argv[2], "rb");
    if (input == nullptr) {
        std::perror(argv[2]);
        return 1;
    }

    constexpr std::uint64_t kSecond = 1'000'000'000;
    lob::itch::BookBuilder builder(argv[1]);
    std::vector<std::uint8_t> buffer(2 + 65'535);
    std::uint64_t ours = 0;
    std::uint64_t in_hours = 0;
    std::uint64_t crossed = 0;  // bid >= ask right after one of our messages
    std::uint64_t open = 0;
    std::uint64_t close = 0;
    bool complete = true;

    while (true) {
        const std::size_t header = std::fread(buffer.data(), 1, 2, input);
        if (header == 0) break;
        const std::size_t length = header == 2 ? lob::itch::read_be<2>(buffer.data()) : 0;
        if (header != 2 || length == 0 ||
            std::fread(buffer.data() + 2, 1, length, input) != length) {
            complete = false;
            break;
        }
        const std::span<const std::uint8_t> message(buffer.data() + 2, length);
        if (message[0] == 'S' && length == 12) {
            const std::uint64_t time = lob::itch::read_be<6>(message.data() + 5);
            if (message[11] == 'Q') open = time;
            if (message[11] == 'M') close = time;
        }
        builder.on_message(message);
        if (!builder.is_ours(message)) continue;
        ++ours;
        if (open == 0 || close != 0) continue;
        ++in_hours;
        const auto bid = builder.book().best_bid();
        const auto ask = builder.book().best_ask();
        if (bid && ask && *bid >= *ask) ++crossed;
    }
    std::fclose(input);

    const auto near = [](std::uint64_t time, std::uint64_t target) {
        return time + kSecond >= target && time <= target + kSecond;
    };
    const bool full_day = near(open, 34'200 * kSecond) && near(close, 57'600 * kSecond);
    const lob::itch::Stats& stats = builder.stats();
    const bool ok = complete && full_day && in_hours > 0 && stats.failed == 0 &&
                    stats.malformed == 0;
    std::printf("%s %-5s messages %llu, failed %llu, malformed %llu, crossed %llu%s%s\n",
                ok ? "PASS" : "FAIL", argv[1], static_cast<unsigned long long>(ours),
                static_cast<unsigned long long>(stats.failed),
                static_cast<unsigned long long>(stats.malformed),
                static_cast<unsigned long long>(crossed), complete ? "" : ", CUT SHORT",
                full_day ? "" : ", NOT A FULL 9:30-16:00 DAY");
    return ok ? 0 : 1;
}
