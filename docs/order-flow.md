# Does order flow move prices, and can you trade on it?

**It explains the present, not the future.** Order flow imbalance explained 71% of the
variation in 10-second price moves in 2019 and 67% on held-out days in 2025, but none of
the next 10 seconds. A related signal, the imbalance of the waiting queues, does predict
the next move. It earns less than it costs to trade.

This is a replication and extension of Cont, Kukanov and Stoikov, *The Price Impact of
Order Book Events* (Journal of Financial Econometrics, 2014), on newer Nasdaq data.

## The six claims

The claims and the rules for judging them were pushed to GitHub before the 2025 data was
opened. The test was run once, on 31 December 2026. An attempt the day before had stopped
before showing any result, because a data file was missing.

| Claim | 2019 | 2025, held out | Held? |
|---|---|---|---|
| Order flow explains the same 10 s: average R² above 50% | 70.7% | 67.4% | Yes |
| It does not predict the next 10 s: R² below 0.5% | -0.31% | -0.01% | Yes |
| Queue imbalance does: R² above 0.5%, t above 1.96 | 1.75% | 0.73%, t = 7.2 | Yes |
| The strongest forecasts gain less than half the spread, on every stock | Yes | Yes | Yes |
| Patient passive quoting loses after costs (cents per share) | -0.59 | -0.59 | Yes |
| Crossing the spread on the signal loses on every stock | Yes | Yes | Yes |

![2019 against 2025](images/ofi_heldout.png)

## Method

- **Data.** Every order in Nasdaq's ITCH 5.0 feed for seven stocks. Development days: 30
  October and 30 December 2019. Held-out days: 8 and 9 December 2025.
- **Stocks.** AAPL, MSFT and INTC, plus four from the paper picked by hand: SLB, BAC, AMD
  and CME. CME had the paper's worst fit, so the sample is not only easy cases.
- **Order flow imbalance (OFI).** The net change of the queues at the best bid and ask.
  Buyers joining the bid or sellers leaving the ask count as positive.
- **Same-interval fit.** The price change is regressed on OFI over the same 10 seconds,
  once per stock and half hour, as in the paper.
- **Prediction.** Models are always tested on days they were not fitted on. R² is measured
  against forecasting no change. Inputs use only past data.
- **Errors.** Standard errors are Newey-West. For forecasts, skill is averaged over the
  stocks at each moment first, because the stocks move together.

## Results on the development days

**The paper's main result holds.** The average R² is 70.7% (paper: 65%). Trades alone give
36.1% (paper: 32%). Pairing prices with the other day's order flow gives less than 1%, so
the fit is not an accident of the method. It stays between 67% and 72% for intervals from
5 seconds to 2 minutes.

**Deeper queues mean less impact.** Across stocks whose depth differs by over 100 times,
impact falls roughly as one over depth. Except for CME, most points lie below the paper's
simple model, which has no fitted parameters.

![Impact against depth](images/ofi_impact_depth.png)

**Large imbalances move prices less than a straight line says.** Impact flattens
significantly in 49% of half hours, and in 20% after removing the largest 5% of
imbalances. The paper rejected such a curve. The effect was also there in 2025 (63%).

**OFI does not predict.** This was the main prediction test, with a guess of 1%, and it
failed: the out-of-sample R² was -0.31% at 10 seconds. Queue imbalance reached 1.75%, best
for stocks with deep queues (BAC 6.0%) and about zero for AAPL and CME.

![Predicting the next move](images/ofi_predict.png)

**The signal does not survive costs.** When one side holds 90% of the waiting shares, the
midpoint moves 0.3 to 0.5 cents in that direction over 10 seconds. Crossing the spread
twice costs at least 1.65 cents. Quoting passively and leaving only when the signal turns
bad loses 0.59 cents per share after costs, on 14 of 14 stock-days.

## What changed and what I got wrong

- **The queue signal weakened**, from 1.75% to 0.73%. Refitting on 2025 data gives 0.73%
  too, so old coefficients are not the reason.
- **MSFT and AMD fit much worse in 2025** (54% and 60%, from 77% each). Their spreads are
  now several cents wide. I noticed this after opening the data, so it is an idea to test.
- **Corrected:** I first reported that impact falls more slowly than one over depth within
  a stock. That finding vanished with a simpler depth measure, so I withdrew it.
- **Did not repeat:** in 2019 a simple queue filter made fills worse at 100 microseconds
  of latency. In 2025 the evidence was mixed, so I make no claim.
- **Predictions:** the guesses for the same-interval fit were too low for all seven stocks.

## Limits

- Four days and seven stocks. The 2025 days are neighbours, so they are one short period.
- OFI is partly circular, because it includes the orders that move the price. Leaving
  those out lowers R² to 62.5% in 2019 and 55.4% in 2025, but flow that builds up to a
  price change still counts. The prediction test does not have this problem.
- Only Nasdaq's visible orders are used. The paper used the best quotes of all exchanges.
- Nobody reacts to the simulated orders, and the fees ($0.0030) and rebates ($0.0020) are
  assumptions.
- The paper's figures come from the authors' April 2012 version, not the journal text.

## Reproduce

The [research log](../research/ofi/NOTES.md) holds the predictions, experiment lists and
corrections in the order they were written. Each day is a 3.5 to 9 GB download.

```bash
python3 -m venv ~/ofi-venv && ~/ofi-venv/bin/pip install pandas statsmodels matplotlib
for day in 20191030 20191230 20251208 20251209; do research/ofi/get_day.sh $day; done
research/ofi/make_features.sh && research/ofi/make_features.sh 1
for step in main_regression robustness predict; do ~/ofi-venv/bin/python research/ofi/$step.py; done
research/ofi/signal_study.sh && ~/ofi-venv/bin/python research/ofi/signal_table.py
```

`research/ofi/heldout.sh --rehearse` runs the held-out code on the 2019 days. With `--open`
it refuses to run again while the saved results exist.
