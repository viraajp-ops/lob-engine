"""Tests for heldout_rules.py. Run: ~/ofi-venv/bin/python research/ofi/test_heldout_rules.py"""
import unittest

from heldout_rules import days_for, judge

OLD, NEW = ["2019a", "2019b"], ["2025a", "2025b"]


def measured(**changes):
    values = {"same_interval_r2": 70.0, "ofi_r2": -0.3, "queue_r2": 1.7, "queue_t": 9.0,
              "signal_minus_half_spread": {"X": -0.2, "Y": -0.1}, "patient": -0.6,
              "taker": {"X": -2.0, "Y": -1.0}}
    return {**values, **changes}


class DaysFor(unittest.TestCase):
    def test_a_never_fits_on_new_days(self):
        self.assertEqual(days_for("A", OLD, NEW), (OLD, NEW))

    def test_b(self):
        self.assertEqual(days_for("B", OLD, NEW), (["2025a"], ["2025b"]))


class Judge(unittest.TestCase):
    def only_fails(self, claim, **changes):
        expected = {n: n != claim for n in range(1, 7)}
        self.assertEqual(judge(measured(**changes)), expected)

    def test_all_hold(self):
        self.only_fails(None)

    def test_each_can_fail(self):
        self.only_fails(1, same_interval_r2=50.0)
        self.only_fails(2, ofi_r2=0.5)
        self.only_fails(3, queue_r2=0.4)
        self.only_fails(3, queue_t=1.9)  # big enough, but could be luck
        self.only_fails(4, signal_minus_half_spread={"X": -0.2, "Y": 0.01})
        self.only_fails(5, patient=0.01)
        self.only_fails(6, taker={"X": -2.0, "Y": 0.1})


if __name__ == "__main__":
    unittest.main()
