# Benchmark results

Matching engine on a synthetic flow: 2,000,000 timed operations after 500,000 warm-up,
38.6% cancels, about 10,000 resting orders. Latencies are averages over batches of 32
operations, because the timer ticks only every 41 ns. Versions were run alternately
with bench/compare.sh; each value is the median of 7 runs.

Apple Silicon Mac, OrbStack Linux VM, GCC 13.3, -O3 -mcpu=native, single thread.

| Version | Throughput | ns/op | p50 | p99 | p99.9 |
|---|---|---|---|---|---|
| Baseline: map + list + unordered_map | 14.88 M ops/s | 67.2 | 66.4 | 82.0 | 158.9 |
| Level pointer in index | 18.28 M ops/s | 54.7 | 54.7 | 71.6 | 152.3 |
| Pooled intrusive queue | 22.22 M ops/s | 45.0 | 44.3 | 58.6 | 135.4 |
| Flat price array | 27.03 M ops/s | 37.0 | 36.4 | 50.8 | 125.0 |
| Open-addressing id map | 35.97 M ops/s | 27.8 | 27.3 | 37.8 | 114.6 |

Other: parse_price("101.25") takes 8.53 ns (median of 10 repetitions).

## Nasdaq ITCH 5.0 replay

AAPL, 30 December 2019, from the full-day Nasdaq TotalView-ITCH file.

| Measure | Value |
|---|---|
| Messages in file | 268,744,780 |
| AAPL messages | 1,519,865 |
| Book changes applied | 1,609,099 |
| Failed or malformed updates | 0 |
| Bid >= ask during market hours | 0 |
| Orders left at end of day | 0 |
| In-memory replay, median of 11 rounds | 29.1 ns per message (28.5 to 55.8) |

## Nasdaq ITCH 5.0 replay

AAPL, 30 December 2019, from the full-day Nasdaq TotalView-ITCH file.

| Measure | Value |
|---|---|
| Messages in file | 268,744,780 |
| AAPL messages | 1,519,865 |
| Book changes applied | 1,609,099 |
| Failed or malformed updates | 0 |
| Bid >= ask during market hours | 0 |
| Orders left at end of day | 0 |
| In-memory replay, median of 11 rounds | 29.1 ns per message (28.5 to 55.8) |
