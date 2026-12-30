"""Sanity checks on the feature files. Shows no link between order flow and price."""
import os
import pathlib

import pandas as pd

folder = pathlib.Path(os.environ.get("OFI_FEATURES", pathlib.Path.home() / "itch/features"))
files = sorted(folder.glob("*.csv"))
if not files:
    raise SystemExit(f"no CSV files in {folder}")
rows = []
for file in files:
    d = pd.read_csv(file)
    assert len(d) == 2340, f"{file.name}: {len(d)} rows, expected 2340"
    assert (d.mid_start.iloc[1:].values == d.mid_end.iloc[:-1].values).all(), file.name
    assert (d.trade_imbalance.abs() <= d.volume).all(), file.name
    good = d[d.bad == 0]
    bid = good.depth_bid_sum.sum() / max(good.depth_bid_count.sum(), 1)
    ask = good.depth_ask_sum.sum() / max(good.depth_ask_count.sum(), 1)
    rows.append({
        "day": d.day[0], "symbol": d.symbol[0], "bad_rows": int(d.bad.sum()),
        "price": round(good.mid_end.mean() / 100, 2),
        "spread_ticks": round(good.spread_end.mean(), 2),
        "depth_shares": round((bid + ask) / 2),
        "avg_queue": round(good.queue_sum.sum() / max(2 * good.updates.sum(), 1)),
        "updates": int(good.updates.sum()),
        "unmoved_%": round(100 * (good.mid_start == good.mid_end).mean(), 1),
    })
print(pd.DataFrame(rows).to_string(index=False))
