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
- 3 large stocks that are not in the paper's sample of 50.
- 2019 onward instead of April 2010; far fewer days than 21.

## Days already seen (never held out)
- 2019-10-30, 2019-12-30 (used in the market-making study)

## My predictions (TODO: fill in before Milestone 3)
| Question | AAPL | MSFT | INTC | Why |
|---|---|---|---|---|
| R2 of dP on OFI, 10 s | | | | |
| R2 without price-changing events | | | | |
| lambda (depth exponent) | | | | |
| R2 for the NEXT 10 s | | | | |
