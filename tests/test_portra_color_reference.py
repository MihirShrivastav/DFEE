import copy
import json
import unittest
from pathlib import Path

import cv2

from tools.portra_color_reference import (
    ATLAS_RECIPES, REPO, effective_targets, label, run, variants, verify_v3_proposal,
)


class PortraColorReferenceTests(unittest.TestCase):
    def test_comparison_variants_isolate_palette_tone_and_exposure(self):
        specs = variants()
        self.assertEqual(len({v[0] for v in specs}), 6)
        self.assertEqual(specs[2][1], "portra800-v2-palette")
        self.assertEqual(specs[3][1], "portra800-authored-v2")
        self.assertEqual([v[2] for v in specs], [0,0,0,0,-1,1])
        self.assertEqual({v[1] for v in specs}, set(ATLAS_RECIPES))

    def test_labels_fit_crops(self):
        for mode in ("v2", "v3", "v3-brackets", "curve01"):
            for key, recipe, film_ev in variants(mode):
                for input_ev in (-2., 0., 2.):
                    width = cv2.getTextSize(label(key,film_ev,input_ev), cv2.FONT_HERSHEY_SIMPLEX, .43, 1)[0][0]
                    self.assertLessEqual(width, 240)

    def test_identity_caption_discloses_input_placement(self):
        self.assertEqual(label("identity", 0., 2.), "identity | in+2 film+0 out+0")

    def test_v3_modes_preserve_explicit_variant_bound(self):
        self.assertEqual([v[0] for v in variants("v3")], ["identity","v2","v3-hue","v3-chroma","v3"])
        self.assertEqual([v[2] for v in variants("v3-brackets")], [-1,0,1])
        with self.assertRaises(ValueError):
            variants("unknown")

    def test_curve_mode_replaces_tone_and_keeps_six_variants(self):
        specs = variants("curve01")
        self.assertEqual([s[0] for s in specs], ["identity","v3","tone-off","gentle","standard","firm"])
        self.assertTrue(all(s[2] == 0 for s in specs))
        for edge in (0,1025,True,768.5):
            with self.assertRaises(ValueError):
                run(Path("not-created"),["flower"],mode="curve01",long_edge=edge)

    def test_full_proposal_comparison_detects_numeric_drift(self):
        profile = json.loads((REPO / "docs/scene-to-film/portra800-parameters-v3.proposed.json").read_text())["profile"]
        profile["id"] = "authored:portra800-character.v3"
        profile["hue_nodes"] = "12_uniform_radian_centres_from_zero"
        profile["hue_kernel"] = "normalized_periodic_exp_4_cos_minus_one"
        verify_v3_proposal(profile)
        for key in ("cast_per_lightness", "hue_chroma_gain", "hue_shift_degrees", "hue_lightness_ev"):
            changed = copy.deepcopy(profile)
            changed["zones_shadow_mid_highlight"][1][key][0] += .001
            with self.assertRaises(ValueError):
                verify_v3_proposal(changed)

    def test_targets_cannot_pass_without_samples(self):
        with self.assertRaises(KeyError):
            effective_targets([])

    def test_target_misses_remain_visible(self):
        samples = [{"recipe": "portra800-authored-v3", "input_y_ev": ev,
            "input_relative_chroma": c, "hue_degrees": h,
            "measurements": {"input": {"C_over_L": c, "hue_degrees": h},
                             "output": {"C_over_L": 2*c, "hue_degrees": h}}}
            for ev in (-4.,0.,4.) for c in (.1,.25) for h in range(0,360,15)]
        report = effective_targets(samples)
        self.assertFalse(report["passed"])
        self.assertEqual(len(report["checks"]), 77)
        self.assertTrue(any(r.get("input_y_ev") == 4 for r in report["failures"]))

    def test_invalid_cases_fail_before_artifacts(self):
        with self.assertRaises(ValueError):
            run(Path("not-created"),["flower"],camera_color="unknown")
        for cases, overrides in (([],{}), (["flower","flower"],{}), (["unknown"],{}),
                                  (["flower"],{"night":1}), (["flower"],{"flower":float("nan")})):
            with self.assertRaises(ValueError):
                run(Path("not-created"), cases, overrides)


if __name__ == "__main__":
    unittest.main()
