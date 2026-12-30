"""Milestone 7: judges the six claims on the held-out days. Run it through heldout.sh.

With --rehearse it runs on the development days only and saves nothing.
"""
import sys

import pandas as pd

from heldout_rules import days_for, judge
from main_regression import RESULTS, fit_half_hours, read_csv
from predict import MODELS, SYMBOLS, fit, load, strongest_signals, t_of_skill
from predict_rules import out_of_sample_r2

MAIN = 10  # seconds
TEXT = {1: "OFI explains the same 10 s: average R2 (%) above 50",
        2: "OFI does not predict the next 10 s: R2 (%) below 0.5",
        3: "queue imbalance does: R2 (%) above 0.5, t above 1.96",
        4: "strongest forecasts gain less than half the spread, every stock",
        5: "patient quoting loses after costs (cents per share)",
        6: "taker loses after costs on every stock (cents per share)"}


def predict(fit_days, test_days):
    """Fits every model on fit_days and forecasts test_days."""
    scores, forecasts = [], []
    for symbol in SYMBOLS:
        train = pd.concat([load(day, symbol, MAIN) for day in fit_days])
        for day in test_days:
            test = load(day, symbol, MAIN)
            for name, columns in MODELS.items():
                forecast = fit(train, columns)(test)
                scores.append({"symbol": symbol, "day": day, "model": name,
                               "r2": 100 * out_of_sample_r2(test.next, forecast)})
                forecasts.append(pd.DataFrame({
                    "symbol": symbol, "day": day, "model": name, "start": test.index,
                    "forecast": forecast, "actual": test.next.to_numpy(),
                    "half_spread": test.half_spread.to_numpy()}))
    return pd.DataFrame(scores), pd.concat(forecasts)


def by_model(scores):
    table = scores.pivot_table(index="symbol", columns="model", values="r2", sort=False)
    return table.loc[SYMBOLS, list(MODELS)]


def measure(development, heldout, study_file):
    """All numbers for one set of days: (values for the claims, tables to show)."""
    fits, skipped = fit_half_hours(heldout, SYMBOLS)
    a_scores, a_forecasts = predict(*days_for("A", development, heldout))
    b_scores, b_forecasts = predict(*days_for("B", development, heldout))
    strongest = strongest_signals(a_forecasts, "all three")
    study = pd.read_csv(study_file)
    study = study[study.latency_us == 100]
    costs = study.pivot_table(index="symbol", columns="name", values="after_costs").loc[SYMBOLS]

    per_stock = fits.groupby("symbol", sort=False)
    same = pd.DataFrame({
        "OFI": 100 * per_stock.r2_ofi.mean(), "same_price": 100 * per_stock.r2_same_price.mean(),
        "trades": 100 * per_stock.r2_trades.mean(),
        "flattens_%": 100 * per_stock.t_curved_ofi_squared.apply(lambda t: (t < -1.96).mean()),
        "slope_x_depth": per_stock.apply(lambda f: (f.slope * f.depth).mean(),
                                         include_groups=False)}).loc[SYMBOLS]
    values = {
        "same_interval_r2": same.OFI.mean(), "ofi_r2": by_model(a_scores).OFI.mean(),
        "queue_r2": by_model(a_scores).queue.mean(), "queue_t": t_of_skill(a_forecasts, "queue"),
        "signal_minus_half_spread":
            (strongest.gain_ticks - strongest.half_spread_ticks).to_dict(),
        "patient": costs.patient.mean(), "taker": costs["taker_0.9"].to_dict()}
    t_values = pd.DataFrame({"A": {m: t_of_skill(a_forecasts, m) for m in MODELS},
                             "B": {m: t_of_skill(b_forecasts, m) for m in MODELS}}).T
    by_day = pd.DataFrame({
        "same-interval OFI": 100 * fits.groupby(["day", "symbol"]).r2_ofi.mean().groupby(
            "day").mean(),
        "next OFI (A)": a_scores[a_scores.model == "OFI"].groupby("day").r2.mean(),
        "next queue (A)": a_scores[a_scores.model == "queue"].groupby("day").r2.mean(),
        "patient": study[study.name == "patient"].groupby(study.day.astype(str)).after_costs.mean()})
    tables = {
        "SAME 10 SECONDS, R2 (%)": same,
        "NEXT 10 SECONDS, TEST A: frozen models, R2 (%)": by_model(a_scores),
        "NEXT 10 SECONDS, TEST B: refitted models, R2 (%)": by_model(b_scores),
        "t-statistics of the forecasts": t_values,
        "STRONGEST 10% OF 'ALL THREE' FORECASTS, TEST A": strongest,
        "AFTER COSTS at 100 us (cents per share)": costs,
        "EACH DAY ON ITS OWN": by_day}
    print(f"half hours fitted: {len(fits)}, skipped: {len(skipped)}")
    return values, tables


def main():
    rehearse = sys.argv[1:] == ["--rehearse"]
    roles = read_csv("days.csv")
    development = [d["day"] for d in roles if d["role"] == "development"]
    heldout = [d["day"] for d in roles if d["role"] == "heldout"]
    if rehearse:
        print("REHEARSAL on development days. Not a result: test A is fitted on its own days.")
        values, tables = measure(development, development, RESULTS / "signal_study.csv")
    else:
        values, tables = measure(development, heldout, RESULTS / "heldout_signal_study.csv")

    verdict = judge(values)
    worst = max(values["signal_minus_half_spread"].values())
    shown = {1: f"{values['same_interval_r2']:.1f}", 2: f"{values['ofi_r2']:.2f}",
             3: f"{values['queue_r2']:.2f} (t = {values['queue_t']:.1f})",
             4: f"closest stock: {worst:+.2f} ticks", 5: f"{values['patient']:.2f}",
             6: f"best stock: {max(values['taker'].values()):.2f}"}
    claims = pd.DataFrame([{"claim": n, "holds": "YES" if verdict[n] else "NO",
                            "measured": shown[n], "text": TEXT[n]} for n in TEXT])

    pd.set_option("display.width", 200)
    print("\n=== THE SIX CLAIMS ===")
    for row in claims.itertuples():
        print(f"{row.claim}. {row.holds:3}  {row.measured:27}  {row.text}")
    for title, table in tables.items():
        table = table.copy()
        if set(table.index) == set(SYMBOLS):
            table.loc["average"] = table.mean()
        print(f"\n{title}")
        print(table.round(2).to_string(na_rep="-"))
    if rehearse:
        return
    claims.to_csv(RESULTS / "heldout_claims.csv", index=False)
    stocks = pd.concat({k: v for k, v in tables.items() if set(v.index) == set(SYMBOLS)}, axis=1)
    stocks.columns = [f"{a} | {b}" for a, b in stocks.columns]
    stocks.round(4).to_csv(RESULTS / "heldout_by_stock.csv")
    tables["EACH DAY ON ITS OWN"].round(4).to_csv(RESULTS / "heldout_by_day.csv")
    print("\nsaved to results/ofi/heldout_*.csv")


if __name__ == "__main__":
    main()
