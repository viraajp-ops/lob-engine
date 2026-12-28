// Copies chosen stocks' messages, plus market-wide system events, out of a full-day
// ITCH 5.0 file. Each result is itself a valid ITCH file, only much smaller.
// Usage: gunzip -c FILE.gz | itch_extract SYMBOL OUTPUT [SYMBOL OUTPUT ...]

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <span>
#include <vector>

#include "lob/itch.hpp"

namespace {

struct Target {
    explicit Target(const char* name, std::FILE* output)
        : symbol(name), file(output), builder(name, 1) {}
    const char* symbol;
    std::FILE* file;
    lob::itch::BookBuilder builder;  // used here only to recognise our stock
    std::uint64_t written = 0;
};

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3 || argc % 2 == 0) {
        std::fputs("usage: gunzip -c FILE.gz | itch_extract SYMBOL OUTPUT [SYMBOL OUTPUT ...]\n",
                   stderr);
        return 1;
    }
    std::vector<std::unique_ptr<Target>> targets;
    for (int i = 1; i < argc; i += 2) {
        std::FILE* output = std::fopen(argv[i + 1], "wb");
        if (output == nullptr) {
            std::perror(argv[i + 1]);
            return 1;
        }
        targets.push_back(std::make_unique<Target>(argv[i], output));
    }

    std::vector<std::uint8_t> buffer(2 + 65'535);
    bool ok = true;
    while (ok) {
        const std::size_t header = std::fread(buffer.data(), 1, 2, stdin);
        if (header == 0) break;
        const std::size_t length = header == 2 ? lob::itch::read_be<2>(buffer.data()) : 0;
        if (header == 2 && length == 0) break;  // end-of-session marker
        if (header != 2 || std::fread(buffer.data() + 2, 1, length, stdin) != length) {
            std::fputs("error: input ended mid-message\n", stderr);
            ok = false;
            break;
        }
        const std::span<const std::uint8_t> message(buffer.data() + 2, length);
        for (const auto& target : targets) {
            if (message[0] == 'R') target->builder.on_message(message);
            if (message[0] != 'S' && !target->builder.is_ours(message)) continue;
            ok = std::fwrite(buffer.data(), 1, 2 + length, target->file) == 2 + length && ok;
            ++target->written;
        }
    }
    // Read to the very end, so gunzip can finish and verify its checksum.
    while (std::fread(buffer.data(), 1, buffer.size(), stdin) > 0) {
    }
    if (std::ferror(stdin) != 0) ok = false;

    for (const auto& target : targets) {
        ok = std::fclose(target->file) == 0 && ok;
        std::printf("%-6s %llu messages\n", target->symbol,
                    static_cast<unsigned long long>(target->written));
    }
    if (!ok) {
        std::fputs("error: the output files are incomplete\n", stderr);
        return 1;
    }
    return 0;
}
