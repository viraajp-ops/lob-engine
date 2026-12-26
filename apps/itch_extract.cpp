// Copies one stock's messages, plus market-wide system events, out of a full-day
// ITCH 5.0 file. The result is itself a valid ITCH file, only much smaller.
// Usage: gunzip -c FILE.gz | itch_extract SYMBOL OUTPUT

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>
#include <vector>

#include "lob/itch.hpp"

int main(int argc, char** argv) {
    if (argc != 3) {
        std::fputs("usage: gunzip -c FILE.gz | itch_extract SYMBOL OUTPUT\n", stderr);
        return 1;
    }
    std::FILE* output = std::fopen(argv[2], "wb");
    if (output == nullptr) {
        std::perror(argv[2]);
        return 1;
    }

    lob::itch::BookBuilder builder(argv[1]);  // used here only to recognise our stock
    std::vector<std::uint8_t> buffer(2 + 65'535);
    std::uint64_t written = 0;
    bool ok = true;

    while (ok && std::fread(buffer.data(), 1, 2, stdin) == 2) {
        const std::size_t length = lob::itch::read_be<2>(buffer.data());
        if (length == 0) break;  // end-of-session marker
        if (std::fread(buffer.data() + 2, 1, length, stdin) != length) {
            std::fputs("error: input ended mid-message\n", stderr);
            ok = false;
            break;
        }
        const std::span<const std::uint8_t> message(buffer.data() + 2, length);
        if (message[0] == 'R') builder.on_message(message);
        if (message[0] != 'S' && !builder.is_ours(message)) continue;
        ok = std::fwrite(buffer.data(), 1, 2 + length, output) == 2 + length;
        ++written;
    }
    ok = std::fclose(output) == 0 && ok;
    if (!ok) {
        std::fputs("error: the output file is incomplete\n", stderr);
        return 1;
    }
    std::printf("wrote %llu messages to %s\n", static_cast<unsigned long long>(written), argv[2]);
    return 0;
}
