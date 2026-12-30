"""Tests for predict_rules.py. Run: ~/ofi-venv/bin/python research/ofi/test_predict_rules.py"""
import unittest

import numpy as np
import pandas as pd

from predict_rules import next_move, out_of_sample_r2, past_queue


class NextMove(unittest.TestCase):
    def test_by_hand(self):
        got = next_move(pd.Series([3.0, -1.0, 2.0]))
        np.testing.assert_array_equal(got, [-1.0, 2.0, np.nan])


class PastQueue(unittest.TestCase):
    def setUp(self):
        self.queue_sum = pd.Series([400, 1200, 600, 9000])
        self.updates = pd.Series([1, 2, 0, 5])

    def test_by_hand(self):
        # Two rows at a time: 400/1/2, 1600/3/2, 1800/2/2, 9600/5/2.
        got = past_queue(self.queue_sum, self.updates, 2)
        np.testing.assert_allclose(got, [200, 1600 / 6, 450, 960])

    def test_ignores_the_future(self):
        before = past_queue(self.queue_sum, self.updates, 3)
        self.queue_sum.iloc[3] = 1
        after = past_queue(self.queue_sum, self.updates, 3)
        np.testing.assert_array_equal(before.iloc[:3], after.iloc[:3])
        self.assertFalse(np.isnan(before.iloc[0]))


class OutOfSampleR2(unittest.TestCase):
    def test_by_hand(self):
        actual = np.array([1.0, -2.0, 0.0, 1.0])  # squares add up to 6
        self.assertAlmostEqual(out_of_sample_r2(actual, actual), 1.0)
        self.assertAlmostEqual(out_of_sample_r2(actual, 0 * actual), 0.0)
        self.assertAlmostEqual(out_of_sample_r2(actual, np.array([1.0, 0, 0, 0])), 1 - 5 / 6)
        self.assertAlmostEqual(out_of_sample_r2(actual, -actual), -3.0)


if __name__ == "__main__":
    unittest.main()
