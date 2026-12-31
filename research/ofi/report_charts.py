"""Draws the report's charts from the saved results. Needs no market data.

Run: ~/ofi-venv/bin/python research/ofi/report_charts.py
"""
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd

from main_regression import BLUE, GRID, IMAGES, INK, MUTED, RESULTS, plot_depth


def plot_heldout():
    old = pd.read_csv(RESULTS / "main_regression.csv", index_col="symbol")
    new = pd.read_csv(RESULTS / "heldout_by_stock.csv", index_col="symbol")
    predict = pd.read_csv(RESULTS / "predict.csv")
    queue = predict[(predict.seconds == 10) & (predict.model == "queue")]
    panels = [
        ("Same 10 seconds: order flow imbalance", old.r2_ofi,
         new["SAME 10 SECONDS, R2 (%) | OFI"], (0, 100)),
        ("Next 10 seconds: queue imbalance", queue.groupby("symbol").r2.mean(),
         new["NEXT 10 SECONDS, TEST A: frozen models, R2 (%) | queue"], (-0.4, 6.6))]
    order = panels[0][2].sort_values().index
    fig, axes = plt.subplots(1, 2, figsize=(9.5, 3.6), sharey=True)
    y = np.arange(len(order))
    for ax, (title, before, after, limits) in zip(axes, panels):
        before, after = before[order], after[order]
        ax.hlines(y, before, after, color="#b5b5b5", lw=2, zorder=1)
        ax.scatter(before, y, s=55, facecolor="white", edgecolor=MUTED, linewidth=1.5, zorder=2,
                   label="2019, development days")
        ax.scatter(after, y, s=60, color=BLUE, edgecolor="white", linewidth=1, zorder=3,
                   label="2025, held-out days")
        ax.set_title(title)
        ax.set_xlim(*limits)
        ax.set_xlabel("average R\u00b2 (%)")
        ax.grid(axis="x", color=GRID, lw=0.8)
        ax.set_axisbelow(True)
        ax.spines["left"].set_visible(False)
        ax.tick_params(length=0)
    axes[0].set_yticks(y, order, color=INK)
    handles, labels = axes[0].get_legend_handles_labels()
    fig.legend(handles, labels, loc="upper left", bbox_to_anchor=(0.06, 1.07), ncol=2, fontsize=9)
    fig.tight_layout()
    fig.savefig(IMAGES / "ofi_heldout.png")
    plt.close(fig)


if __name__ == "__main__":
    plot_heldout()
    plot_depth(pd.read_csv(RESULTS / "half_hours.csv"))
