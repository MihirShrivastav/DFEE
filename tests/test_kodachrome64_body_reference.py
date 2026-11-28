import copy
import json
from pathlib import Path
import tempfile
import unittest

import numpy as np

from tools import kodachrome64_body_reference as body


class BodyReferenceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.samples = body.color.swatches([(-3,.16,60), (-1,.08,45), (0,.3,255), (2,.3,105)])
        cls.data = body.native_samples(cls.samples)

    def test_original_and_mild_exactly_match_prior_native_controls(self):
        prior = body.shoulder.native_samples(self.samples)
        for name in ("original", "mild"):
            self.assertEqual(self.data["profiles"][name], prior["profiles"][name])
            self.assertEqual(self.data["rows"][name], prior["rows"][name])

    def test_palette_and_gray_knots_are_frozen(self):
        original = self.data["profiles"]["original"]
        for name in body.NAMES:
            profile = self.data["profiles"][name]
            self.assertEqual(profile["zones_shadow_mid_highlight"], original["zones_shadow_mid_highlight"])
            self.assertEqual(dict(profile["tone_ev_curve"])[0], .5)
        altered = copy.deepcopy(self.data["profiles"])
        altered["body"]["zones_shadow_mid_highlight"][1]["hue_chroma_gain"][0] += .1
        with self.assertRaises(ValueError):
            body.verify_profiles(altered)

    def test_native_intermediates_match_independent_replay(self):
        for name in body.NAMES:
            expected = body.color.replay(self.data["rows"][name], self.data["profiles"][name])
            for stage, values in expected.items():
                np.testing.assert_allclose([r[stage] for r in self.data["rows"][name]],
                                           values, rtol=5e-6, atol=1e-9)

    def test_regional_log_contrast_matches_analytic_power_response(self):
        ev = np.linspace(-8,8,129)
        metrics = body.regional_contrast(ev, .15*np.exp2(ev*1.5))
        self.assertTrue(metrics["strictly_increasing"])
        self.assertAlmostEqual(metrics["minimum_quarter_stop_logY_step"], .375)
        self.assertAlmostEqual(metrics["minimum_one_stop_logY_step"], 1.5)
        for row in metrics["regions"]:
            for key in ("interval_logY_slope", "minimum_central_slope", "maximum_central_slope"):
                self.assertAlmostEqual(row[key], 1.5)

    def test_bad_grids_nonfinite_or_nonpositive_luminance_rejected(self):
        ev = np.linspace(-8,8,129)
        for y in (np.zeros(129), np.full(129,np.nan), np.ones(128)):
            with self.assertRaises(ValueError):
                body.regional_contrast(ev, y)
        with self.assertRaises(ValueError):
            body.regional_contrast(ev+.01, np.ones(129))
        result = body.regional_contrast(ev, np.ones(129))
        self.assertFalse(result["strictly_increasing"])

    def test_signed_hdr_and_black_bypass(self):
        data = body.native_samples([[0,0,0], [-1,-1,-1], [-.1,.2,4], [8,.3,.2]])
        for name in body.NAMES:
            self.assertEqual(data["rows"][name][0]["output"], [0,0,0])
            self.assertEqual(data["rows"][name][1]["output"], [-1,-1,-1])
            self.assertTrue(np.isfinite([r["output"] for r in data["rows"][name]]).all())

    def test_invalid_samples_cases_and_existing_output_rejected(self):
        for rgb in ([], [[1,2]], [[1,2,np.inf]], [[1e30,0,0]]):
            with self.assertRaises(ValueError):
                body.native_samples(rgb)
        for cases in (["unknown"], ["flower", "flower"]):
            with self.assertRaises(ValueError):
                body.run(Path("unused"), cases)
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaises(ValueError):
                body.run(Path(tmp), [])

    def test_four_arm_photo_options_reject_bad_geometry_before_decode(self):
        with self.assertRaises(ValueError):
            body.shoulder.photo(Path("unused"), "flower", {}, None, names=body.NAMES,
                                recipes=body.RECIPES, columns=3)

    def test_full_numerical_report_is_strict_json_and_covers_all_families(self):
        result = body.numerical(body.color.baseline.AcesView())
        json.dumps(result, allow_nan=False)
        for name in body.NAMES:
            rows = result["results"][name]["families"]
            self.assertEqual(len(rows), 11)
            for family in rows:
                self.assertFalse(family["appearance_qualified"])
                self.assertEqual(len(family["quarter_stop_exposure_pairs"]), 32)
            self.assertAlmostEqual(result["results"][name]["gray_display_Y"],
                                   result["results"]["original"]["gray_display_Y"])


if __name__ == "__main__":
    unittest.main()
