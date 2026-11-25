"""Offline headroom validation, review output and owned-evidence retention guards."""
import argparse
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools import raw_headroom_reference as headroom


def fixture():
    modes = {}
    for name in headroom.MODES:
        fixed = name != "existing"
        decode = {"settings": {"no_auto_bright": 1, "highlight": 0, "gamma": [1, 1],
                               "user_multipliers": [1] * 4, "half_size": False,
                               "adjust_maximum_thr": 0 if fixed else .75,
                               "no_auto_scale": int(name == "deferred_normalization_v1")}}
        if fixed:
            decode["reference_decode"] = {"mode": name, "schema": "dfee.raw-reference-decode.v1",
                "output_lut_identity": True, "normalization_denominator": 4095,
                "above_one_is_storage_clipping": False}
        modes[name] = {"width": 96, "height": 96, "camera_to_prophoto_d50": np.eye(3).ravel().tolist(),
                       "decode_context": decode, "files": []}
    return {"schema": "dfee.raw-headroom-input.v1", "status": "complete", "scene_ev": 0, "view_ev": 0,
            "modes": modes, "files": []}


class HeadroomTests(unittest.TestCase):
    def test_exact_named_modes_and_transform_contract(self):
        headroom.validate_native(fixture())
        for key, value in (("schema", "dfee.halation-reference-input.v1"), ("status", "failed"), ("scene_ev", 1)):
            data = fixture()
            data[key] = value
            with self.assertRaises(ValueError):
                headroom.validate_native(data)

    def test_geometry_matrix_and_denominator_changes_rejected(self):
        for key, value in (("width", 100), ("camera_to_prophoto_d50", (np.eye(3) * 2).ravel().tolist())):
            data = fixture()
            data["modes"][headroom.MODES[2]][key] = value
            with self.assertRaises(ValueError):
                headroom.validate_native(data)
        data = fixture()
        data["modes"][headroom.MODES[2]]["decode_context"]["reference_decode"]["normalization_denominator"] = 4000
        with self.assertRaises(ValueError):
            headroom.validate_native(data)

    def test_lut_bypass_scaling_and_reliability_semantics_are_required(self):
        for key, value in (("output_lut_identity", False), ("above_one_is_storage_clipping", True),
                           ("mode", "fixed_scaled_v1")):
            data = fixture()
            data["modes"][headroom.MODES[2]]["decode_context"]["reference_decode"][key] = value
            with self.assertRaises(ValueError):
                headroom.validate_native(data)
        data = fixture()
        data["modes"][headroom.MODES[2]]["decode_context"]["settings"]["no_auto_scale"] = 0
        with self.assertRaises(ValueError):
            headroom.validate_native(data)
        for value in (0, 65536, 1.5, float("nan"), float("inf")):
            data = fixture()
            data["modes"][headroom.MODES[2]]["decode_context"]["reference_decode"]["normalization_denominator"] = value
            with self.assertRaises(ValueError):
                headroom.validate_native(data)

    def test_safe_file_list_no_escape_or_duplicates(self):
        data = fixture()
        for name in ("../existing_bad.pfm", "..\\existing_bad.pfm", "source.raw", "unowned.pfm"):
            data["files"] = [{"file": name}]
            with self.assertRaises(ValueError):
                headroom.listed_files(data)
        data["files"] = [{"file": "existing_overview.pfm"}] * 2
        with self.assertRaises(ValueError):
            headroom.listed_files(data)

    def test_prune_keeps_user_files_and_writes_retention_manifest(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            native = root / "native"
            native.mkdir()
            owned = native / "existing_overview.pfm"
            owned.write_bytes(b"known generated evidence")
            source = native / "user.raw"
            source.write_bytes(b"protected")
            data = fixture()
            data["files"] = [{"file": owned.name, "bytes": owned.stat().st_size}]
            headroom.prune(native, root, data)
            self.assertFalse(owned.exists())
            self.assertEqual(source.read_bytes(), b"protected")
            retention = json.loads((native / "retention.json").read_text())
            self.assertEqual(retention["status"], "pruned")
            self.assertEqual(len(retention["files"][0]["sha256"]), 64)

    def test_changed_evidence_rejected_before_deleting_any_file(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            native = root / "native"
            native.mkdir()
            path = native / "existing_overview.pfm"
            path.write_bytes(b"evidence")
            data = fixture()
            data["files"] = [{"file": path.name, "bytes": 99}]
            with self.assertRaises(ValueError):
                headroom.prune(native, root, data)
            self.assertTrue(path.exists())

    def test_fixed_ev_comparisons_preserve_source_and_use_three_exposures(self):
        class View:
            exposures = []
            def render(self, field, ev):
                self.exposures.append(ev)
                return np.clip(field * 2. ** ev, 0, 1)
        view = View()
        field = np.full((12, 400, 3), .18)
        original = field.copy()
        image = headroom.comparison([field] * 3, headroom.MODES, view)
        self.assertEqual(image.shape, (108, 1200, 3))
        np.testing.assert_array_equal(field, original)
        self.assertEqual(view.exposures, [-2] * 3 + [0] * 3 + [2] * 3)
        with self.assertRaises(ValueError):
            headroom.comparison([field], [], view)

    def test_failed_native_run_checkpoints_without_promotion(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            raw, native = root / "source.raw", root / "native.exe"
            raw.touch()
            native.touch()
            args = argparse.Namespace(output=root / "out", native=native, raw=raw)
            with mock.patch.object(headroom.research_storage, "validate_output", return_value=args.output), \
                    mock.patch.object(headroom.baseline, "AcesView"), \
                    mock.patch.object(headroom.subprocess, "run", side_effect=OSError("synthetic failure")):
                with self.assertRaises(OSError):
                    headroom.run(args)
            report = json.loads((args.output / "report.json").read_text())
            self.assertEqual(report["status"], "failed")
            self.assertFalse(report["production_changed"])
            self.assertIn("hold", report["decision"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if args.output.exists():
        raise SystemExit("Output must be new")
    args.output.mkdir()
    result = unittest.TextTestRunner(verbosity=2).run(unittest.defaultTestLoader.loadTestsFromTestCase(HeadroomTests))
    headroom.save_json(args.output / "report.json", {"tests": result.testsRun, "failures": len(result.failures),
        "errors": len(result.errors), "passed": result.wasSuccessful()})
    raise SystemExit(not result.wasSuccessful())
