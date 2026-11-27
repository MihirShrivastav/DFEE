import copy
import json
from pathlib import Path
import subprocess
import tempfile
import unittest

import numpy as np

from tools import kodachrome64_tone_reference as runner


class KodachromeToneTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.target = json.loads(runner.TARGET.read_text())
        cls.controls = json.loads(subprocess.run([str(runner.EXE)], capture_output=True,
                                                 text=True, check=True).stdout)

    def test_authored_targets_and_pinned_source(self):
        runner.validate_target(self.target)
        runner.verify_source(runner.SOURCE, self.target["source"])
        self.assertIn("not_digitized", self.target["evidence"])
        self.assertFalse(self.target["proposal"]["physical_density_fit"])

    def test_invalid_target_controls_rejected(self):
        mutations = []
        for value in (float("nan"), float("inf"), -1.):
            changed = copy.deepcopy(self.target)
            changed["anchors"][0]["min_y"] = value
            mutations.append(changed)
        for path, value in (("view_ev", 1), ("readout_ev", float("nan"))):
            changed = copy.deepcopy(self.target)
            changed[path] = value
            mutations.append(changed)
        changed = copy.deepcopy(self.target)
        changed["proposal"]["knots"][1] = changed["proposal"]["knots"][0]
        mutations.append(changed)
        changed = copy.deepcopy(self.target)
        changed["view"]["view"] = "latest"
        mutations.append(changed)
        changed = copy.deepcopy(self.target)
        changed["midtone_logY_slope"]["difference_step_ev"] = float("inf")
        mutations.append(changed)
        for changed in mutations:
            with self.assertRaises(ValueError):
                runner.validate_target(changed)

    def test_native_matches_independent_curve_and_colored_ratios(self):
        result = runner.verify_controls(self.controls, self.target)
        self.assertEqual(result["samples"], 257)
        self.assertEqual(result["stress"], 18)
        self.assertLess(result["rgb_max_relative_error"], 5e-6)

    def test_corrupt_native_values_and_palette_rejected(self):
        mutations = []
        for section, key, value in (("samples", "derivative", float("nan")),
                                    ("samples", "output_ev", 20),
                                    ("joins", "value", float("inf"))):
            changed = copy.deepcopy(self.controls)
            changed[section][0][key] = value
            mutations.append(changed)
        changed = copy.deepcopy(self.controls)
        changed["palette_identity"] = False
        mutations.append(changed)
        changed = copy.deepcopy(self.controls)
        changed["stress"][0]["output"][0] = .1
        mutations.append(changed)
        changed = copy.deepcopy(self.controls)
        changed["samples"].pop()
        mutations.append(changed)
        for changed in mutations:
            with self.assertRaises(ValueError):
                runner.verify_controls(changed, self.target)

    def test_viewed_absolute_anchors_and_exact_black(self):
        result = runner.evaluate(self.target, runner.baseline.AcesView())
        self.assertTrue(result["target_passed"])
        self.assertTrue(result["black_exact"])
        self.assertTrue(result["source_unchanged"])
        self.assertEqual(len(result["anchors"]), 11)

    def test_target_miss_is_not_silently_accepted(self):
        changed = copy.deepcopy(self.target)
        changed["proposal"]["knots"] = [[-12, -12], [12, 12]]
        result = runner.evaluate(changed, runner.baseline.AcesView())
        self.assertFalse(result["target_passed"])

    def test_dense_monotone_ramp_and_unit_slope_tails(self):
        grid = np.linspace(-16, 16, 4097)
        values, slopes = runner.reference_curve(self.target["proposal"]["knots"], grid)
        self.assertTrue(np.all(np.diff(values) > 0))
        self.assertTrue(np.all(slopes > 0))
        np.testing.assert_array_equal(values[[0, -1]], [-16, 16])
        np.testing.assert_array_equal(slopes[[0, -1]], [1, 1])

    def test_source_hash_mismatch_rejected(self):
        changed = copy.deepcopy(self.target["source"])
        changed["sha256"] = "0" * 64
        with self.assertRaises(ValueError):
            runner.verify_source(runner.SOURCE, changed)

    def test_existing_output_and_unknown_case_rejected(self):
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaises(ValueError):
                runner.run(Path(tmp))
        with self.assertRaises(ValueError):
            runner.run(Path("unused"), "not-a-case")

    def test_photographic_contract_rejects_hidden_palette_changes(self):
        scene = {"source_identity": "source", "statistics": {"mean": 1}, "geometry": {"w": 1}}
        identity = {"id": "identity", "tone_ev_curve": [], "chroma_gain": 1}
        tone = {**identity, "id": self.target["proposal"]["id"],
                "tone_ev_curve": self.target["proposal"]["knots"]}
        native = {"scene_input": scene, "character": [
            {"variant": "identity", "profile": identity}, {"variant": "tone", "profile": tone}]}
        runner.verify_photo_contract(native, {"scene_input": scene}, self.target)
        changed = copy.deepcopy(native)
        changed["character"][1]["profile"]["chroma_gain"] = 1.2
        with self.assertRaises(ValueError):
            runner.verify_photo_contract(changed, {"scene_input": scene}, self.target)
        changed = copy.deepcopy(native)
        changed["scene_input"]["statistics"]["mean"] = 2
        with self.assertRaises(ValueError):
            runner.verify_photo_contract(changed, {"scene_input": scene}, self.target)


if __name__ == "__main__":
    unittest.main()
