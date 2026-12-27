#include "lob/backtest_runner.hpp"

#include <cstddef>
#include <cstdio>
#include <span>

#include "lob/itch.hpp"

namespace lob::sim {

std::optional<std::vector<std::uint8_t>> read_file(const std::string& path) {
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) return std::nullopt;
    std::vector<std::uint8_t> bytes;
    std::vector<std::uint8_t> chunk(1 << 20);
    std::size_t count = 0;
    while ((count = std::fread(chunk.data(), 1, chunk.size(), file)) > 0) {
        bytes.insert(bytes.end(), chunk.data(), chunk.data() + count);
    }
    const bool ok = std::ferror(file) == 0;
    std::fclose(file);
    if (!ok) return std::nullopt;
    return bytes;
}

Result run_backtest(const std::vector<std::uint8_t>& bytes, std::string_view symbol,
                    Strategy& strategy, const Config& config) {
    itch::BookBuilder builder(symbol);
    Backtester backtester(builder.book(), strategy, config);
    builder.set_listener([&](const MarketEvent& event) { backtester.before_change(event); });

    for (std::size_t at = 0; at + 2 <= bytes.size();) {
        const std::size_t length = itch::read_be<2>(bytes.data() + at);
        if (length == 0 || at + 2 + length > bytes.size()) break;
        const std::span<const std::uint8_t> message(bytes.data() + at + 2, length);
        builder.on_message(message);
        if (builder.is_ours(message) && length >= 11) {
            backtester.after_message(itch::read_be<6>(message.data() + 5));
        }
        at += 2 + length;
    }
    return backtester.finish();
}

}  // namespace lob::sim
