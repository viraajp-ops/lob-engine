#include "lob/price.hpp"

#include <gtest/gtest.h>

#include <limits>
#include <optional>
#include <string_view>

namespace {

using lob::parse_price;
using lob::Price;

TEST(ParsePrice, AcceptsValidPrices) {
    EXPECT_EQ(parse_price("0"), Price{0});
    EXPECT_EQ(parse_price("101"), Price{1'010'000});
    EXPECT_EQ(parse_price("101.25"), Price{1'012'500});
    EXPECT_EQ(parse_price("0.0001"), Price{1});
    EXPECT_EQ(parse_price("0.1"), Price{1'000});
    EXPECT_EQ(parse_price("007.50"), Price{75'000});
}

TEST(ParsePrice, RejectsMalformedText) {
    for (std::string_view s : {"", ".", "1.", ".5", "-1", "+1", " 1", "1 ",
                               "1.2.3", "1,5", "abc", "1e3", "1.2x"}) {
        EXPECT_EQ(parse_price(s), std::nullopt) << "input: '" << s << "'";
    }
}

TEST(ParsePrice, RejectsMoreThanFourDecimals) {
    EXPECT_EQ(parse_price("1.23456"), std::nullopt);
    EXPECT_EQ(parse_price("1.00000"), std::nullopt);
}

TEST(ParsePrice, HandlesInt64Boundary) {
    EXPECT_EQ(parse_price("922337203685477.5807"), std::numeric_limits<Price>::max());
    EXPECT_EQ(parse_price("922337203685477.5808"), std::nullopt);
    EXPECT_EQ(parse_price("922337203685478"), std::nullopt);
    EXPECT_EQ(parse_price("99999999999999999999999999"), std::nullopt);
}

TEST(ParsePrice, DoesNotReadPastTheView) {
    constexpr std::string_view buffer = "101.2599";
    EXPECT_EQ(parse_price(buffer.substr(0, 6)), Price{1'012'500});
}

}  // namespace
