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

## My predictions (TODO: fill in before Milestone 3)
| Question | AAPL | MSFT | INTC | Why |
|---|---|---|---|---|
| R2 of dP on OFI, 10 s | | | | |
| R2 without price-changing events | | | | |
| lambda (depth exponent) | | | | |
| R2 for the NEXT 10 s | | | | |

## Data split (fixed before downloading the 2025 days)
- Development: 2019-10-30 and 2019-12-30. All choices are made here.
- Held out: 2025-12-08 and 2025-12-09. Integrity checks only until Milestone 7.
- 2025-11-28 was skipped (half day). 2025-12-10 was skipped (Fed decision day).
- Held-out test A: models frozen on 2019, applied to both 2025 days.
- Held-out test B: same method refitted on 2025-12-08, tested on 2025-12-09.
  If A fails and B works, the coefficients moved but the relationship did not.
- The two 2025 days are neighbours and share market conditions, so this is
  evidence from one short period, not proof that the result is stable.
