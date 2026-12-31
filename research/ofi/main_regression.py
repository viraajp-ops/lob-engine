"""Milestone 3: does order flow explain the price move in the SAME 10 seconds?

One regression per stock per half hour, as in the paper. Development days only.
Run: ~/ofi-venv/bin/python research/ofi/main_regression.py
"""
import csv
import os
import pathlib
import re

import matplotlib
import numpy as np
import pandas as pd
import statsmodels.api as sm

from rules import depth_exponent, fit_line, half_hour_depth

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[1]
FEATURES = pathlib.Path(os.environ.get("OFI_FEATURES", pathlib.Path.home() / "itch/features"))
RESULTS = ROOT / "results/ofi"
IMAGES = ROOT / "docs/images"
LAGS = 4         # Newey-West: 4 * (180 / 100) ** (2 / 9), rounded down
MIN_ROWS = 100   # skip a half hour with fewer usable rows than this
MODELS = {"ofi": ["ofi"], "same_price": ["ofi_same_price"], "trades": ["trade_imbalance"],
          "both": ["ofi", "trade_imbalance"], "curved": ["ofi", "ofi_squared"]}


def read_csv(name):
    with open(HERE / name, newline="") as file:
        return list(csv.DictReader(file))


def load(day, symbol):
    d = pd.read_csv(FEATURES / f"{day}_{symbol}.csv")
    d["dp"] = d.mid_end - d.mid_start  # ticks
    for column in ["ofi", "ofi_same_price", "trade_imbalance"]:
        d[column] = d[column] / 100.0  # units of 100 shares, as in the paper
    d["ofi_squared"] = d.ofi * d.ofi.abs()
    d["half_hour"] = (d.start - 34200) // 1800
    return d[d.bad == 0]


def newey_west(d, columns):
    """R2 and one t-statistic per column. None if some column never varies."""
    if any(np.ptp(d[c]) == 0 for c in columns):
        return None
    scaled = d[columns] / d[columns].std()  # only for numerical accuracy; t is unchanged
    fit = sm.OLS(d.dp, sm.add_constant(scaled)).fit(cov_type="HAC", cov_kwds={"maxlags": LAGS})
    return fit.rsquared, fit.tvalues[columns].tolist()


def fit_half_hours(days, symbols):
    rows, skipped = [], []
    for day in days:
        for symbol in symbols:
            for half_hour, d in load(day, symbol).groupby("half_hour"):
                if len(d) < MIN_ROWS or np.ptp(d.dp) == 0 or np.ptp(d.ofi) == 0:
                    skipped.append(f"{day} {symbol} half hour {half_hour}")
                    continue
                slope, _, r2 = fit_line(d.ofi.to_numpy(), d.dp.to_numpy())
                row = {"day": day, "symbol": symbol, "half_hour": half_hour, "n": len(d),
                       "slope": slope, "r2_by_hand": r2,
                       "depth": half_hour_depth(d.depth_bid_sum.sum(), d.depth_bid_count.sum(),
                                                d.depth_ask_sum.sum(), d.depth_ask_count.sum())}
                for name, columns in MODELS.items():
                    result = newey_west(d, columns)
                    if result is None:
                        continue
                    row[f"r2_{name}"] = result[0]
                    for column, t in zip(columns, result[1]):
                        row[f"t_{name}_{column}"] = t
                rows.append(row)
    return pd.DataFrame(rows), skipped


def predictions():
    """Reads the 'R2 now' and 'same price' guesses from NOTES.md, in percent."""
    pattern = r"^\| (\w+) \| ([\d.]+) \| ([\d.]+) \| [\d.]+ \|"
    text = (HERE / "NOTES.md").read_text()
    return {m[0]: (float(m[1]), float(m[2])) for m in re.findall(pattern, text, flags=re.M)}


def percent_significant(t):
    t = t.dropna()
    return 100 * (t.abs() > 1.96).mean() if len(t) else np.nan


def summarise(fits, stocks):
    guesses = predictions()
    rows = []
    for stock in stocks:
        symbol = stock["symbol"]
        f = fits[fits.symbol == symbol]
        by_day = 100 * f.groupby("day").r2_ofi.mean()
        ok = f[(f.slope > 0) & (f.depth > 0)]
        lam = depth_exponent(ok.depth.to_numpy(), ok.slope.to_numpy())
        guess = guesses.get(symbol, (np.nan, np.nan))
        rows.append({
            "symbol": symbol, "half_hours": len(f), "r2_ofi": 100 * f.r2_ofi.mean(),
            **{f"r2_{day}": value for day, value in by_day.items()},
            "guess": guess[0],
            "paper": 100 * float(stock["paper_r2"]) if stock["paper_r2"] else np.nan,
            "r2_same_price": 100 * f.r2_same_price.mean(), "guess_same": guess[1],
            "r2_trades": 100 * f.r2_trades.mean(), "r2_both": 100 * f.r2_both.mean(),
            "r2_curved": 100 * f.r2_curved.mean(), "slope": f.slope.mean(),
            "depth": f.depth.mean(), "slope_x_depth": (f.slope * f.depth).mean(), "lambda": lam,
            "t_ofi": f.t_ofi_ofi.mean(), "sig_ofi": percent_significant(f.t_ofi_ofi),
            "sig_same": percent_significant(f.t_same_price_ofi_same_price),
            "sig_trades": percent_significant(f.t_trades_trade_imbalance),
            "sig_trades_with_ofi": percent_significant(f.t_both_trade_imbalance),
            "sig_curve": percent_significant(f.t_curved_ofi_squared)})
    return pd.DataFrame(rows).set_index("symbol")


