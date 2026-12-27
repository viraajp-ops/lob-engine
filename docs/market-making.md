# Does simple market making work once you model the queue?

**No.** Joining the best bid and ask lost money on all three stocks, on both days tested.
Leaving out the queue can hide this: on 30 October 2019 it turned losses of $405 (INTC)
and $404 (MSFT) into apparent profits of $173 and $496.

## Method

- Every order in Nasdaq's ITCH 5.0 feed is replayed, so the exact number of shares ahead
  of each simulated order is known. Orders ahead that trade or cancel move it forward.
- Orders and cancels take 100 microseconds to arrive. An order can still be filled while
  its cancel is on the way.
- The strategy quotes 100 shares at the best bid and ask from 09:35 to 15:55, holds about
  500 shares at most, and closes what is left at the end.
- 30 December 2019 was used to develop and tune. The list of experiments was then fixed,
  and 30 October 2019 was run once.

## Results

Net profit in dollars, including rebates:

| | AAPL Dec | INTC Dec | MSFT Dec | AAPL Oct | INTC Oct | MSFT Oct |
|---|---|---|---|---|---|---|
| Realistic queue | -3,167 | -353 | -943 | -1,655 | -405 | -404 |
| Always first (naive) | -10,787 | -112 | -57 | -2,539 | 173 | 496 |
| No latency | -2,674 | -234 | -445 | -451 | -120 | 603 |
| 10 ms latency | -8,650 | -400 | -1,266 | -4,498 | -476 | -782 |
| Imbalance filter (0.5) | -1,512 | -22 | 63 | -702 | -69 | 42 |

![Value of a fill over time](images/markouts.png)

**Adverse selection beats the spread.** A fill starts out worth 0.3 to 0.9 cents per
share. One second later it is worth between -0.3 and -0.9 cents.

![Effect of queue position](images/queue_position.png)

**Queue position matters.** Being first improved the value of each share on every stock
and day. On AAPL the naive version still lost more in total, because it traded about
three times as many losing shares.

**The imbalance filter did not help.** Quoting only when at least half of the waiting
shares were on our side lost less because it traded far less. The value per share one
second later was worse in five of six cases and unchanged in the sixth. A likely reason,
not proven here, is that stepping out and back in gives up queue position.

## Limits

- Three stocks and two days are too few for statistical claims.
- Nobody reacts to the simulated orders. With 100-share orders the strategy traded about
  11% of AAPL's displayed volume on 30 December, so real results would differ. Orders of
  10 shares lost a similar amount per share.
- The $0.0020 rebate and $0.0030 closing fee are assumptions. Real rates vary.
- Only displayed Nasdaq orders are modelled: no hidden orders and no other exchanges.
- The strategy sees market data instantly. Only its own orders are delayed.

## Reproduce

Extract each stock from the full-day files (see the main README for the download):

```bash
gunzip -c 12302019.NASDAQ_ITCH50.gz | ./build/release/itch_extract AAPL ~/itch/small/AAPL_20191230.itch
```

Repeat for INTC and MSFT, and for `10302019.NASDAQ_ITCH50.gz` with the ending `_20191030`:

```bash
bench/run_study.sh results/study.csv 20191230 20191030
python3 bench/plot_study.py results/study.csv docs/images
```
