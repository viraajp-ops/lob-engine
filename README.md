# Limit order book and matching engine

A single-threaded limit order book and matching engine in C++20, with a Nasdaq
ITCH 5.0 parser that rebuilds a real order book from exchange data.

- Limit, market and IOC orders with price-time priority
- 36.0 million operations per second on a synthetic flow, 2.4x the baseline
- Checked against an independent brute-force engine over 10 million random operations
- Rebuilt AAPL's book for a full trading day: 1.6 million book changes, 0 errors

## Architecture

```mermaid
flowchart LR
    O[Orders] --> E[MatchingEngine]
    E --> T[Trades]
    E --> B[OrderBook]
    F[ITCH 5.0 file] --> P[BookBuilder]
    P --> B
    B --> L[Price ladder<br/>one slot per tick]
    B --> M[IdMap<br/>order id to slot]
    B --> N[Order pool<br/>intrusive queues]
```

`OrderBook` only stores orders and never matches. ITCH messages report what already
happened at the exchange, so the parser updates the book directly and does not go
through the matching engine.

## Results

Synthetic flow of 2,000,000 timed operations, 38.6% cancels, about 10,000 resting orders.

| Version | Throughput | ns/op | p50 | p99 | p99.9 |
|---|---|---|---|---|---|
| Baseline: map + list + unordered_map | 14.88 M/s | 67.2 | 66.4 | 82.0 | 158.9 |
| Level pointer in index | 18.28 M/s | 54.7 | 54.7 | 71.6 | 152.3 |
| Pooled intrusive queue | 22.22 M/s | 45.0 | 44.3 | 58.6 | 135.4 |
| Flat price array | 27.03 M/s | 37.0 | 36.4 | 50.8 | 125.0 |
| Open-addressing id map | 35.97 M/s | 27.8 | 27.3 | 37.8 | 114.6 |

Measured on Apple M3 Pro in an OrbStack Linux VM with GCC 13.3, `-O3 -mcpu=native`.
Versions were run alternately and each value is the median of 7 runs.
See [bench/RESULTS.md](bench/RESULTS.md) for the ITCH replay results.

## Order-flow study

A replication of Cont, Kukanov and Stoikov (2014) on newer Nasdaq data, built on the same
order book. Order flow imbalance explained 71% of the variation in 10-second price moves
in 2019 and 67% on held-out days in 2025, but none of the next move. Queue imbalance does
predict the next move, but earns less than it costs to trade. The claims were fixed before
the 2025 data was opened. **[Read the report](docs/order-flow.md)**

![2019 against 2025](docs/images/ofi_heldout.png)

## Market-making study

The order book also drives a backtester that tracks the exact queue position of simulated
orders. Simple market making lost money on AAPL, INTC and MSFT on both days tested.
Ignoring the queue turned some of those losses into apparent profits.
**[Read the report](docs/market-making.md)**

![Effect of queue position](docs/images/queue_position.png)

## Design trade-offs

- **Profile first.** Sampling showed 37% of baseline time in `cancel`, not in memory
  allocation as expected, so the first change removed its tree search.
- **Flat price array.** Finding a level is one subtraction, but the price range must be
  known in advance, and a sparse book can make the search for the next best price slow.
- **Order pool.** No allocation per order once the pool has grown. The cost is that ASan
  cannot detect use of a released slot, so the randomized test covers that risk.
- **Open addressing.** Avoids a pointer chase per lookup. Erasing moves later entries
  back, so searches stay short and no deleted markers build up.

## Limits

- Latencies are averages over batches of 32 operations, because the timer ticks every
  41 ns. They hide single slow operations.
- Measured in a VM, without CPU pinning or hardware performance counters.
- Single-threaded, with no networking, persistence or risk checks.

## Build and run

Needs Linux, CMake 3.25+, Ninja and GCC 13+.

```bash
cmake --preset asan && cmake --build --preset asan && ctest --preset asan -j 8
cmake --preset release && cmake --build --preset release && ctest --preset release -j 8
./build/release/bench/lob_engine_bench
```

Replay a day of Nasdaq data (3.5 GB download):

```bash
curl -O "https://emi.nasdaq.com/ITCH/Nasdaq%20ITCH/12302019.NASDAQ_ITCH50.gz"
gunzip -c 12302019.NASDAQ_ITCH50.gz | ./build/release/itch_replay AAPL
```
