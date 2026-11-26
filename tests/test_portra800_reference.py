"""Stock-specific negative/paper pipeline, explicit uncertainty and exposure ownership."""

import json
import unittest

import numpy as np

from tools import optical_readout_reference as optical
from tools import portra800_reference as experiment
from tools import scene_film_pipeline_reference as pipeline
from tools.film_exposure_reference import ExposureLedger


class Portra800Tests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.renderer = pipeline.SceneFilmPipeline("portra800", allow_incomplete_print=True)

    def test_explicit_conditional_permission_and_no_borrowed_curve_repair(self):
        for kwargs in ({}, {"allow_incomplete_print": True, "curve_policy": "monotone"},
                       {"allow_incomplete_print": 1}):
            with self.assertRaises(ValueError):
                pipeline.SceneFilmPipeline("portra800", **kwargs)

    def test_own_stock_and_pinned_printer_reference(self):
        r = self.renderer
        self.assertEqual(r.profile.name, "kodak_portra_800")
        source = json.loads((optical.dependency.ROOT / "data/filters/neutral_print_filters.json").read_text())
        expected = source[r.paper.name]["TH-KG3"][r.profile.name]
        self.assertEqual(r.readout_metadata["CMY_CC"], expected)
        self.assertFalse(r.readout_metadata["full_spectral_print_qualified"])
        self.assertGreater(max(r.readout_metadata["unknown_upper_to_known_reference_ratio"]), 1.)

    def test_positive_readout_matches_declared_negative_paper_chain(self):
        r = self.renderer
        state = r.profile.develop(np.array([[0., 0., 0.], [.2, -.1, .3]]))
        expected, _ = optical.paper_chain(r.profile, r.paper, state, r.print_gain,
                                          printer_light=r.printer_light)
        np.testing.assert_array_equal(r.readout(state), expected)
        with self.assertRaises(ValueError):
            r.readout(r.paper.develop(np.zeros((1, 3))))

    def test_fixed_gain_locality_and_source_immutability(self):
        scene = np.array([[.184]*3, [.12, .18, .3]])
        before = scene.copy()
        gain = self.renderer.print_gain
        first = self.renderer.render(scene, input_policy="xy", output_policy="oklch")
        single = self.renderer.render(scene[:1], input_policy="xy", output_policy="oklch")
        np.testing.assert_array_equal(scene, before)
        np.testing.assert_allclose(first.material_xyz[0], single.material_xyz[0], atol=2e-14, rtol=0)
        self.assertEqual(gain, self.renderer.print_gain)
        self.assertTrue(first.valid.all())

    def test_readout_ev_cannot_change_negative_development_or_print_state(self):
        scene = np.full((1, 3), .184)
        first = self.renderer.render(scene, input_policy="xy", output_policy="oklch")
        second = self.renderer.render(scene, ExposureLedger(readout_ev=1), input_policy="xy", output_policy="oklch")
        np.testing.assert_array_equal(first.amounts.values, second.amounts.values)
        np.testing.assert_array_equal(first.material_xyz, second.material_xyz)
        self.assertFalse(np.array_equal(first.display, second.display))

    def test_film_exposure_brackets_do_not_rebalance_printer(self):
        scene = np.full((1, 3), .184)
        dark = self.renderer.render(scene, ExposureLedger(film_ev=-1))
        bright = self.renderer.render(scene, ExposureLedger(film_ev=1))
        self.assertGreater(bright.material_xyz[0, 1], dark.material_xyz[0, 1])
        self.assertEqual(dark.report["readout"]["fixed_scalar_print_gain"],
                         bright.report["readout"]["fixed_scalar_print_gain"])

    def test_bad_corpus_is_rejected_before_decode(self):
        for cases in ([], ["unknown"], ["daylight", "daylight"]):
            with self.assertRaises(ValueError):
                experiment.run(experiment.REPO / "test-outputs/never-created", cases)


if __name__ == "__main__":
    unittest.main()
