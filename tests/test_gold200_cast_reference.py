import json
import subprocess
import unittest

import numpy as np

from tools import gold200_cast_reference as cast


class CastFoundationTests(unittest.TestCase):
    def test_malformed_python_controls(self):
        for samples, ev, tone in (([], 0, False), ([[1, 2]], 0, False),
                ([[0, np.nan, 0]], 0, False), ([[1e30, 0, 0]], 0, False),
                ([[0, 0, 0]], True, False), ([[0, 0, 0]], np.inf, False),
                ([[0, 0, 0]], 17, False), ([[0, 0, 0]], 0, 1)):
            with self.assertRaises(ValueError):
                cast.native_samples(samples, ev, tone)

    def test_native_rejects_bad_requests(self):
        base = {"schema":"dfee.cast-samples.v1", "samples":[[.18, .18, .18]]}
        for request in ({**base, "schema":"wrong"}, {**base, "samples":[]},
                {**base, "samples":[[1, 2]]}, {**base, "samples":[[True, 1, 2]]},
                {**base, "film_ev":True}, {**base, "film_ev":17}, {**base, "tone":1}):
            result = subprocess.run([str(cast.EXE), "--samples"], input=json.dumps(request),
                text=True, capture_output=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("Cast reference:", result.stderr)

    def test_off_black_signed_hdr_and_neutral_cast(self):
        source = np.array([[0, 0, 0], [-1, -1, -1], [-.1, .2, 4], [.18, .18, .18]], np.float32)
        data = cast.native_samples(source)
        cast.verify_algebra(data)
        for name in ("off", "disabled"):
            np.testing.assert_array_equal([r["output"] for r in data["rows"][name]], source)
        for name in cast.NAMES:
            self.assertEqual(data["rows"][name][0]["output"], [0, 0, 0])
            self.assertEqual(data["rows"][name][1]["output"], [-1, -1, -1])
        row = data["rows"]["exposure"][-1]
        self.assertEqual(row["hue_reliability"], 0)
        self.assertGreater(np.linalg.norm(np.array(row["output_oklab"])-row["precast_oklab"]), .001)

    def test_input_exposure_not_post_tone_and_locality(self):
        source = np.array([[.18, .18, .18], [.02, .1, .4]], np.float32)
        plain, toned = cast.native_samples(source), cast.native_samples(source, tone=True)
        cast.verify_algebra(toned)
        shifted, scaled = cast.native_samples(source, 2), cast.native_samples(source*4)
        alone = cast.native_samples(source[:1], 2)
        for name in cast.NAMES:
            self.assertEqual([r["weights"] for r in plain["rows"][name]], [r["weights"] for r in toned["rows"][name]])
            self.assertEqual([r["output"] for r in shifted["rows"][name]], [r["output"] for r in scaled["rows"][name]])
            self.assertEqual(alone["rows"][name][0], shifted["rows"][name][0])

    def test_full_synthetic_gate(self):
        report, coordinates, viewed = cast.numerical(cast.baseline.AcesView())
        self.assertTrue(all(report["checks"].values()))
        self.assertEqual(report["sample_count_per_control"], len(coordinates))
        self.assertGreater(len(coordinates), 8000)
        for values in viewed.values():
            self.assertTrue(np.isfinite(values).all())
        self.assertGreater(report["compensated_material_max_delta"]["exposure"], 1e-5)

    def test_image_worker_is_source_immutable_and_off_exact(self):
        source = np.array([[[.18, .18, .18], [-.1, .2, 4]], [[0, 0, 0], [.99, 1, .96]]], np.float32)
        saved = source.copy()
        result = cast.apply_controls(source, 1.)
        np.testing.assert_array_equal(result["off"], source*2)
        np.testing.assert_array_equal(source, saved)

    def test_hue_wrap_and_neutral_centered_color_separation(self):
        meter = cast.ColorMetrology()
        matrix = np.asarray(meter.provenance["scene_to_XYZ_D65"])
        colors = []
        for hue in np.arange(0, 360.01, 5):
            angle = np.deg2rad(hue)
            xyz = meter.colour.Oklab_to_XYZ([.55, .55*.25*np.cos(angle), .55*.25*np.sin(angle)])
            rgb = np.linalg.solve(matrix, xyz)
            colors.append(rgb * (.18/(rgb @ cast.baseline.PROPHOTO_TO_PCS[1])))
        data = cast.native_samples(colors)
        cast.verify_algebra(data)
        for name in cast.VISIBLE:
            rows = data["rows"][name]
            np.testing.assert_allclose(rows[0]["output"], rows[-1]["output"], rtol=1e-6, atol=1e-8)
            lab = np.asarray([r["output_oklab"] for r in rows])
            zone = np.asarray(data["profiles"][name]["zone_cast_per_lightness"])
            centre = cast.weights(np.asarray([r["exposure_ev"] for r in rows])) @ zone
            relative = lab[:, 1:]/lab[:, :1]-centre
            angles = np.unwrap(np.arctan2(relative[:, 1], relative[:, 0]))
            self.assertTrue(np.all(np.diff(angles) > 0), name)


if __name__ == "__main__":
    unittest.main()
