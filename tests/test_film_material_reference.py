"""Qualify the image diagnostic against native development, not its appearance."""

import copy
import json
from pathlib import Path
import tempfile
import unittest

import numpy as np

from tools import film_material_reference as runner


class FilmMaterialReferenceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.runtime = runner.MappingRuntime()
        cls.controls = {name: runner.MaterialControl(name, cls.runtime) for name in runner.STOCKS}

    def test_native_equivalence_for_both_materials_and_endpoints(self):
        for name, control in self.controls.items():
            samples = [np.ones(3)*2.**ev for ev in range(-10, 11)]
            for record in control.profile["records"]:
                for x, _ in record["knots"]:
                    samples.append(np.ones(3)*10.**(x-control.profile["reference_log_h"]))
            with self.subTest(stock=name), tempfile.TemporaryDirectory(dir=runner.REPO / "test-outputs") as scratch:
                self.assertTrue(runner.verify_native(control, np.array(samples), Path(scratch))["passed"])
                report = json.loads((Path(scratch) / "native-check.json").read_text())
                self.assertEqual(report["diagnostic_readout"]["direction_sign"], control.sign)

    def test_view_exposure_independence_and_directions(self):
        for control in self.controls.values():
            h = np.array([[.5]*3, [1.]*3, [2.]*3])
            density, positive, _ = control.develop(h)
            other_density, doubled, _ = control.develop(h, view_ev=1)
            np.testing.assert_array_equal(density, other_density)
            np.testing.assert_allclose(doubled, positive*2, rtol=1e-14)
            np.testing.assert_allclose(positive[1], [.18]*3, atol=1e-14)
            self.assertTrue((np.diff(positive, axis=0) > 0).all())
            np.testing.assert_allclose(control.develop(h, film_ev=1)[0], control.develop(h*2)[0])

    def test_mapping_is_local_and_scene_not_mutated(self):
        scene = np.array([[[.18]*3, [.2, .1, .4]], [[0., 0., 0.], [-1., -1., -1.]]])
        original = scene.copy()
        for control in self.controls.values():
            exposure, status = control.map_scene(scene)
            np.testing.assert_array_equal(scene, original)
            np.testing.assert_allclose(exposure[0, 0], np.ones(3), rtol=1e-11)
            self.assertEqual(status[1, 0], "zero")
            self.assertTrue(np.isnan(exposure[1, 1]).all())
            changed = scene.copy()
            changed[1, 1] = [10., 1., 3.]
            np.testing.assert_allclose(exposure[0], control.map_scene(changed)[0][0], rtol=1e-13)
            scaled = control.map_scene(scene*.25)[0]
            np.testing.assert_allclose(scaled[0], exposure[0]*.25, rtol=1e-12)

    def test_missingness_is_not_rendered_as_valid_color(self):
        positive = np.array([[[np.nan, .1, .2], [.18]*3]])
        image, counts = runner.diagnostic_view(positive)
        self.assertEqual(counts["unavailable_pixels"], 1)
        self.assertEqual(counts["supported_pixels"], 1)
        self.assertTrue(np.isfinite(image).all())
        for control in self.controls.values():
            density, _, support = control.develop(np.array([[0.]*3, [np.nan]*3]))
            self.assertTrue(np.isnan(density).all())
            self.assertEqual(support[0].tolist(), ["unknown_zero_limit"]*3)
            self.assertEqual(support[1].tolist(), ["mapping_unavailable"]*3)

    def test_invalid_controls_and_source_mismatch_rejected(self):
        for ev in (float("nan"), float("inf"), 17, True):
            with self.assertRaises(ValueError):
                self.controls["portra"].develop(np.ones((1, 3)), film_ev=ev)
        control = self.controls["e100"]
        fixture = json.loads(control.fixture_path.read_text())
        bad = copy.deepcopy(fixture)
        bad["source_sha256"] = self.controls["portra"].profile["source_sha256"]
        with self.assertRaises(ValueError):
            runner.sensitivity_samples(bad, control.profile["source_sha256"])


if __name__ == "__main__":
    unittest.main()
