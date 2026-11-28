import copy
from pathlib import Path
import tempfile
import unittest

import numpy as np

from tools import kodachrome64_shoulder_reference as shoulder


class ShoulderReferenceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data = shoulder.native_samples(shoulder.color.swatches(
            [(-2, .08, 30), (0, .30, 255), (2, .30, 105), (4, .30, 330)]))

    def test_original_is_unchanged_native_full_profile(self):
        original = shoulder.color.native_samples([[.18, .18, .18]])
        self.assertEqual(self.data["profiles"]["original"], original["profiles"]["full"])

    def test_palette_is_exactly_frozen(self):
        for name in shoulder.NAMES:
            self.assertEqual(self.data["profiles"][name]["zones_shadow_mid_highlight"],
                             self.data["profiles"]["original"]["zones_shadow_mid_highlight"])
        changed = copy.deepcopy(self.data["profiles"])
        changed["mild"]["zones_shadow_mid_highlight"][0]["hue_chroma_gain"][0] += .1
        with self.assertRaises(ValueError):
            shoulder.verify_profiles(changed)

    def test_knots_and_profile_identity_are_enforced(self):
        for field in ("id", "tone_ev_curve"):
            changed = copy.deepcopy(self.data["profiles"])
            if field == "id":
                changed["firm"][field] = "unknown"
            else:
                changed["firm"][field][8][1] += .1
            with self.assertRaises(ValueError):
                shoulder.verify_profiles(changed)

    def test_dense_curve_monotonicity_lower_preservation_and_upper_reduction(self):
        ev = np.linspace(-16, 16, 3201)
        curves = {}
        for name in shoulder.NAMES:
            curves[name], slopes = shoulder.color.tone.reference_curve(
                self.data["profiles"][name]["tone_ev_curve"], ev)
            self.assertTrue(np.all(slopes > 0))
            self.assertTrue(np.all(np.diff(curves[name]) > 0))
            np.testing.assert_array_equal(curves[name][ev <= 0], curves["original"][ev <= 0])
        upper = (ev > 1) & (ev < 8)
        self.assertTrue(np.all(curves["firm"][upper] < curves["mild"][upper]))
        self.assertTrue(np.all(curves["mild"][upper] < curves["original"][upper]))
        self.assertGreater(np.max(np.abs(curves["firm"][(ev > 0) & (ev < 1)]
                                        - curves["original"][(ev > 0) & (ev < 1)])), 0)

    def test_native_replays_independently(self):
        for name in shoulder.NAMES:
            expected = shoulder.color.replay(self.data["rows"][name], self.data["profiles"][name])
            for stage, values in expected.items():
                np.testing.assert_allclose([r[stage] for r in self.data["rows"][name]],
                                           values, rtol=5e-6, atol=1e-8)

    def test_black_signed_and_hdr_are_finite(self):
        data = shoulder.native_samples([[0, 0, 0], [-1, -1, -1], [-.1, .2, 4], [8, .3, .2]])
        for name in shoulder.NAMES:
            rows = data["rows"][name]
            self.assertEqual(rows[0]["output"], [0, 0, 0])
            self.assertEqual(rows[1]["output"], [-1, -1, -1])
            self.assertTrue(np.isfinite([r["output"] for r in rows]).all())

    def test_invalid_inputs_and_existing_output_rejected(self):
        for values in ([], [[1, 2]], [[1, 2, np.nan]], [[1e30, 0, 0]]):
            with self.assertRaises(ValueError):
                shoulder.native_samples(values)
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaises(ValueError):
                shoulder.run(Path(tmp), ["flower"])
        with self.assertRaises(ValueError):
            shoulder.run(Path("unused"), ["flower", "flower"])

    def test_native_report_archive_is_exact_and_rejects_existing_target(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            payload = b'{"evidence": "preserved exactly"}\n'
            (root/"report.json").write_bytes(payload)
            record = shoulder.archive_report(root)
            self.assertTrue(record["lossless_verified"])
            self.assertFalse((root/"report.json").exists())
            self.assertEqual(shoulder.gzip.decompress((root/"report.json.gz").read_bytes()), payload)
            (root/"report.json").write_bytes(payload)
            with self.assertRaises(ValueError):
                shoulder.archive_report(root)


if __name__ == "__main__":
    unittest.main()
