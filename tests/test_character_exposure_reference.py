import copy
import json
import unittest

import numpy as np

from tools import character_exposure as exposure
from tools.character_placement_reference import variants, variant_label
from tools.raw_baseline_reference import AcesView
from tools.tone_readout_reference import Readout


class CharacterExposureTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.view = AcesView()
        cls.readout = Readout(cls.view)

    def setUp(self):
        self.scene = {"source_identity": "capture", "pixel_revision": "technical-pixels",
                      "technical_context": {"explicit_exposure_ev": 0.}}

    def make(self, **kwargs):
        return exposure.context(self.scene, self.view, **kwargs)

    def test_zero_default_and_json_replay(self):
        context = self.make()
        self.assertEqual(exposure.validate_context(json.loads(json.dumps(context)), self.scene, self.view), 0)
        for key in ("input_placement_ev", "creative_film_ev", "readout_ev", "view_ev"):
            self.assertEqual(context[key], 0)
        self.assertFalse(context["camera_exposure_calibrated"])

    def test_stage_ownership_and_once_only_exposure(self):
        context = self.make(input_ev=2, film_ev=-1, readout_ev=.5, origin="manual")
        self.assertEqual(exposure.validate_context(context, self.scene, self.view), 1)
        # Material represents an identity character at native EV +1 already.
        material = np.array([[[0., -.1, 2.], [.18, .18, .18]]], np.float32) * 2
        before = material.copy()
        shown = exposure.display(material, context, self.scene, self.view, self.readout)
        np.testing.assert_array_equal(shown, self.view.render(material * np.float32(2 ** .5)))
        np.testing.assert_array_equal(material, before)
        np.testing.assert_array_equal(self.view.render(material * 2),
            exposure.display(material, self.make(readout_ev=1), self.scene, self.view, self.readout))

    def test_source_and_view_binding_and_order(self):
        good = self.make()
        for key, value in (("source_identity", "other"), ("pixel_revision", "other"),
                           ("scene_ev", 1), ("order", "readout_before_character")):
            bad = copy.deepcopy(good)
            bad[key] = value
            with self.assertRaises(ValueError):
                exposure.validate_context(bad, self.scene, self.view)
        bad = copy.deepcopy(good)
        bad["view"]["view"] = "different"
        with self.assertRaises(ValueError):
            exposure.validate_context(bad, self.scene, self.view)
        bad = copy.deepcopy(good)
        bad["view"]["prophoto_to_ap0"][0][0] += .01
        with self.assertRaises(ValueError):
            exposure.validate_context(bad, self.scene, self.view)

    def test_technical_scene_ev_is_recorded_not_applied_again(self):
        self.scene["technical_context"]["explicit_exposure_ev"] = 2.
        record = self.make()
        self.assertEqual(record["scene_ev"], 2.)
        self.assertEqual(record["native_pre_character_ev"], 0.)
        material = np.full((2, 3, 3), .18, np.float32)
        np.testing.assert_array_equal(exposure.display(material, record, self.scene, self.view, self.readout),
                                      self.view.render(material))

    def test_fractional_identity_placement_agrees_with_late_readout(self):
        source = np.array([[[0., 0., 0.], [.18, .18, .18], [-.1, .2, 3.]]], np.float32)
        for value in (-2.37, .37, 2.37):
            # Match the native float-input/double-gain/float-output convention.
            early = (source.astype(np.float64) * 2. ** value).astype(np.float32)
            shown_early = exposure.display(early, self.make(input_ev=value, origin="manual"),
                                           self.scene, self.view, self.readout)
            shown_late = exposure.display(source, self.make(readout_ev=value),
                                          self.scene, self.view, self.readout)
            np.testing.assert_allclose(shown_early, shown_late, atol=3e-6, rtol=0)

    def test_invalid_controls_and_summed_native_range(self):
        for value in (True, "1", None, float("nan"), float("inf"), 17, [1]):
            for key in ("input_ev", "film_ev", "readout_ev"):
                with self.assertRaises(ValueError):
                    self.make(**{key: value})
        with self.assertRaises(ValueError):
            self.make(input_ev=12, film_ev=5, origin="manual")
        with self.assertRaises(ValueError):
            self.make(input_ev=1)

    def test_tampered_or_untracked_policy_rejected(self):
        good = self.make(input_ev=1, origin="manual")
        for key, value in (("native_pre_character_ev", 2), ("view_ev", 1),
                           ("readout_grade", "hidden-contrast"), ("placement_origin", "auto"),
                           ("stock_dependent_placement", True), ("automatic_recomputation", 0),
                           ("camera_exposure_calibrated", True)):
            bad = {**good, key: value}
            with self.assertRaises(ValueError):
                exposure.validate_context(bad, self.scene, self.view)
        with self.assertRaises(ValueError):
            exposure.display(np.zeros((1,1,3), np.float32), good, self.scene, self.view,
                             Readout(self.view, contrast=1.1))

    def test_variant_pairs_change_stage_not_nominal_total_or_recipe(self):
        for value in (-2., 0., 1., 2.):
            specs = variants(value)
            self.assertEqual(len({v[0] for v in specs}), 6)
            for early, late in zip(specs[::2], specs[1::2]):
                self.assertEqual(early[1], late[1])
                self.assertEqual(early[2] + early[3], value)
                self.assertEqual(late[2] + late[3], value)


    def test_annotations_fit_the_native_crop_panels(self):
        import cv2
        for key, recipe, early, late in variants(2.):
            width = cv2.getTextSize(variant_label(key, early, late), cv2.FONT_HERSHEY_SIMPLEX, .43, 1)[0][0]
            self.assertLessEqual(width, 240)


if __name__ == "__main__":
    unittest.main()
