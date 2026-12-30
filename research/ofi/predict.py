"""Milestone 5: does order flow in one interval predict the price move in the next?

Fits on one development day and tests on the other, then swaps.
Run: ~/ofi-venv/bin/python research/ofi/predict.py
"""
import re

import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
import statsmodels.api as sm

from main_regression import (AQUA, BLUE, FEATURES, GRID, HERE, IMAGES, INK, MUTED, ORANGE,
                             RESULTS, read_csv)
from predict_rules import next_move, out_of_sample_r2, past_queue
from robust_rules import join_intervals

LENGTHS = [1, 5, 10, 30, 60]
MAIN = 10
DAYS = [d["day"] for d in read_csv("days.csv") if d["role"] == "development"]
SYMBOLS = [s["symbol"] for s in read_csv("stocks.csv")]
MODELS = {"last move": ["move"], "OFI": ["ofi"], "queue": ["queue"],
          "all three": ["move", "ofi", "queue"]}


def load(day, symbol, seconds):
    raw = pd.read_csv(f"{FEATURES}_1s/{day}_{symbol}.csv")
    d = join_intervals(raw, seconds)
    last = raw.iloc[seconds - 1::seconds].reset_index(drop=True)
    bid, ask = last.bid_qty_end, last.ask_qty_end
    dp = d.mid_end - d.mid_start
    out = pd.DataFrame({
        "start": d.start, "move": dp,
        "ofi": d.ofi / past_queue(d.queue_sum, d.updates, 1800 // seconds),
        "queue": (bid - ask) / (bid + ask).where(bid + ask > 0),
        "half_spread": last.spread_end / 2, "next": next_move(dp)})
    good = (d.bad == 0) & (d.bad.shift(-1) == 0)
    return out[good].replace([np.inf, -np.inf], np.nan).dropna().set_index("start")


def fit(train, columns):
    """Returns a function that forecasts the next move. It sees the training day only."""
    limit = train[columns].abs().quantile(0.99)
    x = train[columns].clip(-limit, limit, axis=1)
    weights = np.linalg.lstsq(x.to_numpy(), train.next.to_numpy(), rcond=None)[0]
    return lambda d: d[columns].clip(-limit, limit, axis=1).to_numpy() @ weights


def run(seconds):
    """All forecasts for one interval length, plus their skill per stock and day."""
    scores, forecasts = [], []
    for symbol in SYMBOLS:
        data = {day: load(day, symbol, seconds) for day in DAYS}
        for train_day, test_day in [DAYS, DAYS[::-1]]:
            train, test = data[train_day], data[test_day]
            for name, columns in MODELS.items():
                model = fit(train, columns)
                forecast = model(test)
                scores.append({"symbol": symbol, "day": test_day, "model": name,
                               "in_sample": 100 * out_of_sample_r2(train.next, model(train)),
                               "r2": 100 * out_of_sample_r2(test.next, forecast)})
                forecasts.append(pd.DataFrame({
                    "symbol": symbol, "day": test_day, "model": name, "start": test.index,
                    "forecast": forecast, "actual": test.next.to_numpy(),
                    "half_spread": test.half_spread.to_numpy()}))
            # Control: the right day's price moves with the wrong day's inputs.
            wrong = train.reindex(test.index).dropna()
            control = fit(train, ["ofi"])(wrong)
            scores.append({"symbol": symbol, "day": test_day, "model": "control",
                           "in_sample": np.nan,
                           "r2": 100 * out_of_sample_r2(test.next.loc[wrong.index], control)})
    return pd.DataFrame(scores), pd.concat(forecasts)


def t_of_skill(forecasts, model):
    """t-statistic of the average skill over stocks. Above 1.96 is unlikely to be luck.

    Skill is averaged over the stocks at each moment first, because stocks move together
    and seven of them are not seven independent pieces of evidence.
    """
    f = forecasts[forecasts.model == model].copy()
    f["skill"] = f.actual ** 2 - (f.actual - f.forecast) ** 2
    f["skill"] /= (f.actual ** 2).groupby([f.symbol, f.day]).transform("mean")
    skill = f.groupby(["day", "start"]).skill.mean().to_numpy()
    lags = int(4 * (len(skill) / 100) ** (2 / 9))
    result = sm.OLS(skill, np.ones(len(skill))).fit(cov_type="HAC", cov_kwds={"maxlags": lags})
    return result.tvalues[0]


def strongest_signals(forecasts, model):
    """What the 10% largest forecasts were worth, against the cost of crossing the spread."""
    rows = []
    for symbol in SYMBOLS:
        f = forecasts[(forecasts.model == model) & (forecasts.symbol == symbol)]
        cut = f.groupby("day").forecast.transform(lambda s: s.abs().quantile(0.9))
        top = f[f.forecast.abs() >= cut]
        gain = np.sign(top.forecast) * top.actual
        moved = top[top.actual != 0]
        rows.append({"symbol": symbol, "right_direction_%":
                     100 * (np.sign(moved.forecast) == np.sign(moved.actual)).mean(),
                     "gain_ticks": gain.mean(), "half_spread_ticks": top.half_spread.mean()})
    return pd.DataFrame(rows).set_index("symbol")


def guesses():
    pattern = r"^\| (\w+) \| [\d.]+ \| [\d.]+ \| ([\d.]+) \|"
    return {k: float(v) for k, v in
            re.findall(pattern, (HERE / "NOTES.md").read_text(), flags=re.M)}


def show(title, table, digits=2):
    print(f"\n{title}")
    print(table.round(digits).to_string(na_rep="-"))


def plot(table):
    fig, ax = plt.subplots(figsize=(7, 3.8))
    x = np.arange(len(table))
    ax.axhline(0, color=MUTED, lw=1)
    for name, color, marker in [("OFI", BLUE, "o"), ("queue", ORANGE, "s"),
                                ("last move", AQUA, "^")]:
        ax.plot(x, table[name], color=color, lw=2, marker=marker, ms=7, markeredgecolor="white",
                label={"queue": "queue imbalance"}.get(name, name))
    ax.plot(x, table["all three"], color=INK, lw=2, ls="--", label="all three together")
    ax.set_xticks(x, [f"{s} s" for s in table.index])
    ax.grid(axis="y", color=GRID, lw=0.8)
    ax.set_axisbelow(True)
    ax.set_xlabel("length of the past and of the next interval")
    ax.set_ylabel("out-of-sample R\u00b2 (%)")
    ax.set_title("Predicting the next price move, average of seven stocks", pad=30)
    ax.legend(loc="lower left", bbox_to_anchor=(-0.01, 1.0), ncol=4, fontsize=9,
              columnspacing=1.2, handletextpad=0.5)
    fig.savefig(IMAGES / "ofi_predict.png")
    plt.close(fig)


def main():
    pd.set_option("display.width", 200)
    by_length, t_values, everything = {}, {}, []
    for seconds in LENGTHS:
        scores, forecasts = run(seconds)
        everything.append(scores.assign(seconds=seconds))
        by_length[seconds] = scores.groupby("model").r2.mean()
        t_values[seconds] = {name: t_of_skill(forecasts, name) for name in MODELS}
        if seconds != MAIN:
            continue
        table = scores.pivot_table(index="symbol", columns="model", values="r2", sort=False)
        ofi = scores[scores.model == "OFI"].pivot(index="symbol", columns="day", values="r2")
        table = table[[*MODELS, "control"]].join(ofi.rename(columns=lambda c: f"OFI {c}"))
        table["guess"] = pd.Series(guesses())
        table.loc["average"] = table.mean()
        show("1. NEXT 10 SECONDS: out-of-sample R2 (%). Main test: average of OFI", table)
        both = scores[scores.model != "control"].groupby("model", sort=False)
        show("   same models on the day they were fitted to, against the other day",
             both[["in_sample", "r2"]].mean())
        for name in ["OFI", "all three"]:
            show(f"2. NEXT 10 SECONDS: the 10% strongest forecasts of '{name}'",
                 strongest_signals(forecasts, name))
    lengths = pd.DataFrame(by_length).T[[*MODELS, "control"]]
    show("3. BY LENGTH: average out-of-sample R2 (%)", lengths)
    show("   t-statistics, allowing for stocks that move together", pd.DataFrame(t_values).T, 1)
    pd.concat(everything).round(4).to_csv(RESULTS / "predict.csv", index=False)
    plot(lengths)


if __name__ == "__main__":
    main()
