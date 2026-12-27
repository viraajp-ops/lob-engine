#!/usr/bin/env python3
"""Draws the report's charts from results/study.csv.

Usage: python3 bench/plot_study.py results/study.csv docs/images
"""
import csv
import sys
from datetime import datetime
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

INK, MUTED, GRID = "#191919", "#666666", "#e6e6e6"
BLUE, ORANGE, AQUA = "#257de0", "#f47230", "#00b894"
SYMBOLS = ["AAPL", "INTC", "MSFT"]
HORIZONS = [("at_fill", "at fill"), ("ms10", "10 ms"), ("ms100", "100 ms"),
            ("s1", "1 s"), ("s10", "10 s"), ("s60", "60 s")]

plt.rcParams.update({
    "font.size": 10, "text.color": INK, "axes.labelcolor": MUTED,
    "xtick.color": MUTED, "ytick.color": MUTED, "axes.edgecolor": GRID,
    "axes.spines.top": False, "axes.spines.right": False, "axes.spines.left": False,
    "axes.titlesize": 10, "axes.titlelocation": "left", "legend.frameon": False,
})


def load(path):
    with open(path, newline="") as file:
        rows = {(r["day"], r["symbol"], r["experiment"]): r for r in csv.DictReader(file)}
    days = list(dict.fromkeys(day for day, _, _ in rows))  # in file order: tuning day first
    return rows, days


def panel_title(day, index):
    date = datetime.strptime(day, "%Y%m%d").strftime("%d %b %Y").lstrip("0")
    return f"{date} ({'used for tuning' if index == 0 else 'unseen'})"


def finish(fig, title, subtitle, path):
    fig.text(0.012, 0.975, title, fontsize=13, fontweight="bold", va="top")
    fig.text(0.012, 0.905, subtitle, color=MUTED, va="top")
    fig.savefig(path, dpi=160, facecolor="white")
    plt.close(fig)
    print("wrote", path)


def markout_chart(rows, days, out):
    fig, axes = plt.subplots(1, len(days), figsize=(9, 4.4), sharey=True, squeeze=False)
    for i, (ax, day) in enumerate(zip(axes[0], days)):
        for symbol, color in zip(SYMBOLS, (BLUE, ORANGE, AQUA)):
            row = rows[day, symbol, "base"]
            ax.plot([label for _, label in HORIZONS], [float(row[key]) for key, _ in HORIZONS],
                    color=color, lw=2, marker="o", ms=7, mec="white", mew=1.5, label=symbol)
        ax.axhline(0, color=MUTED, lw=1)
        ax.grid(axis="y", color=GRID, lw=0.8)
        ax.set_axisbelow(True)
        ax.tick_params(length=0)
        ax.set_title(panel_title(day, i))
    axes[0][0].set_ylabel("cents per share")
    fig.subplots_adjust(left=0.075, right=0.985, top=0.75, bottom=0.16, wspace=0.07)
    handles, labels = axes[0][0].get_legend_handles_labels()
    fig.legend(handles, labels, loc="lower center", ncol=3)
    finish(fig, "Fills look profitable at first, but lose money within a second",
           "Average value of a filled share, measured against the midpoint after each delay", out)


def queue_chart(rows, days, out):
    fig, axes = plt.subplots(1, len(days), figsize=(9, 3.7), sharex=True, sharey=True,
                             squeeze=False)
    for i, (ax, day) in enumerate(zip(axes[0], days)):
        for y, symbol in enumerate(reversed(SYMBOLS)):
            real = float(rows[day, symbol, "base"]["s1"])
            first = float(rows[day, symbol, "always_first"]["s1"])
            ax.plot([real, first], [y, y], color="#c8c8c8", lw=2, zorder=1)
            for value, color, label in ((real, BLUE, "Realistic queue"),
                                        (first, ORANGE, "Always first (naive)")):
                ax.scatter(value, y, s=80, color=color, edgecolor="white", lw=1.5, zorder=2,
                           label=label if y == 0 else None)
                ax.annotate(f"{value:.2f}".replace("-", "\u2212"), (value, y), (0, 9),
                            textcoords="offset points", ha="center", color=INK, fontsize=9)
        ax.set_yticks(range(3), list(reversed(SYMBOLS)))
        ax.set_ylim(-0.5, 2.6)
        ax.set_xlim(-1.0, 0.0)
        ax.grid(axis="x", color=GRID, lw=0.8)
        ax.set_axisbelow(True)
        ax.tick_params(length=0)
        ax.set_title(panel_title(day, i))
        ax.set_xlabel("cents per share, 1 second after the fill")
    fig.subplots_adjust(left=0.07, right=0.985, top=0.71, bottom=0.27, wspace=0.13)
    handles, labels = axes[0][0].get_legend_handles_labels()
    fig.legend(handles, labels, loc="lower center", ncol=2)
    finish(fig, "Ignoring the queue makes every share look better than it is",
           "Same strategy, with and without waiting behind the orders already there", out)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    rows, days = load(sys.argv[1])
    folder = Path(sys.argv[2])
    folder.mkdir(parents=True, exist_ok=True)
    markout_chart(rows, days, folder / "markouts.png")
    queue_chart(rows, days, folder / "queue_position.png")


if __name__ == "__main__":
    main()
