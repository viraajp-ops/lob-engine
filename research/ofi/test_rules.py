"""Tests for rules.py. Run: ~/ofi-venv/bin/python research/ofi/test_rules.py"""
import unittest

import numpy as np
import statsmodels.api as sm

from rules import depth_exponent, fit_line, half_hour_depth


class FitLine(unittest.TestCase):
    def test_by_hand(self):
        # Means are 2 and 3. dx = -1, 0, 1 and dy = -2, 1, 1, so slope = 3 / 2.
        # The line gives 1.5, 3, 4.5. Errors are -0.5, 1, -0.5, so r2 = 1 - 1.5 / 6.
        slope, intercept, r2 = fit_line(np.array([1.0, 2.0, 3.0]), np.array([1.0, 4.0, 4.0]))
        self.assertAlmostEqual(slope, 1.5)
        self.assertAlmostEqual(intercept, 0.0)
        self.assertAlmostEqual(r2, 0.75)

    def test_matches_statsmodels(self):
        rng = np.random.default_rng(1)
        x = rng.normal(3, 2, 180)
        y = 0.7 * x + rng.normal(0, 1, 180)
        expected = sm.OLS(y, sm.add_constant(x)).fit()
        np.testing.assert_allclose(
            fit_line(x, y), [expected.params[1], expected.params[0], expected.rsquared])


class HalfHourDepth(unittest.TestCase):
    def test_by_hand(self):
        # Bid average 800 / 2 = 400 shares, ask average 600 / 3 = 200, so 300 = 3 units.
        self.assertAlmostEqual(half_hour_depth(800, 2, 600, 3), 3.0)

    def test_no_price_change_on_one_side(self):
        self.assertTrue(np.isnan(half_hour_depth(0, 0, 600, 3)))
        self.assertTrue(np.isnan(half_hour_depth(800, 2, 0, 0)))


class DepthExponent(unittest.TestCase):
    def test_exact_curves(self):
        depth = np.array([1.0, 2.0, 5.0, 40.0])
        self.assertAlmostEqual(depth_exponent(depth, 0.5 / depth), 1.0)
        self.assertAlmostEqual(depth_exponent(depth, 3.0 / depth ** 0.8), 0.8)


if __name__ == "__main__":
    unittest.main()