INK, MUTED, GRID = "#191919", "#666666", "#e6e6e6"
BLUE, ORANGE, AQUA = "#257de0", "#f47230", "#00b894"
plt.rcParams.update({
    "font.size": 10, "text.color": INK, "axes.labelcolor": MUTED, "xtick.color": MUTED,
    "ytick.color": INK, "axes.edgecolor": GRID, "axes.spines.top": False,
    "axes.spines.right": False, "axes.titlesize": 11, "axes.titlelocation": "left",
    "legend.frameon": False, "savefig.dpi": 160, "savefig.bbox": "tight"})


def plot_r2(table):
    t = table.sort_values("r2_ofi")
    fig, ax = plt.subplots(figsize=(7, 3.8))
    y = np.arange(len(t))
    ax.hlines(y, 0, 100, color=GRID, lw=0.8, zorder=1)
    for column, color, marker, label in [
            ("r2_ofi", BLUE, "o", "order flow imbalance"),
            ("r2_same_price", ORANGE, "s", "without price-changing updates"),
            ("r2_trades", AQUA, "^", "trades only")]:
        ax.scatter(t[column], y, color=color, marker=marker, s=55, zorder=3, label=label,
                   edgecolor="white", linewidth=1)
    ax.scatter(t.paper, y, marker="|", s=220, color=INK, zorder=2, label="paper, April 2010")
    ax.set_yticks(y, t.index)
    ax.set_xlim(0, 100)
    ax.spines["left"].set_visible(False)
    ax.tick_params(length=0)
    ax.set_xlabel("average R\u00b2 over half hours (%)")
    ax.set_title("How much of the 10-second price move is explained", pad=42)
    ax.legend(loc="lower left", bbox_to_anchor=(-0.01, 1.0), ncol=2, fontsize=9,
              handletextpad=0.3, columnspacing=1.5)
    fig.savefig(IMAGES / "ofi_r2.png")
    plt.close(fig)


def plot_depth(fits):
    f = fits[(fits.slope > 0) & (fits.depth > 0)]
    fig, ax = plt.subplots(figsize=(7, 4.4))
    line = np.array([f.depth.min() / 1.3, f.depth.max() * 1.3])
    ax.plot(line, 0.5 / line, color=MUTED, lw=1.5, ls="--", zorder=1,
            label="simple model: 1 / (2 \u00d7 depth), nothing fitted")
    ax.scatter(f.depth, f.slope, s=16, color=BLUE, alpha=0.55, linewidth=0, zorder=2,
               label="one stock, one half hour")
    for symbol, g in f.groupby("symbol"):
        ax.annotate(symbol, (np.exp(np.log(g.depth).mean()), np.exp(np.log(g.slope).mean())),
                    xytext=(-36, -24) if symbol == "AMD" else (16, 14), textcoords="offset points", fontsize=9, color=INK,
                    fontweight="bold", zorder=3)
    ax.set_xscale("log")
    ax.set_yscale("log")
    ax.set_xlabel("depth (100 shares)")
    ax.set_ylabel("price impact (ticks per 100 shares)")
    ax.set_title("Price impact against queue depth")
    ax.legend(loc="lower left", fontsize=9)
    fig.savefig(IMAGES / "ofi_impact_depth.png")
    plt.close(fig)


def main():
    days = [d["day"] for d in read_csv("days.csv") if d["role"] == "development"]
    stocks = read_csv("stocks.csv")
    fits, skipped = fit_half_hours(days, [s["symbol"] for s in stocks])
    assert np.allclose(fits.r2_by_hand, fits.r2_ofi), "fit_line and statsmodels disagree"
    assert fits.depth.notna().any(), "half_hour_depth returned no numbers"
    table = summarise(fits, stocks)

    RESULTS.mkdir(parents=True, exist_ok=True)
    IMAGES.mkdir(parents=True, exist_ok=True)
    fits.drop(columns="r2_by_hand").round(6).to_csv(RESULTS / "half_hours.csv", index=False)
    table.round(4).to_csv(RESULTS / "main_regression.csv")
    plot_r2(table)
    plot_depth(fits)

    daily = [f"r2_{day}" for day in days]
    pd.set_option("display.width", 200)
    print("1. SAME-INTERVAL R2 (%), average over half hours")
    print(table[["r2_ofi", *daily, "guess", "paper"]].round(1).to_string(na_rep="-"))
    print("\n2. CIRCULARITY CHECK AND BASELINES, R2 (%)")
    print(table[["r2_same_price", "guess_same", "r2_trades", "r2_both", "r2_curved"]]
          .round(1).to_string(na_rep="-"))
    print("\n3. SHARE OF HALF HOURS WITH |t| > 1.96 (%), Newey-West")
    print(table[["t_ofi", "sig_ofi", "sig_same", "sig_trades", "sig_trades_with_ofi",
                 "sig_curve"]].round(1).to_string(na_rep="-"))
    print("\n4. IMPACT AND DEPTH")
    print(table[["slope", "depth", "slope_x_depth", "lambda"]].round(4).to_string())
    ok = fits[(fits.slope > 0) & (fits.depth > 0)]
    pooled = depth_exponent(ok.depth.to_numpy(), ok.slope.to_numpy())
    print(f"lambda across all stocks and half hours: {pooled:.3f}")
    if {"AAPL", "BAC"} <= set(table.index):
        print(f"AAPL slope / BAC slope: {table.slope['AAPL'] / table.slope['BAC']:.1f}")
    print(f"\naverage of the {len(table)} stocks: R2 {table.r2_ofi.mean():.1f}, "
          f"same price {table.r2_same_price.mean():.1f}, trades {table.r2_trades.mean():.1f}")
    print(f"half hours fitted: {len(fits)}, skipped: {len(skipped)} {skipped or ''}")


if __name__ == "__main__":
    main()
