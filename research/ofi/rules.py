"""The research rules for Milestone 3. This is the only file with TODOs."""
import numpy as np


def fit_line(x, y):
    """Least-squares line y = intercept + slope * x. Returns (slope, intercept, r2)."""
    # TODO 1. x and y are numpy arrays. Useful: x.mean(), (x ** 2).sum()
    dx = x - x.mean()
    dy = y - y.mean()
    slope = (dx * dy).sum() / (dx * dx).sum()
    intercept = y.mean() - slope * x.mean()
    errors = y - (intercept + slope * x)
    r2 = 1 - (errors ** 2).sum() / (dy ** 2).sum()
    return slope, intercept, r2


def half_hour_depth(bid_sum, bid_count, ask_sum, ask_count):
    """Average queue next to a price change, in units of 100 shares."""
    # TODO 2. Average each side, then average the two sides, then convert from
    #   shares to units of 100 shares. If either count is 0, return np.nan.
    if bid_count == 0 or ask_count == 0 : return np.nan
    bid_avg = bid_sum / bid_count 
    ask_avg = ask_sum / ask_count
    return (bid_avg + ask_avg)/200
    


def depth_exponent(depth, slope):
    """lambda in: slope = c / depth ** lambda, from arrays of depths and slopes."""
    # TODO 3. Taking logs turns the curve into a line:
    #   log(slope) = log(c) - lambda * log(depth)
    #   So fit a line with fit_line on np.log(...) of both and return lambda.
    exp, intercept, r2 = fit_line(np.log(depth), np.log(slope))
    return -exp;
