"""Milestone 4: does the same-interval result survive other choices?

Runs experiments A to E from NOTES.md on the development days.
Run: ~/ofi-venv/bin/python research/ofi/robustness.py
"""
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
import statsmodels.api as sm

from main_regression import (BLUE, FEATURES, GRID, IMAGES, INK, MUTED, RESULTS, load, read_csv)
from robust_rules import ADD_UP, drop_largest, join_intervals
from rules import depth_exponent, fit_line, half_hour_depth

LENGTHS = [1, 5, 10, 30, 60, 120]
DAYS = [d["day"] for d in read_csv("days.csv") if d["role"] == "development"]
SYMBOLS = [s["symbol"] for s in read_csv("stocks.csv")]
FED_DAY, FED_HALF_HOUR = "20191030", 9  # half hour 9 starts at 14:00


def clock(half_hour):
    minutes = 570 + 30 * half_hour
    return f"{minutes // 60:02d}:{minutes % 60:02d}"


def prepare(d):
    d = d.copy()
    d["dp"] = d.mid_end - d.mid_start
    d["ofi"] = d.ofi / 100.0
    d["ofi_squared"] = d.ofi * d.ofi.abs()
    d["half_hour"] = (d.start - 34200) // 1800
    return d[d.bad == 0]


def usable(d):
    return len(d) >= 20 and np.ptp(d.dp) > 0 and np.ptp(d.ofi) > 0


def t_values(d, columns):
    lags = int(4 * (len(d) / 100) ** (2 / 9))
    scaled = d[columns] / d[columns].std()
    fit = sm.OLS(d.dp, sm.add_constant(scaled)).fit(cov_type="HAC", cov_kwds={"maxlags": lags})
    return fit.tvalues[columns]


def adjusted_r2(d):
    n = len(d)
    return 1 - (1 - fit_line(d.ofi.to_numpy(), d.dp.to_numpy())[2]) * (n - 1) / (n - 2)


def show(title, table, digits=1):
    print(f"\n{title}")
    print(table.round(digits).to_string(na_rep="-"))


def interval_lengths():
    rows = []
    for symbol in SYMBOLS:
        raw = {day: pd.read_csv(f"{FEATURES}_1s/{day}_{symbol}.csv") for day in DAYS}
        for day in DAYS:  # joined 1-second rows must equal the 10-second files exactly
            ten = pd.read_csv(FEATURES / f"{day}_{symbol}.csv")
            joined = join_intervals(raw[day], 10)
            for column in [*ADD_UP, "start", "mid_start", "mid_end", "bad"]:
                assert (joined[column] == ten[column]).all(), f"{day} {symbol} {column} differs"
        for seconds in LENGTHS:
            d = pd.concat([prepare(join_intervals(raw[day], seconds)).assign(day=day)
                           for day in DAYS])
            # As in the paper, long intervals pool the days to have enough points.
            keys = ["day", "half_hour"] if seconds <= 10 else ["half_hour"]
            for _, g in d.groupby(keys):
                if usable(g):
                    rows.append({"symbol": symbol, "seconds": seconds, "r2": 100 * adjusted_r2(g),
                                 "significant": 100 * (abs(t_values(g, ["ofi"]).iloc[0]) > 1.96),
                                 "unmoved": 100 * (g.dp == 0).mean()})
    f = pd.DataFrame(rows)
    table = f.pivot_table(index="symbol", columns="seconds", values="r2", sort=False)
    table.loc["average"] = table.mean()
    show("A. INTERVAL LENGTH: adjusted R2 (%) by seconds", table)
    show("   averages over all stocks (%)", f.groupby("seconds")[["significant", "unmoved"]].mean())
    table.round(2).to_csv(RESULTS / "robust_interval.csv")
    return table


