"""Tries to break the main regression's results. Run main_regression.py first."""
import numpy as np
import pandas as pd
import statsmodels.api as sm

from main_regression import RESULTS, load, read_csv
from rules import fit_line


def placebo(symbol, days):
    """Pairs one day's price moves with the OTHER day's order flow at the same time."""
    a, b = (load(day, symbol).set_index("start") for day in days)
    d = a[["dp", "half_hour"]].join(b[["ofi"]], how="inner")
    return 100 * np.mean([fit_line(g.ofi.to_numpy(), g.dp.to_numpy())[2]
                          for _, g in d.groupby("half_hour")
                          if np.ptp(g.dp) > 0 and np.ptp(g.ofi) > 0])


def exponent_interval(f):
    """lambda with a rough 95% interval that allows for neighbouring half hours."""
    fit = sm.OLS(-np.log(f.slope), sm.add_constant(np.log(f.depth))).fit(
        cov_type="HAC", cov_kwds={"maxlags": 2})
    low, high = fit.conf_int().loc["depth"]
    return fit.params["depth"], low, high


def main():
    days = [d["day"] for d in read_csv("days.csv") if d["role"] == "development"]
    fits = pd.read_csv(RESULTS / "half_hours.csv", dtype={"day": str})
    rows = []
    for symbol, f in fits.groupby("symbol", sort=False):
        curve = f.t_curved_ofi_squared.dropna()
        good = f[(f.slope > 0) & (f.depth > 0)]
        lam, low, high = exponent_interval(good)
        rows.append({"symbol": symbol, "placebo_r2": placebo(symbol, days),
                     "flattens_%": 100 * (curve < -1.96).mean(),
                     "steepens_%": 100 * (curve > 1.96).mean(),
                     "lambda": lam, "low": low, "high": high,
                     "depth_max/min": good.depth.max() / good.depth.min()})
    print("PLACEBO, SHAPE OF THE CURVE, AND LAMBDA")
    print(pd.DataFrame(rows).round(2).to_string(index=False))

    fits["time"] = [f"{(34200 + 1800 * h) // 3600:02d}:{(34200 + 1800 * h) % 3600 // 60:02d}"
                    for h in fits.half_hour]
    print("\nTEN WORST HALF HOURS")
    print(fits.nsmallest(10, "r2_ofi")[["day", "symbol", "time", "r2_ofi", "r2_curved", "t_ofi_ofi",
                                        "slope", "depth"]].round(3).to_string(index=False))


if __name__ == "__main__":
    main()
