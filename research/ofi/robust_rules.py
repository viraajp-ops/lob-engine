"""The research rules for Milestone 4. This is the only file with TODOs."""

# How each column behaves when short intervals are joined into a longer one.
ADD_UP = ["ofi", "ofi_same_price", "trade_imbalance", "volume", "updates", "queue_sum",
          "depth_bid_sum", "depth_bid_count", "depth_ask_sum", "depth_ask_count"]


def join_intervals(d, seconds):
    """Turns 1-second rows into rows of `seconds` seconds. d is sorted by start."""
   
    how = {column: "sum" for column in ADD_UP}
    how["mid_start"] = "first"
    how["mid_end"] = "last"
    how["bad"] = "max"
    group = 34200 + (d.start - 34200) // seconds * seconds
    return d.groupby(group).agg(how).reset_index()


def drop_largest(d, fraction):
    """Removes the given fraction of rows with the largest |ofi|, for example 0.01."""
    size = d.ofi.abs()
    return d[size <= size.quantile(1 - fraction)]
