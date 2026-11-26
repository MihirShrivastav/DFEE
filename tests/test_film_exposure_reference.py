"""Exposure ownership remains explicit and independent of image statistics."""

from dataclasses import FrozenInstanceError
import unittest

import numpy as np

from tools.film_exposure_reference import ExposureLedger, scale_rows


class FilmExposureTests(unittest.TestCase):
    def test_zero_defaults_explicit_and_frozen(self):
        ledger = ExposureLedger()
        self.assertEqual((ledger.scene_ev, ledger.film_ev, ledger.readout_ev), (0., 0., 0.))
        self.assertIn("no_auto_exposure", ledger.report()["placement"])
        with self.assertRaises(FrozenInstanceError):
            ledger.film_ev = 2.

    def test_signed_hdr_black_and_source_preserved(self):
        values = np.array([[-.2, .5, 4.], [0., 0., 0.]])
        before = values.copy()
        np.testing.assert_array_equal(scale_rows(values, 1), values*2)
        np.testing.assert_array_equal(scale_rows(values, 0), values)
        np.testing.assert_array_equal(values, before)
        self.assertFalse(np.shares_memory(scale_rows(values, 0), values))

    def test_invalid_ev_inputs_and_overflow(self):
        for value in (True, np.bool_(True), np.nan, np.inf, -17, 17, [0], None, "bad"):
            for key in ("scene_ev", "film_ev", "readout_ev"):
                with self.assertRaises(ValueError):
                    ExposureLedger(**{key: value})
        for values in (np.zeros(3), np.empty((0, 3)), np.full((1, 3), np.nan)):
            with self.assertRaises(ValueError):
                scale_rows(values, 0)
        with self.assertRaises(ValueError):
            scale_rows(np.full((1, 3), np.finfo(float).max), 16)


if __name__ == "__main__":
    unittest.main()
