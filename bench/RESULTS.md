
## Matching engine

Synthetic flow, 2,000,000 timed operations after 500,000 warm-up, 38.6% cancels,
about 10,000 resting orders. Latencies are averages over batches of 32 operations,
because the timer ticks only every 41 ns. Median of 3 runs of 11 rounds each.
Apple Silicon, OrbStack Linux VM, GCC 13.3, -O3 -mcpu=native, single thread.

| Version | Throughput | ns/op | p50 | p99 | p99.9 |
|---|---|---|---|---|---|
| Baseline: map + list + unordered_map | 14.54 M ops/s | 68.8 | 69.0 | 83.3 | 161.5 |
| Level pointer in index (no tree search on cancel) | 18.41 M ops/s | 54.3 | 53.4 | 67.7 | 138.0 |
| Pooled intrusive queue | 22.12 M ops/s | 45.2 | 44.3 | 59.9 | 135.4 |

From the pooled queue onward, versions are compared by alternating runs (bench/compare.sh, median of 7).
