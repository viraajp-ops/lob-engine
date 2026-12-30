"""Milestone 6: summarises results/ofi/signal_study.csv. Run signal_study.sh first."""
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd

from main_regression import AQUA, BLUE, GRID, IMAGES, MUTED, ORANGE, RESULTS

ORDER = ["join_best", "filter_0.5", "patient", "taker_0.9"]


def show(title, table, digits=2):
    print(f"\n{title}")
    print(table.round(digits).to_string())


def main():
    pd.set_option("display.width", 200)
    d = pd.read_csv(RESULTS / "signal_study.csv")
    symbols = list(dict.fromkeys(d.symbol))
    main_runs = d[d.latency_us == 100]

    def by_stock(column):
        t = main_runs.pivot_table(index="symbol", columns="name", values=column)
        t = t.loc[symbols, ORDER]
        t.loc["average"] = t.mean()
        return t

    show("1. AFTER COSTS, cents per share, 100 us latency. Main test: average of patient",
         by_stock("after_costs"))
    wins = main_runs.groupby("name").after_costs.agg(lambda s: f"{(s > 0).sum()} of {len(s)}")
    print("   stock-days above zero:", ", ".join(f"{n} {wins[n]}" for n in ORDER))

    passive = main_runs[main_runs.name != "taker_0.9"]
    t = passive.groupby("name")[["at_fill", "s1", "s10", "after_costs"]].mean().loc[ORDER[:3]]
    shares = passive.groupby("name").shares.sum()
    t["shares_vs_join_%"] = 100 * shares / shares["join_best"]
    t["net_dollars"] = passive.groupby("name").net.sum()
    show("2. PASSIVE: value of a share at the fill, 1 s and 10 s later (cents)", t)

    taker = main_runs[main_runs.name == "taker_0.9"].groupby("symbol")
    t = pd.DataFrame({"trades": taker.shares.sum() // 100, "midpoint_gain": taker.s10.mean(),
                      "after_costs": taker.after_costs.mean()}).loc[symbols]
    t["cost"] = t.midpoint_gain - t.after_costs
    show("3. TAKER: what the price did for us in 10 s, and what trading cost (cents)", t)

    t = d.pivot_table(index="latency_us", columns="name", values="after_costs")[ORDER]
    show("4. LATENCY in microseconds: average after costs (cents per share)", t)

    fig, ax = plt.subplots(figsize=(7, 3.8))
    t = by_stock("after_costs").drop(index="average").iloc[::-1]
    y = np.arange(len(t))
    ax.hlines(y, *(-1.05 * t[ORDER[:3]].abs().max().max(), 1.05 * t[ORDER[:3]].abs().max().max()),
              color=GRID, lw=0.8, zorder=0)
    ax.axvline(0, color=MUTED, lw=1, zorder=1)
    for name, color, marker, label in [
            ("join_best", AQUA, "^", "always quote"), ("filter_0.5", ORANGE, "s", "simple filter"),
            ("patient", BLUE, "o", "patient filter")]:
        ax.scatter(t[name], y, color=color, marker=marker, s=55, edgecolor="white", linewidth=1,
                   zorder=3, label=label)
    ax.set_yticks(y, t.index)
    ax.spines["left"].set_visible(False)
    ax.tick_params(length=0)
    ax.set_xlabel("value 10 s after the fill plus rebate (cents per share)")
    ax.set_title("What a passive fill is worth after costs", pad=30)
    ax.legend(loc="lower left", bbox_to_anchor=(-0.01, 1.0), ncol=3, fontsize=9)
    fig.savefig(IMAGES / "ofi_passive.png")
    plt.close(fig)


if __name__ == "__main__":
    main()
