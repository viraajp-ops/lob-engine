"""Tests for robust_rules.py. Run: ~/ofi-venv/bin/python research/ofi/test_robust_rules.py"""
import unittest

import pandas as pd

from robust_rules import ADD_UP, drop_largest, join_intervals


def seconds_of_data():
    d = pd.DataFrame({"start": [34200, 34201, 34202, 34203],
                      "mid_start": [100.0, 101.0, 100.5, 103.0],
                      "mid_end": [101.0, 100.5, 103.0, 102.0], "bad": [0, 0, 1, 0]})
    for column in ADD_UP:
        d[column] = [1, -2, 5, 10]
    return d


class JoinIntervals(unittest.TestCase):
    def test_pairs(self):
        j = join_intervals(seconds_of_data(), 2)
        self.assertEqual(j.start.tolist(), [34200, 34202])
        self.assertEqual(j.ofi.tolist(), [-1, 15])
        self.assertEqual(j.depth_ask_count.tolist(), [-1, 15])
        self.assertEqual(j.mid_start.tolist(), [100.0, 100.5])
        self.assertEqual(j.mid_end.tolist(), [100.5, 102.0])
        self.assertEqual(j.bad.tolist(), [0, 1])

    def test_price_moves_add_up(self):
        d = seconds_of_data()
        j = join_intervals(d, 2)
        self.assertEqual((j.mid_end - j.mid_start).sum(), (d.mid_end - d.mid_start).sum())


class DropLargest(unittest.TestCase):
    def test_drops_both_signs(self):
        d = pd.DataFrame({"ofi": [*range(1, 99), -500, 400], "dp": [0] * 100})
        kept = drop_largest(d, 0.02)
        self.assertEqual(len(kept), 98)
        self.assertEqual(kept.ofi.abs().max(), 98)

    def test_ignores_price_moves(self):
        d = pd.DataFrame({"ofi": range(1, 101), "dp": [99] + [0] * 99})
        self.assertIn(99, drop_largest(d, 0.05).dp.tolist())


if __name__ == "__main__":
    unittest.main()
