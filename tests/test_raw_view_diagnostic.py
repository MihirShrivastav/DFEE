import unittest

import numpy as np

from tools import raw_baseline_reference as baseline
from tools import raw_view_diagnostic as diagnostic


class RawViewDiagnosticTests(unittest.TestCase):
    def test_probe_parser_preserves_named_coordinates(self):
        self.assertEqual(diagnostic.parse_probe("yellow:.48:.49"), ("yellow", .48, .49))

    def test_probe_parser_rejects_invalid_coordinates(self):
        for text in ("yellow:nan:0", "yellow:0:inf", ":.5:.5", "red:-.1:.3", "red:1.1:.2", "red:.5"):
            with self.subTest(text=text), self.assertRaises(ValueError):
                diagnostic.parse_probe(text)

    def test_probe_mean_is_linear_and_does_not_mutate(self):
        image = np.arange(12*16*3, dtype=np.float64).reshape(12, 16, 3)/100
        before = image.copy()
        expected = image[4:9, 6:11].mean(axis=(0, 1))
        np.testing.assert_array_equal(diagnostic.probe_rgb(image, .5, .5), expected)
        np.testing.assert_allclose(diagnostic.probe_rgb(image*4, .5, .5), expected*4)
        np.testing.assert_array_equal(image, before)

    def test_corner_probe_stays_in_image(self):
        image = np.ones((5, 7, 3))
        for x, y in ((0, 0), (1, 1), (0, 1), (1, 0)):
            np.testing.assert_array_equal(diagnostic.probe_rgb(image, x, y), [1, 1, 1])

    def test_repair_difference_detects_exactly_changed_channels(self):
        a = np.zeros((3, 4, 3), np.float32)
        b = a.copy()
        b[1, 1, 0] = .5
        metrics = diagnostic.compare_fields(a, b)
        self.assertEqual(metrics["changed_channels"], 1)
        self.assertEqual(metrics["max_abs_difference"], .5)
        self.assertAlmostEqual(metrics["mean_abs_difference"], .5/36)

    def test_repair_comparison_rejects_geometry_mismatch(self):
        with self.assertRaises(ValueError):
            diagnostic.compare_fields(np.zeros((2, 3, 3)), np.zeros((3, 2, 3)))

    def test_inverse_color_matrix_control_preserves_d50_neutral_and_signed_hdr(self):
        d50 = np.array([.3457/.3585, 1., (1-.3457-.3585)/.3585])
        # Authored XYZ-camera with neutral-normalized camera coordinates.
        color = np.diag(1/d50)
        context = {"profile": {"color1": color.tolist(), "has_color2": False},
            "calibration_weight_first": 1., "inferred_white_xy": [.3457, .3585],
            "camera_to_working_matrix": np.eye(3).tolist()}
        conversion, alternative = diagnostic.color_matrix_comparison(context)
        np.testing.assert_allclose(baseline.PROPHOTO_TO_PCS @ alternative @ np.ones(3), d50, atol=1e-14)
        np.testing.assert_array_equal(conversion, alternative)
        values = np.array([-.2, .3, 2.])
        result = conversion @ values
        self.assertTrue(np.isfinite(result).all())
        np.testing.assert_allclose(np.linalg.solve(conversion, result), values, atol=1e-14)


if __name__ == "__main__":
    unittest.main()
