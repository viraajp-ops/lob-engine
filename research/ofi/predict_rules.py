import numpy as np


def next_move(dp):
    """For each interval, the price move of the interval after it."""
    return dp.shift(-1)


def past_queue(queue_sum, updates, rows):
    """Average queue per side over the last `rows` intervals, this one included."""
    total_queue = queue_sum.rolling(rows, min_periods=1).sum()
    total_updates = updates.rolling(rows, min_periods=1).sum()
    return total_queue / total_updates / 2


def out_of_sample_r2(actual, forecast):
    """Share of the squared price moves explained, against always forecasting 0."""
    return 1 - (((actual-forecast)**2).sum())/((actual**2).sum())
