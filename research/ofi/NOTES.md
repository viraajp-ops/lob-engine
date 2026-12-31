# Order flow imbalance: replication notes

Paper: Cont, Kukanov, Stoikov, "The Price Impact of Order Book Events",
J. Financial Econometrics 12(1), 2014, 47-88.
Read: arXiv 1011.6402v3 (Apr 2011) and the SSRN version of 30 Apr 2012.
Not read: the published journal text (paywalled). Targets come from 2012.

## Fixed definitions
- Interval 10 s. One regression per stock per half hour (180 points).
- dP: change in midpoint, in ticks (1 cent). OFI: units of 100 shares.
- e_n = qb_n*1{Pb_n>=Pb_n-1} - qb_n-1*1{Pb_n<=Pb_n-1}
      - qa_n*1{Pa_n<=Pa_n-1} + qa_n-1*1{Pa_n>=Pa_n-1}
- Depth D: queue sizes just before/after a price change (2012 p.10).
  Also compute the plain average depth (2011) as a robustness check.
- An ITCH Replace is ONE book update, not a cancel plus an add.
- Standard errors: Newey-West.

## Known differences from the paper
- Nasdaq book only, not the best quote across all exchanges.
- 7 stocks (stocks.csv): 4 from the paper's 50, picked by hand, and 3 that are not.
- 4 days (2 in 2019, 2 in 2025) instead of 21 days in April 2010.

## Days already seen (never held out)
- 2019-10-30, 2019-12-30 (used in the market-making study)

## Predictions (written before the main regression)
First draft suggested by my AI mentor from the paper's numbers and the table of
spreads and depths, before any regression was run. I changed: nothing yet.
R2 in percent. "Same price" leaves out updates that moved a best price.

| Stock | R2 now | R2 now, same price | R2 next 10 s | Why |
|---|---|---|---|---|
| AAPL | 55 | 30 | 1 | thin queue, 2-3 cent spread: deeper levels matter more |
| MSFT | 65 | 40 | 1 | close to the paper's average stock |
| INTC | 65 | 45 | 1 | 1 cent spread, deep queue |
| SLB | 70 | 45 | 1 | the paper found 71 on Nasdaq data |
| BAC | 60 | 45 | 1 | paper found 79, but here the price rarely moves in 10 s |
| AMD | 65 | 45 | 1 | the paper found 64 |
| CME | 30 | 15 | 1 | the paper found 35, and Nasdaq shows only part of a thin book |

- Depth exponent lambda, all stocks: 1.0 (simple model; the paper found 1.05)
- Slope for BAC compared with AAPL: about 55 times smaller (ratio of depths)

## Data split (fixed before downloading the 2025 days)
- Development: 2019-10-30 and 2019-12-30. All choices are made here.
- Held out: 2025-12-08 and 2025-12-09. Integrity checks only until the final test.
- 2025-11-28 was skipped (half day). 2025-12-10 was skipped (Fed decision day).
- Held-out test A: models frozen on 2019, applied to both 2025 days.
- Held-out test B: same method refitted on 2025-12-08, tested on 2025-12-09.
  If A fails and B works, the coefficients moved but the relationship did not.
- The two 2025 days are neighbours and share market conditions, so this is
  evidence from one short period, not proof that the result is stable.
- Fed decision day in development: 2019-10-30 had a 14:00 announcement. Check in
  the robustness tests whether results depend on that afternoon.

## Main regression: results (development days, same 10 seconds)
- Average R2 over 7 stocks: 70.7% (paper: 65%). Trades only: 36.1% (paper: 32%).
- Placebo, prices paired with the other day's order flow: R2 below 1% for every stock.
- The predictions were too low for all seven stocks.
- Not a straight line here: a curve term is significant in 53% of half hours
  (paper: 17%), and it nearly always flattens for large imbalances.
- lambda within a stock is below 1 for MSFT, INTC, SLB and BAC (95% interval).
  Across all stocks pooled it is 1.07.
- slope x depth is 0.36 to 0.40 for six stocks. The simple model says 0.5.
- CME fits worst, most of all at 09:30.
- INTC 2019-12-30 10:30: R2 is 9% for a line and 82% for a curve. To investigate.
- INTC case explained: one 10 s interval had OFI -1452 (typical size 38) and trade
  imbalance -1469 with no price change. Trades used up a very large visible bid.

## Robustness: experiments (list fixed before running, development days only)
Every one is reported, whatever it shows.
- A. Interval length: 1, 5, 10, 30, 60 and 120 seconds.
- B. Time of day: fit, impact and depth for each half hour.
- C. Fed afternoon: 2019-10-30 from 14:00, against 2019-12-30 as a control.
- D. Depth definition: queue at price changes against the plain average queue.
- E. Giant imbalances: does the curve survive without the largest 1% and 5% of |OFI|?
Not tested: 5-minute intervals (two days give too few) and deeper book levels.

## Robustness: results (development days)
- A. Average adjusted R2 is 59% at 1 s and 67 to 72% from 5 s to 120 s.
- B. In the first half hour, depth is 0.57 and impact 1.71 times each stock's average.
  Impact at the open is 3.4 times the close (paper: 5).
- C. Fed afternoon: average R2 67%. Relative to the control day the fit fell for MSFT,
  AMD and BAC but not for AAPL, SLB or CME. One event, so no causal claim.
- D. CORRECTION to the main regression: "lambda below 1" depends on the depth definition. With
  the plain average queue lambda is 0.97 to 1.09 for six stocks (CME: 1.94). Possible
  cause: depth at price changes is measured from few, noisy moments.