def half_hour_fits():
    rows = []
    for day in DAYS:
        for symbol in SYMBOLS:
            for half_hour, g in load(day, symbol).groupby("half_hour"):
                if not usable(g):
                    continue
                slope, _, r2 = fit_line(g.ofi.to_numpy(), g.dp.to_numpy())
                rows.append({"day": day, "symbol": symbol, "half_hour": half_hour,
                             "r2": 100 * r2, "slope": slope, "move_size": g.dp.std(),
                             "depth": half_hour_depth(g.depth_bid_sum.sum(),
                                                      g.depth_bid_count.sum(),
                                                      g.depth_ask_sum.sum(),
                                                      g.depth_ask_count.sum()),
                             "average_queue": g.queue_sum.sum() / g.updates.sum() / 200})
    return pd.DataFrame(rows)


def time_of_day(f):
    f = f.copy()
    for column in ["slope", "depth", "move_size"]:  # each stock relative to its own average
        f[column] = f[column] / f.groupby("symbol")[column].transform("mean")
    table = f.groupby("half_hour")[["r2", "slope", "depth", "move_size"]].mean()
    table["r2_worst"] = f.groupby("half_hour").r2.min()
    table.index = [clock(h) for h in table.index]
    show("B. TIME OF DAY: slope, depth and move size are relative to each stock's average",
         table, 2)
    print(f"   impact, first half hour / last: {table.slope.iloc[0] / table.slope.iloc[-1]:.1f}")
    table.round(4).to_csv(RESULTS / "robust_time.csv")


def fed_afternoon(f):
    part = np.where(f.half_hour >= FED_HALF_HOUR, "after 14:00", "before 14:00")
    day = np.where(f.day == FED_DAY, "Fed day", "control")
    table = f.pivot_table(index="symbol", columns=[day, part], values="r2", sort=False)
    table[("change", "Fed - control")] = (
        (table[("Fed day", "after 14:00")] - table[("Fed day", "before 14:00")])
        - (table[("control", "after 14:00")] - table[("control", "before 14:00")]))
    table.loc["average"] = table.mean()
    show("C. FED AFTERNOON: R2 (%)", table)
    table.round(2).to_csv(RESULTS / "robust_fed.csv")


def depth_definitions(f):
    rows = []
    for symbol, g in f[f.slope > 0].groupby("symbol", sort=False):
        row = {"symbol": symbol}
        for name in ["depth", "average_queue"]:
            ok = g[g[name] > 0]
            row[f"lambda_{name}"] = depth_exponent(ok[name].to_numpy(), ok.slope.to_numpy())
            row[f"slope_x_{name}"] = (ok.slope * ok[name]).median()
        rows.append(row)
    table = pd.DataFrame(rows).set_index("symbol")
    show("D. DEPTH DEFINITION: queue at price changes against the plain average queue", table, 2)
    table.round(4).to_csv(RESULTS / "robust_depth.csv")


def giant_imbalances():
    rows = []
    for symbol in SYMBOLS:
        row = {"symbol": symbol}
        for fraction in [0, 0.01, 0.05]:
            lines, curves, flat = [], [], []
            for day in DAYS:
                for _, g in load(day, symbol).groupby("half_hour"):
                    if fraction:
                        g = drop_largest(g, fraction)
                    if not usable(g):
                        continue
                    fit = sm.OLS(g.dp, sm.add_constant(g[["ofi", "ofi_squared"]])).fit()
                    lines.append(100 * fit_line(g.ofi.to_numpy(), g.dp.to_numpy())[2])
                    curves.append(100 * fit.rsquared)
                    flat.append(100 * (t_values(g, ["ofi", "ofi_squared"]).iloc[1] < -1.96))
            label = "all" if fraction == 0 else f"-{100 * fraction:.0f}%"
            row[("line R2", label)] = np.mean(lines)
            row[("curve R2", label)] = np.mean(curves)
            row[("flattens %", label)] = np.mean(flat)
        rows.append(row)
    table = pd.DataFrame(rows).set_index("symbol")
    table.columns = pd.MultiIndex.from_tuples(table.columns)
    table = table[["line R2", "curve R2", "flattens %"]]
    table.loc["average"] = table.mean()
    show("E. GIANT IMBALANCES: all rows, then without the largest 1% and 5% of |OFI|", table)
    table.round(2).to_csv(RESULTS / "robust_giants.csv")


