import copy
import json
import unittest

import numpy as np

from tools import finished_tone_reference as runner


class FinishedToneTests(unittest.TestCase):
    def setUp(self):
        self.target = json.loads(runner.TARGET.read_text())

    def test_target_is_authored_and_within_existing_curve_capability(self):
        runner.validate_target(self.target)
        self.assertIn("not_measured", self.target["evidence"])
        self.assertEqual(self.target["proposal"]["native_or_photographic_acceptance"], "not_performed")

    def test_malformed_controls_and_nonfinite_values_fail(self):
        for value in (float("nan"), float("inf"), -1.):
            target = copy.deepcopy(self.target)
            target["anchors"][0]["min_y"] = value
            with self.assertRaises(ValueError):
                runner.validate_target(target)
        target = copy.deepcopy(self.target)
        target["proposal"]["knots"][1] = target["proposal"]["knots"][0]
        with self.assertRaises(ValueError):
            runner.validate_target(target)
        target = copy.deepcopy(self.target)
        target["view"]["view"] = "different view"
        with self.assertRaises(ValueError):
            runner.validate_target(target)

    def test_zero_tone_is_exact_float_identity(self):
        ev = np.arange(-16, 17, dtype=float)
        rgb = runner.neutral_curve([], ev)
        np.testing.assert_array_equal(rgb[:, 0, 0], (.18 * np.exp2(ev)).astype(np.float32))

    def test_reference_proposal_remains_positive_and_invalid_ev_rejected(self):
        rgb = runner.neutral_curve(self.target["proposal"]["knots"], np.linspace(-16, 16, 513))
        self.assertTrue(np.isfinite(rgb).all())
        self.assertTrue(np.all(np.diff(rgb[:, 0, 0]) > 0))
        for bad in ([float("nan")], [17], [], [[0]], 0):
            with self.assertRaises(ValueError):
                runner.neutral_curve([], bad)

    def test_target_miss_is_reported_not_a_rebaseline(self):
        view = runner.baseline.AcesView()
        metrology = runner.ColorMetrology()
        from tools.curve_reference import candidate_knots
        result = runner.evaluate(candidate_knots("standard"), self.target, view, metrology)
        self.assertFalse(result["target_passed"])
        self.assertFalse(next(r for r in result["anchors"] if r["ev"] == 0)["passed"])
        proposal = runner.evaluate(self.target["proposal"]["knots"], self.target, view, metrology)
        self.assertTrue(proposal["target_passed"])

    def native_control(self):
        standard = {"profile": {"id": "baseline", "tone_ev_curve": [], "zones_shadow_mid_highlight": [{}]}}
        profile = copy.deepcopy(standard["profile"])
        profile.update(id=self.target["proposal"]["id"], tone_ev_curve=self.target["proposal"]["knots"])
        x = np.linspace(-16,16,257)
        knots = profile["tone_ev_curve"]
        y, d = runner.reference_curve(knots,x)
        rgb = runner.neutral_curve(knots,x).reshape(-1,3)
        control = {"profile": profile, "tail_policy": "unit_slope_linear_extrapolation",
            "samples": [{"input_ev": e, "output_ev": v, "derivative": slope,
                "finite_difference": slope, "tone_only_output": pixel.tolist()}
                for e,v,slope,pixel in zip(x,y,d,rgb)], "joins": []}
        for k in knots:
            left, right = runner.reference_curve(knots,[k[0]-1e-7,k[0]+1e-7])[1]
            control["joins"].append({"input_ev": k[0], "value": k[1], "left_derivative": left,"right_derivative": right})
        return control, standard

    def test_native_candidate_contract_rejects_palette_numeric_and_join_changes(self):
        control, standard = self.native_control()
        self.assertTrue(runner.verify_native_candidate(control,standard,self.target)["passed"])
        mutations = []
        changed = copy.deepcopy(control); changed["profile"]["zones_shadow_mid_highlight"] = []; mutations.append(changed)
        changed = copy.deepcopy(control); changed["samples"][0]["derivative"] += 1; mutations.append(changed)
        changed = copy.deepcopy(control); changed["samples"][0]["tone_only_output"][0] += 1; mutations.append(changed)
        changed = copy.deepcopy(control); changed["joins"][0]["input_ev"] += 1; mutations.append(changed)
        changed = copy.deepcopy(control); changed["samples"].pop(); mutations.append(changed)
        changed = copy.deepcopy(control); changed["samples"][0]["derivative"] = float("nan"); mutations.append(changed)
        changed = copy.deepcopy(control); changed["joins"][0]["value"] = float("inf"); mutations.append(changed)
        for changed in mutations:
            with self.assertRaises(ValueError):
                runner.verify_native_candidate(changed,standard,self.target)


if __name__ == "__main__":
    unittest.main()
