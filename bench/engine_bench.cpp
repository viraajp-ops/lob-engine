// Throughput and latency of the matching engine on a synthetic order flow.
// All operations are generated before any timer starts.

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <random>
#include <vector>

#include "lob/matching_engine.hpp"

namespace {

using Clock = std::chrono::steady_clock;
using lob::OrderType;
using lob::Price;
using lob::Quantity;
using lob::Side;

constexpr std::size_t kWarmup = 500'000;      // fills the book and caches; never timed
constexpr std::size_t kMeasured = 2'000'000;  // timed operations per round
constexpr std::size_t kBatch = 32;            // operations per latency sample
constexpr int kRounds = 11;                   // odd, so the median is a real round
constexpr std::size_t kTargetOrders = 10'000; // resting orders the flow settles around
constexpr Price kMinPrice = 9'000;
constexpr Price kMaxPrice = 11'000;

struct Op {
    lob::Order order;
    OrderType type;
    bool is_cancel;
};

std::vector<Op> generate_flow(std::uint64_t seed) {
    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<int> percent(0, 99);
    std::uniform_int_distribution<Quantity> quantity(1, 100);
    std::geometric_distribution<Price> depth(0.05);  // most orders sit near the best price

    lob::MatchingEngine shadow;  // tells us which orders are still live
    std::vector<lob::Trade> trades;
    std::vector<lob::OrderId> ids;
    std::vector<Op> ops;
    ops.reserve(kWarmup + kMeasured);
    Price mid = (kMinPrice + kMaxPrice) / 2;
    lob::OrderId next_id = 0;

    while (ops.size() < kWarmup + kMeasured) {
        if (percent(rng) == 0) {  // the market drifts slowly
            mid = std::clamp<Price>(mid + (percent(rng) < 50 ? 1 : -1), kMinPrice + 500,
                                    kMaxPrice - 500);
        }
        const int cancel_percent = shadow.book().size() < kTargetOrders ? 35 : 55;
        if (percent(rng) < cancel_percent && !ids.empty()) {
            const std::size_t pick = rng() % ids.size();
            const lob::OrderId id = ids[pick];
            ids[pick] = ids.back();
            ids.pop_back();
            if (!shadow.cancel(id)) continue;  // already filled: try another operation
            ops.push_back({{id, Side::Buy, 0, 0}, OrderType::Limit, true});
            continue;
        }
        const Side side = percent(rng) < 50 ? Side::Buy : Side::Sell;
        const int kind = percent(rng);
        const bool aggressive = kind < 15;  // crosses the spread
        const OrderType type = kind < 5    ? OrderType::IOC
                               : kind < 7  ? OrderType::Market
                                           : OrderType::Limit;
        const Price offset = aggressive ? -2 : 1 + depth(rng);
        const Price price = std::clamp(side == Side::Buy ? mid - offset : mid + offset, kMinPrice,
                                       kMaxPrice);
        const lob::Order order{++next_id, side, price, quantity(rng)};
        trades.clear();
        shadow.submit(order, type, trades);
        if (shadow.book().contains(order.id)) ids.push_back(order.id);
        ops.push_back({order, type, false});
    }
    return ops;
}

template <class Engine>
void apply(Engine& engine, const Op& op, std::vector<lob::Trade>& trades, std::uint64_t& count) {
    if (op.is_cancel) {
        engine.cancel(op.order.id);
    } else {
        trades.clear();
        engine.submit(op.order, op.type, trades);
        count += trades.size();
    }
}

double nanoseconds(Clock::duration d) {
    return std::chrono::duration<double, std::nano>(d).count();
}

double median(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

double percentile(const std::vector<double>& sorted, double p) {
    return sorted[static_cast<std::size_t>(p * static_cast<double>(sorted.size() - 1))];
}

void report_timer() {
    std::vector<double> gaps;
    for (int i = 0; i < 100'000; ++i) {
        const auto a = Clock::now();
        const auto b = Clock::now();
        gaps.push_back(nanoseconds(b - a));
    }
    double smallest_step = 1e9;
    for (double g : gaps) {
        if (g > 0) smallest_step = std::min(smallest_step, g);
    }
    double mean = 0;
    for (double g : gaps) mean += g / static_cast<double>(gaps.size());
    std::printf("timer: %.1f ns per reading on average, smallest step seen %.1f ns\n", mean,
                smallest_step);
}

template <class Engine>
void run(const char* name, const std::vector<Op>& ops) {
    std::vector<double> ns_per_op, p50, p99, p999, worst;
    std::vector<lob::Trade> trades;
    trades.reserve(1'000);
    std::uint64_t trade_count = 0;
    std::size_t resting = 0;

    for (int round = 0; round < kRounds; ++round) {
        {  // throughput: one timer around the whole run
            Engine engine;
            trade_count = 0;
            for (std::size_t i = 0; i < kWarmup; ++i) apply(engine, ops[i], trades, trade_count);
            const auto start = Clock::now();
            for (std::size_t i = kWarmup; i < ops.size(); ++i) {
                apply(engine, ops[i], trades, trade_count);
            }
            const auto stop = Clock::now();
            ns_per_op.push_back(nanoseconds(stop - start) / static_cast<double>(kMeasured));
            resting = engine.book().size();
        }
        {  // latency: separate run, one timer reading per batch
            Engine engine;
            std::uint64_t ignored = 0;
            for (std::size_t i = 0; i < kWarmup; ++i) apply(engine, ops[i], trades, ignored);
            std::vector<double> samples;
            samples.reserve(kMeasured / kBatch);
            auto last = Clock::now();
            for (std::size_t i = kWarmup; i + kBatch <= ops.size(); i += kBatch) {
                for (std::size_t j = 0; j < kBatch; ++j) apply(engine, ops[i + j], trades, ignored);
                const auto now = Clock::now();
                samples.push_back(nanoseconds(now - last) / static_cast<double>(kBatch));
                last = now;
            }
            std::sort(samples.begin(), samples.end());
            p50.push_back(percentile(samples, 0.50));
            p99.push_back(percentile(samples, 0.99));
            p999.push_back(percentile(samples, 0.999));
            worst.push_back(samples.back());
        }
    }

    const auto [fastest, slowest] = std::minmax_element(ns_per_op.begin(), ns_per_op.end());
    const double typical = median(ns_per_op);
    std::printf("\n%s\n", name);
    std::printf("  work check:  %llu trades, %zu orders resting at the end\n",
                static_cast<unsigned long long>(trade_count), resting);
    std::printf("  throughput:  %.2f million ops/s (%.1f ns/op, rounds %.1f to %.1f)\n",
                1'000.0 / typical, typical, *fastest, *slowest);
    std::printf("  latency, average of each %zu-op batch, median of %d rounds:\n", kBatch, kRounds);
    std::printf("    p50 %.1f ns   p99 %.1f ns   p99.9 %.1f ns   max %.1f ns\n", median(p50),
                median(p99), median(p999), median(worst));
}

}  // namespace

int main() {
#ifndef NDEBUG
    std::puts("WARNING: this is not a release build, so the numbers mean nothing");
#endif
    report_timer();
    const std::vector<Op> ops = generate_flow(42);
    std::size_t cancels = 0;
    for (const Op& op : ops) cancels += op.is_cancel ? 1 : 0;
    std::printf("flow: %zu operations, %.1f%% cancels\n", ops.size(),
                100.0 * static_cast<double>(cancels) / static_cast<double>(ops.size()));
    run<lob::MatchingEngine>("baseline: std::map + std::list + std::unordered_map", ops);
}
