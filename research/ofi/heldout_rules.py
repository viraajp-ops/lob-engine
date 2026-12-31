"""The research rules for the held-out test."""


def days_for(test, development, heldout):
    """Which days a model is fitted on and which it is tested on: (fit days, test days)."""
    if test == "A":
        return development, heldout      # learn from 2019, test on 2025
    return heldout[:1], heldout[1:]      # learn from 8 December, test on 9 December


def judge(measured):
    """True or False for each of the six claims. `measured` is a dict of numbers."""
    return {
        1: measured["same_interval_r2"] > 50,
        2: measured["ofi_r2"] < 0.5,
        3: measured["queue_r2"] > 0.5 and measured["queue_t"] > 1.96,
        4: all(x < 0 for x in measured["signal_minus_half_spread"].values()),
        5: measured["patient"] < 0,
        6: all(x < 0 for x in measured["taker"].values()),
    }
