#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "lob/backtest.hpp"

namespace lob::sim {

// Reads a whole file into memory, or returns nullopt if it can't be read.
[[nodiscard]] std::optional<std::vector<std::uint8_t>> read_file(const std::string& path);

// Replays one stock's ITCH messages through a strategy.
[[nodiscard]] Result run_backtest(const std::vector<std::uint8_t>& bytes, std::string_view symbol,
                                  Strategy& strategy, const Config& config);

}  // namespace lob::sim
