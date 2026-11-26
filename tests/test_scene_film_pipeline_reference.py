"""End-to-end ordering and explicit missingness of the offline material pipeline."""

from pathlib import Path
import unittest

import numpy as np

from tools import scene_film_pipeline_reference as pipeline
from tools.film_exposure_reference import ExposureLedger


class SceneFilmPipelineTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.pipeline = pipeline.SceneFilmPipeline()

    def test_full_pipeline_controls(self):
        report = pipeline.controls(self.pipeline)
        self.assertTrue(report["scene_unchanged"])
        self.assertTrue(report["readout_does_not_change_material"])
        self.assertLess(report["scene_vs_film_exposure_max_abs"], 1e-12)

    def test_legacy_reference_material_state_exact_at_zero_ev(self):
        scene = np.array([[.184]*3, [.1, .2, .3]])
        old_exposure = self.pipeline.material.expose(scene)
        old_state, old_valid, _ = self.pipeline.material.develop(old_exposure)
        actual = self.pipeline.render(scene)
        np.testing.assert_array_equal(actual.exposure.values, old_exposure.values)
        np.testing.assert_array_equal(actual.amounts.values, old_state.values)
        np.testing.assert_array_equal(actual.valid, old_valid)
        np.testing.assert_array_equal(actual.material_xyz, self.pipeline.profile.scan(old_state))

    def test_output_policy_and_readout_do_not_change_material(self):
        scene = np.array([[.184]*3, [.1, .2, .3]])
        first = self.pipeline.render(scene, input_policy="xy", output_policy="clip")
        second = self.pipeline.render(scene, ExposureLedger(readout_ev=1), input_policy="xy", output_policy="oklch")
        np.testing.assert_array_equal(first.exposure.values, second.exposure.values)
        np.testing.assert_array_equal(first.amounts.values, second.amounts.values)
        np.testing.assert_array_equal(first.material_xyz, second.material_xyz)
        self.assertFalse(np.array_equal(first.display, second.display))

    def test_film_exposure_changes_development_not_readout_gain(self):
        scene = np.array([[.184]*3, [.1, .2, .3]])
        first = self.pipeline.render(scene)
        film = self.pipeline.render(scene, ExposureLedger(film_ev=1))
        readout = self.pipeline.render(scene, ExposureLedger(readout_ev=1))
        np.testing.assert_array_equal(film.exposure.values, first.exposure.values*2)
        self.assertFalse(np.allclose(film.material_xyz, first.material_xyz*2))
        np.testing.assert_array_equal(readout.material_xyz, first.material_xyz)

    def test_locality_and_chunk_boundary(self):
        target = np.array([[.1, .2, .3]])
        together = np.concatenate([np.repeat(np.array([[.184]*3]), 2048, axis=0), target])
        first = self.pipeline.render(target, input_policy="xy", output_policy="oklch")
        second = self.pipeline.render(together, input_policy="xy", output_policy="oklch")
        np.testing.assert_allclose(first.material_xyz[0], second.material_xyz[-1], atol=2e-14)
        np.testing.assert_allclose(first.display[0], second.display[-1], atol=2e-14)

    def test_no_hidden_curve_tail_or_negative_luminance_repair(self):
        scene = np.array([[0.]*3, [-1.]*3, [1e-8]*3, [1e8]*3])
        result = self.pipeline.render(scene, input_policy="xy", output_policy="oklch")
        self.assertFalse(result.valid.any())
        self.assertTrue(np.isnan(result.material_xyz).all())
        np.testing.assert_array_equal(result.display, np.tile([.8, 0., .8], (4, 1)))
        self.assertIn("zero_exposure_asymptote_unqualified", result.report["material_status"])

    def test_invalid_controls_even_for_unrenderable_inputs(self):
        scene = np.zeros((1, 3))
        for kwargs in ({"input_policy": "auto"}, {"output_policy": "auto"},
                       {"output_policy": "clip", "readout_rolloff": True}, {"ledger": None}):
            with self.assertRaises(ValueError):
                self.pipeline.render(scene, **kwargs)
        with self.assertRaises(ValueError):
            pipeline.run(Path(__file__).parent)
        with self.assertRaises(ValueError):
            pipeline.run(Path("test-outputs/never-created"), ["night", "night"])
        with self.assertRaises(ValueError):
            pipeline.run(Path("test-outputs/never-created"), ledger=ExposureLedger(film_ev=16))

    def test_curve_correction_is_explicit_not_default(self):
        candidate = pipeline.SceneFilmPipeline(curve_policy="monotone")
        self.assertEqual(self.pipeline.readout_metadata["curve_policy"], "original")
        self.assertEqual(candidate.readout_metadata["curve_policy"], "monotone")
        self.assertNotEqual(candidate.profile.basis, self.pipeline.profile.basis)
        neutral = np.full((1, 3), .184)
        np.testing.assert_allclose(candidate.render(neutral).material_xyz,
                                   self.pipeline.render(neutral).material_xyz, atol=1e-12, rtol=0)


if __name__ == "__main__":
    unittest.main()