- E. Half hours that flatten: 49%, then 36% and 20% without the largest 1% and 5% of
  |OFI|. A line is adequate for ordinary imbalances; large ones have less impact.
  Dropping extremes also makes a curve harder to detect.

## Prediction: experiments (fixed before running, development days only)
Question: does order flow in one interval predict the price move in the NEXT one?
- Fit on one development day, test on the other, then swap. No intercept.
- Main test: 10 s, OFI alone, averaged over the seven stocks. Guess: R2 of 1%.
- Models: last price move; OFI; queue imbalance at the end of the interval; all three.
- Baseline: "the price will not move". Out-of-sample R2 is measured against it.
- Lengths: 1, 5, 10, 30 and 60 s. The next interval is as long as the last one.
- OFI is divided by the average queue of the PAST 30 minutes only.
- Inputs are clipped at the training day's 99% level, because the robustness tests showed
  that giant imbalances distort a line.
- Control: forecasts from the other day's inputs should have no skill.

## Prediction: results (development days, out of sample)
- MAIN TEST FAILED. OFI at 10 s: average R2 -0.31% (guess: 1%). Most of the shortfall is
  CME on 2019-12-30; without CME the average is about zero.
- OFI at 1 s: 0.21% (t = 6.5). Gone by 5 s.
- Queue imbalance at 10 s: 1.75% (t = 10.6), from 6.0% for BAC to about zero for AAPL
  and CME. It was on the list but was not the main test, so it needs confirming.
- The strongest 10% of forecasts gain less than half the spread for every stock, so
  crossing the spread to use them would lose money even before fees.

## Claims to confirm on the held-out days (written before opening them)
1. Same-interval R2 of OFI at 10 s stays high: average above 50%.
2. OFI does not predict the next 10 s: average out-of-sample R2 below 0.5%.
3. Queue imbalance does: average out-of-sample R2 above 0.5% at 10 s, t above 1.96.
4. The gain of the strongest 10% of forecasts stays below the half spread.

## Trading costs: experiments (fixed before running, development days only)
Question: can the queue-imbalance signal make money after costs?
- TAKER: when one side holds 90% of the waiting shares, cross the spread in that
  direction, hold 10 s, cross back. Fee $0.0030 per share each way.
- PASSIVE: rest 100 shares at the best prices, 500 shares at most, rebate $0.0020.
  - join_best: always quote. filter_0.5: quote a side only while it holds at least
    half of the waiting shares (both from the market-making project).
  - patient: start quoting at 0.5 but leave only below 0.2, to keep our queue place.
- Latency: 0, 100 microseconds and 10 ms. No threshold is tuned.
- Main test: patient at 100 microseconds, value per share 10 s after the fill plus the
  rebate, averaged over the seven stocks. Above zero would mean the signal pays.

## Trading costs: results (development days)
- Check: join_best and filter_0.5 reproduce the market-making study exactly
  (AAPL and INTC, 2019-12-30).
- MAIN TEST FAILED. Patient at 100 us: -0.59 cents per share after costs, negative on
  14 of 14 stock-days. Always quoting: -0.46. Simple filter: -0.67.
- Taker: the midpoint moves 0.27 to 0.54 cents our way in 10 s, but the round trip
  costs at least 1.65 cents. It loses on every stock-day.
- The simple filter beats always quoting at zero latency (-0.20 against -0.34) but not
  at 100 us. Possible cause: cancels arrive too late to avoid the worst fills.
- Filters lose fewer dollars only because they trade less.

## More claims for the held-out days (written before opening them)
5. Patient at 100 us stays below zero after costs, averaged over the seven stocks.
6. The taker loses on average on every stock.

## Held-out test: rules (written before opening the held-out days)
How each claim is judged. Averages are over the seven stocks and both 2025 days.
1. Main regression at 10 s, one fit per half hour as in 2019: average R2 > 50%.
2. Test A, OFI at 10 s: average out-of-sample R2 < 0.5%.
3. Test A, queue imbalance at 10 s: average out-of-sample R2 > 0.5% and t > 1.96.
4. Test A, "all three" at 10 s, strongest 10% of forecasts: gain < half spread for
   every stock.
5. Patient at 100 us: average value after costs < 0.
6. Taker at 100 us: average value after costs < 0 for every stock.
Test A (models fitted on both 2019 days, then frozen) decides. Test B (fitted on
2025-12-08, tested on 2025-12-09) is reported next to it but decides nothing.
Prices still moved in whole cents: the SEC had postponed the half-cent tick.
The test runs once. Every claim is reported, whatever it shows.

## Held-out test: results (held-out days, run once on 2026-12-31)
- ALL SIX CLAIMS HELD: 1) 67.4%  2) -0.01%  3) 0.73%, t = 7.2  4) closest stock -0.20
  ticks  5) -0.59 cents  6) best stock -1.40 cents.
- An attempt on 2026-12-30 stopped before printing or saving any result, because the
  2025-12-08 files were missing. No code or rule changed because of it.
- The queue signal is weaker than in 2019 (0.73% against 1.75%). Refitting on 2025 data
  (test B) also gives 0.73%, so stale coefficients are not the reason.
- MSFT and AMD fit much worse than in 2019 and now have wide spreads; BAC fits better.
  Seen after opening the data, so this is an idea, not a tested result.
- DID NOT REPEAT: at 100 us in 2019 the simple filter was worse per share than always
  quoting. In 2025 it was better on average (-0.53 against -0.63) but on only 6 of 14
  stock-days. No claim either way.
