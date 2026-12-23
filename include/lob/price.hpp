#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace lob {

using Price = std::int64_t;  // in units of 1/10000 of a currency unit

inline constexpr Price kPriceScale = 10'000;

// Parses a non-negative decimal such as "101.25" into scaled units (1012500).
// Returns nullopt if the text is malformed or cannot be represented exactly.
[[nodiscard]] std::optional<Price> parse_price(std::string_view text) noexcept;

}  // namespace lob
