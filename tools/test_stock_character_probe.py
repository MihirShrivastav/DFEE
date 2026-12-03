import unittest

import numpy as np

import stock_character_probe as probe


class StockCharacterProbeTests(unittest.TestCase):
    def test_oklab_round_trip(self):
        rgb = np.array([[0.0, 0.0, 0.0], [0.18, 0.18, 0.18], [0.6, 0.2, 0.05], [0.03, 0.3, 0.8]])
        actual = np.array([probe.oklab_to_linear(lab) for lab in probe.linear_to_oklab(rgb)])
        np.testing.assert_allclose(actual, rgb, atol=2e-7)

    def test_neutral_and_srgb_round_trip(self):
        lab = probe.linear_to_oklab(np.array([[0.18, 0.18, 0.18]]))[0]
        self.assertLess(np.hypot(lab[1], lab[2]), 1e-6)
        values = np.array([0.0, 0.001, 0.18, 1.0])
        np.testing.assert_allclose(probe.srgb_decode(probe.srgb_encode(values)), values, atol=1e-12)

    def test_chart_geometry_and_luminance(self):
        chart, patches = probe.build_chart()
        self.assertEqual(len(patches), 185)
        self.assertEqual(chart.shape[1], probe.COLS * probe.CELL)
        self.assertTrue(any(not patch["valid"] for patch in patches))
        for patch in patches:
            if patch["valid"]:
                y = np.dot(patch["input_linear_rgb"], [0.2126, 0.7152, 0.0722])
                self.assertAlmostEqual(y, 0.18 * 2 ** patch["ev"], places=12)


if __name__ == "__main__":
    unittest.main()
