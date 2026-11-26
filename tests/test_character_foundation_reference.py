import unittest

import numpy as np

from tools.character_foundation_reference import ColorMetrology, STAGES, VARIANTS, measure_trace
from tools.raw_baseline_reference import AcesView
from tools import raw_baseline_reference as baseline
from tools.tone_readout_reference import Readout


class FoundationMetrologyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.metrics = ColorMetrology()
        cls.view = AcesView()

    def test_scene_and_display_measurement_agree_on_known_neutral(self):
        scene = self.metrics.measure([.18, .18, .18])
        encoded = self.metrics.colour.models.eotf_inverse_sRGB([.18, .18, .18])
        display = self.metrics.measure(encoded, display=True)
        self.assertAlmostEqual(scene["Y_D65"], .18, places=10)
        self.assertAlmostEqual(display["Y_D65"], .18, places=10)
        self.assertLess(abs(scene["L"] - display["L"]), 1e-5)
        self.assertIsNone(scene["hue_degrees"])
        self.assertIsNone(display["hue_degrees"])

    def test_colored_scene_display_coordinate_consistency(self):
        srgb = np.array([.05, .2, .7])
        xyz = self.metrics.srgb_matrix @ srgb
        matrix = self.metrics.adapt @ baseline.PROPHOTO_TO_PCS
        scene = np.linalg.solve(matrix, xyz)
        a = self.metrics.measure(scene)
        b = self.metrics.measure(self.metrics.colour.models.eotf_inverse_sRGB(srgb), display=True)
        for key in ("L", "C", "hue_degrees", "C_over_L"):
            self.assertAlmostEqual(a[key], b[key], places=10)

    def test_signed_hdr_and_black_are_measured_without_clipping(self):
        self.assertEqual(self.metrics.measure([0,0,0])["L"], 0)
        self.assertGreater(self.metrics.measure([4,4,4])["L"], 1)
        sample = self.metrics.measure([-.1, .2, 1.4])
        self.assertTrue(np.isfinite(sample["L"]))
        for bad in ([np.nan,0,0], [np.inf,0,0], [0,0]):
            with self.assertRaises(ValueError):
                self.metrics.measure(bad)

    def test_exposure_scaling_is_not_misreported_as_chroma_loss(self):
        rgb = np.array([.05, .2, .4])
        a, b = self.metrics.measure(rgb), self.metrics.measure(rgb * 4)
        self.assertAlmostEqual(b["L"] / a["L"], 4 ** (1 / 3), places=10)
        self.assertAlmostEqual(a["C_over_L"], b["C_over_L"], places=10)
        self.assertAlmostEqual(a["hue_degrees"], b["hue_degrees"], places=10)

    def test_trace_uses_explicit_readout_once_and_pinned_view(self):
        trace = {stage: [.18,.18,.18] for stage in STAGES}
        before = {k: list(v) for k,v in trace.items()}
        metrics, display = measure_trace(trace, Readout(self.view), 1, self.view, self.metrics)
        self.assertAlmostEqual(metrics["input"]["Y_D65"], .18, places=7)
        self.assertAlmostEqual(metrics["readout"]["Y_D65"], .36, places=7)
        self.assertEqual(trace, before)
        np.testing.assert_allclose(display, self.view.render(np.full((1,1,3), .36, np.float32))[0,0], atol=1e-6)

    def test_control_batch_is_not_a_stock_tuning_recipe(self):
        self.assertEqual(len(VARIANTS), 6)
        self.assertEqual(len({v[0] for v in VARIANTS}), 6)
        self.assertTrue(all("portra" not in v[1] for v in VARIANTS))
        self.assertEqual([v[2] + v[3] for v in VARIANTS], [1.] * 6)


if __name__ == "__main__":
    unittest.main()
