#include "lob/price.hpp"
#include <limits>

namespace lob {

std::optional<Price> parse_price(std::string_view text) noexcept {
    if (text.empty()) return std::nullopt;

    Price value = 0;
    constexpr Price kMax = std::numeric_limits<Price>::max();
    bool seen_dot = false;
    int digits = 0;    // digits seen in total
    int decimals = 0;  // digits seen after the dot
    constexpr int kMaxDecimals = 4;

    for (char c : text) {
        if (c == '.') {
            if(seen_dot || !digits) return std::nullopt;
            seen_dot=true;
            continue;  // a dot isn't a digit, so skip the code below
        }

        if (c < '0' || c > '9') return std::nullopt;
        if(decimals==kMaxDecimals) return std::nullopt;

        const Price digit = c - '0';
        if(value > (kMax-digit)/10) return std::nullopt;
        value = value * 10 + digit;
        if(seen_dot) decimals++;
        else digits++;
    }

    if(seen_dot && !decimals) return std::nullopt;

    while(decimals<kMaxDecimals){
        if(value>kMax/10) return std::nullopt;
        value*=10;
        ++decimals;
    }
    return value;
}

}  