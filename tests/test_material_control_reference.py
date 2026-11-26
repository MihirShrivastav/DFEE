"""Independent cross-checks for the offline material control CLI and transcription."""

import copy
import json
from pathlib import Path
import subprocess
import tempfile
import unittest

import numpy as np
from scipy.interpolate import PchipInterpolator
import yaml

from tools import material_control_reference as runner
from tools.extract_e100_reference import sample_polyline

REPO = Path(__file__).resolve().parents[1]


class MaterialControlsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # Tiny ephemeral CLI reports stay on the research volume, never in C:/Temp.
        cls.scratch = tempfile.TemporaryDirectory(prefix="material-unit-", dir=REPO / "test-outputs")
        cls.directory = Path(cls.scratch.name)

    @classmethod
    def tearDownClass(cls):
        cls.scratch.cleanup()

    def run_profile(self, data, name):
        source = self.directory / (name + ".yaml")
        target = self.directory / (name + ".json")
        source.write_text(yaml.safe_dump(data), encoding="ascii")
        result = subprocess.run([str(runner.NATIVE), str(source), str(target)], capture_output=True, text=True)
        return result, target

    def test_scipy_equivalence_and_source_knots(self):
        for index, path in enumerate(runner.PROFILES):
            profile = yaml.safe_load(path.read_text())
            result, target = self.run_profile(profile, f"scipy-{index}")
            self.assertEqual(result.returncode, 0, result.stderr)
            report = json.loads(target.read_text())
            runner.validate_report(report)
            for source, record in zip(profile["records"], report["records"]):
                knots = np.array(source["knots"])
                expected = PchipInterpolator(knots[:, 0], knots[:, 1], extrapolate=False)
                for sample in record["neutral_samples"]:
                    x = profile["reference_log_h"] + sample["ev"] * np.log10(2.)
                    if sample["density"] is not None:
                        self.assertAlmostEqual(sample["density"], float(expected(x)), places=11)
                        self.assertAlmostEqual(sample["slope_per_ev"], float(expected(x, 1))*np.log10(2.), places=11)
                    else:
                        self.assertTrue(x < knots[0, 0] or x > knots[-1, 0])

    def test_profile_rename_and_output_protection(self):
        profile = yaml.safe_load(runner.PROFILES[0].read_text())
        a, first = self.run_profile(profile, "rename-a")
        self.assertEqual(a.returncode, 0)
        profile["id"] = "unrelated_name_no_stock_dispatch"
        b, second = self.run_profile(profile, "rename-b")
        self.assertEqual(b.returncode, 0)
        x, y = json.loads(first.read_text()), json.loads(second.read_text())
        self.assertEqual(x["records"], y["records"])
        self.assertEqual(x["atlas"], y["atlas"])
        before = second.read_bytes()
        result = subprocess.run([str(runner.NATIVE), str(self.directory / "rename-b.yaml"), str(second)], capture_output=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(second.read_bytes(), before)

    def test_malformed_profiles(self):
        original = yaml.safe_load(runner.PROFILES[0].read_text())
        for index, change in enumerate((
            lambda p: p.update(schema="wrong"),
            lambda p: p.update(relative_to_stock="portra"),
            lambda p: p.update(source_sha256="not-a-hash"),
            lambda p: p.update(model_evidence="measured_chemistry"),
            lambda p: p["records"][0].update(direction="unknown"),
            lambda p: p["records"][0].update(knots=[[0, 1], [0, 2]]),
        )):
            profile = copy.deepcopy(original)
            change(profile)
            result, target = self.run_profile(profile, f"invalid-{index}")
            self.assertNotEqual(result.returncode, 0)
            self.assertFalse(target.exists())

    def test_published_samples_not_shared_parameters(self):
        old = yaml.safe_load((REPO / "profiles/experimental/portra_400_density_v0.yaml").read_text())
        p = yaml.safe_load(runner.PROFILES[0].read_text())
        for record in p["records"]:
            self.assertEqual(record["knots"], old["curves"][record["label"]])
        e = yaml.safe_load(runner.PROFILES[1].read_text())
        self.assertEqual(e["records"][0]["knots"][7], [-1.4, 1.6653])
        self.assertNotEqual(e["input_basis"], p["input_basis"])
        for profile in (p, e):
            self.assertNotIn("scan_exponent", profile)
            self.assertNotIn("record_matrix", profile)

    def test_polyline_sampler(self):
        self.assertEqual(sample_polyline([[0, 4], [1, 2], [2, 0]], .5), 3)
        self.assertEqual(sample_polyline([[0, 4], [1, 2]], 1), 2)
        with self.assertRaises(ValueError):
            sample_polyline([[0, 4], [0, 2]], 0)
        with self.assertRaises(ValueError):
            sample_polyline([[0, 4], [1, 2]], 2)

    def test_audit_mismatch_rejected(self):
        report = {"source_sha256": "hash", "records": [{"label": "red", "source_knots": [[0, 1]]}]}
        audit = {"source_sha256": "hash", "page": 3, "sampled_curves": {"red": [[0, 1]]}}
        runner.validate_e100_audit(report, audit)
        audit["sampled_curves"]["red"][0][1] = 2
        with self.assertRaises(ValueError):
            runner.validate_e100_audit(report, audit)


if __name__ == "__main__":
    unittest.main()