def plot_interval(table):
    fig, ax = plt.subplots(figsize=(7, 3.8))
    x = np.arange(len(table.columns))
    for symbol in SYMBOLS:
        ax.plot(x, table.loc[symbol], color="#b5b5b5", lw=1.2, zorder=1)
    ends = table.loc[SYMBOLS].iloc[:, -1].sort_values()
    at = ends.to_numpy(copy=True)
    for i in range(1, len(at)):  # keep the names from overlapping
        at[i] = max(at[i], at[i - 1] + 4.5)
    for symbol, y in zip(ends.index, at):
        ax.annotate(symbol, (x[-1] + 0.12, y), va="center", fontsize=9, color=MUTED)
    ax.plot(x, table.loc["average"], color=BLUE, lw=2.5, marker="o", ms=7, zorder=3,
            markeredgecolor="white", label="average of the seven stocks")
    ax.set_xticks(x, [f"{s} s" for s in table.columns])
    ax.set_ylim(0, 100)
    ax.set_xlim(-0.2, x[-1] + 0.8)
    ax.grid(axis="y", color=GRID, lw=0.8)
    ax.set_axisbelow(True)
    ax.set_xlabel("interval length")
    ax.set_ylabel("adjusted R\u00b2 (%)")
    ax.set_title("Fit of price moves on order flow, by interval length")
    ax.legend(loc="lower left", fontsize=9)
    fig.savefig(IMAGES / "ofi_interval.png")
    plt.close(fig)


def plot_shape():
    """Average price move against the move that the simple model expects."""
    fig, axes = plt.subplots(2, 4, figsize=(10, 5.2))
    for ax, symbol in zip(axes.flat, SYMBOLS):
        parts = []
        for day in DAYS:
            for _, g in load(day, symbol).groupby("half_hour"):
                depth = half_hour_depth(g.depth_bid_sum.sum(), g.depth_bid_count.sum(),
                                        g.depth_ask_sum.sum(), g.depth_ask_count.sum())
                parts.append(pd.DataFrame({"expected": g.ofi / (2 * depth), "dp": g.dp}))
        d = pd.concat(parts).dropna()
        bins = d.groupby(pd.qcut(d.expected, 25, duplicates="drop"), observed=True).mean()
        limit = 1.08 * bins.expected.abs().max()
        ax.plot([-limit, limit], [-limit, limit], color=MUTED, lw=1.2, ls="--", zorder=1)
        ax.scatter(bins.expected, bins.dp, s=22, color=BLUE, edgecolor="white", lw=0.6, zorder=2)
        ax.axhline(0, color=GRID, lw=0.8, zorder=0)
        ax.axvline(0, color=GRID, lw=0.8, zorder=0)
        ax.set_title(symbol, fontsize=10, color=INK)
        ax.tick_params(labelsize=8, colors=MUTED)
    note = axes.flat[-1]
    note.axis("off")
    note.text(0, 0.95, "Each dot: average of 1/25 of the\n10-second intervals.\n\n"
              "Dashed: the simple model,\nOFI / (2 \u00d7 depth).\n\nDots flatter than the line at the"
              "\nends: large imbalances move\nprices less than it says.",
              va="top", fontsize=9, color=INK, transform=note.transAxes)
    fig.supxlabel("price move expected by the simple model (ticks)", fontsize=10, color=MUTED)
    fig.supylabel("average actual move (ticks)", fontsize=10, color=MUTED)
    fig.tight_layout()
    fig.savefig(IMAGES / "ofi_shape.png")
    plt.close(fig)


def main():
    pd.set_option("display.width", 200)
    plot_interval(interval_lengths())
    fits = half_hour_fits()
    time_of_day(fits)
    fed_afternoon(fits)
    depth_definitions(fits)
    giant_imbalances()
    plot_shape()


if __name__ == "__main__":
    main()
