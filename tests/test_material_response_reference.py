"""Exposure-dependent optical response diagnostics without stock retuning."""

from pathlib import Path
import unittest

import numpy as np

from tools import material_response_reference as response
from tools import optical_readout_reference as optical


class MaterialResponseTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.runtime = optical.OpticalRuntime()
        cls.profile = optical.OpticalProfile("kodak_ektachrome_100", cls.runtime)

    def test_authored_grid_count_ratios_and_exposure_scaling(self):
        ev, ratios, h = response.record_grid()
        self.assertEqual(h.shape, (3977, 3))
        self.assertTrue((h > 0).all())
        np.testing.assert_allclose(ratios.sum(axis=1), 3., atol=1e-14)
        shaped = h.reshape(41, 97, 3)
        np.testing.assert_allclose(shaped[1:]/shaped[:-1], np.sqrt(2), atol=2e-14)
        self.assertEqual(len(np.unique(ratios, axis=0)), 97)
        np.testing.assert_array_equal(ev[[0, -1]], [-10, 10])

    def test_interpolation_and_boundary_policies_preserve_input(self):
        h = np.array([[1., 2., .5], [0., 1., 1.], [1e-8]*3, [1e8]*3])
        before = h.copy()
        amounts, xyz, valid, status = response.evaluate(self.profile, h)
        np.testing.assert_array_equal(h, before)
        np.testing.assert_array_equal(valid, [True, False, False, False])
        np.testing.assert_array_equal(amounts[:1], self.profile.develop(np.log10(h[:1])).values)
        self.assertEqual(status[1], "zero_record_limit_unqualified")
        self.assertTrue(np.isnan(xyz[1:]).all())
        for bad in (-np.ones((1, 3)), np.full((1, 3), np.inf), np.empty((0, 3))):
            with self.assertRaises(ValueError):
                response.evaluate(self.profile, bad)

    def test_lab_matches_independent_piecewise_definition(self):
        xyz = np.array([[0., 0., 0.], [.1, .18, .3], [.5, .5, .5]])
        white = response.d50_white(self.runtime)
        ratios = xyz/white
        delta = 6/29
        f = np.where(ratios > delta**3, np.cbrt(ratios), ratios/(3*delta**2)+4/29)
        expected = np.column_stack([116*f[:, 1]-16, 500*(f[:, 0]-f[:, 1]), 200*(f[:, 1]-f[:, 2])])
        np.testing.assert_allclose(response.lab_coordinates(self.runtime, xyz), expected, atol=1e-12)
        np.testing.assert_allclose(response.lab_coordinates(self.runtime, white[None]), [[100, 0, 0]], atol=1e-12)

    def test_circular_hue_and_finite_serialization(self):
        np.testing.assert_allclose(response.hue_difference([179, -179, 360], [-179, 179, 0]), [-2, 2, 0])
        self.assertEqual(response.json_finite({"x": np.array([np.nan, 1., np.inf])}), {"x": [None, 1., None]})
        self.assertIsNone(response.summary([np.nan]))

    def test_continuity_seam_and_independent_records(self):
        controls = response.continuity_controls(self.profile)
        self.assertLess(controls["interpolation_max_abs"], 1e-12)
        self.assertLess(controls["hue_seam_max_abs_amount"], 1e-12)
        self.assertEqual(controls["independent_records_cross_change_max_abs"], 0.)
        self.assertLess(controls["knot_two_sided_max_abs_amount"], 1e-6)

    def test_neighbor_distance_metric_and_missing_pair_exclusion(self):
        lab = np.zeros((2, 97, 3))
        lab[0, :, 1] = np.arange(97)
        lab[1] = lab[0]*.5
        valid = np.ones((2, 97), bool)
        valid[1, 1] = False
        records = response.separation(self.runtime, lab, valid, 0)
        self.assertEqual(records[0]["distance_by_EV"][1]["count"], 22)
        self.assertAlmostEqual(records[0]["relative_to_zero_EV"][1]["median"], .5)

    def test_detects_inherited_reversals_without_correcting_profile(self):
        before = self.profile.curves.copy()
        audit = response.direction_audit(self.profile)
        self.assertGreater(audit["neutral_Y_decreasing_steps_above_1e_5"], 0)
        self.assertGreater(audit["max_neutral_Y_drop_below_previous_peak"], 0)
        self.assertTrue(all(c["published_vector_positive_steps"] == 0 for c in audit["channels"]))
        np.testing.assert_array_equal(self.profile.curves, before)

    def test_output_path_protection(self):
        with self.assertRaises(ValueError):
            response.run(Path(__file__).parent)


if __name__ == "__main__":
    unittest.main()
