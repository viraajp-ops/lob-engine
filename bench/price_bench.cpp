#include "lob/price.hpp"

#include <benchmark/benchmark.h>

#include <string_view>

namespace {

void BM_ParsePrice(benchmark::State& state) {
    std::string_view text = "101.25";
    for (auto _ : state) {
        benchmark::DoNotOptimize(text);  // input may have changed: no constant folding
        auto price = lob::parse_price(text);
        benchmark::DoNotOptimize(price);  // result is used: no dead-code elimination
    }
}
BENCHMARK(BM_ParsePrice);

}  // namespace
