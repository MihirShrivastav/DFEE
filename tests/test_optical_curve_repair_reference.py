"""Isotonic candidate must not silently shift the optical origin or reference."""

import unittest
import numpy as np

from tools import optical_readout_reference as optical
from tools import optical_curve_repair_reference as repair
from tools import material_response_reference as response


class OpticalCurveRepairTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.runtime = optical.OpticalRuntime()
        cls.source = optical.OpticalProfile("kodak_ektachrome_100", cls.runtime)
        cls.candidate = repair.corrected_e100(cls.source)

    def test_disabled_exact_identity_and_source_unchanged(self):
        self.assertIs(repair.corrected_e100(self.source, False), self.source)
        reloaded = optical.OpticalProfile(self.source.name, self.runtime)
        np.testing.assert_array_equal(self.source.curves, reloaded.curves)
        np.testing.assert_array_equal(self.source.minimum, self.candidate.minimum)
        self.assertNotEqual(self.source.basis, self.candidate.basis)

    def test_monotone_bounded_reference_and_support(self):
        self.assertTrue((np.diff(self.candidate.curves, axis=0) <= 0).all())
        self.assertLess(self.candidate.repair_metadata["max_abs_curve_change"], repair.MAX_CHANGE)
        np.testing.assert_allclose(self.source.develop(np.zeros((1, 3))).values,
                                   self.candidate.develop(np.zeros((1, 3))).values, atol=1e-14, rtol=0)
        np.testing.assert_array_equal(self.source.exposure[[0, -1]], self.candidate.exposure[[0, -1]])
        with self.assertRaises(ValueError):
            self.source.scan(self.candidate.develop(np.zeros((1, 3))))

    def test_dense_neutral_luminance_never_decreases(self):
        h = np.repeat((2.**np.linspace(-8, 10, 577))[:, None], 3, axis=1)
        _, xyz, valid, _ = response.evaluate(self.candidate, h)
        self.assertTrue(valid.all())
        self.assertGreaterEqual(float(np.min(np.diff(xyz[:, 1]))), -1e-12)

    def test_other_stocks_and_invalid_switch_rejected(self):
        with self.assertRaises(ValueError):
            repair.corrected_e100(optical.OpticalProfile("kodak_portra_800", self.runtime))
        with self.assertRaises(ValueError):
            repair.corrected_e100(self.source, 1)


if __name__ == "__main__":
    unittest.main()
