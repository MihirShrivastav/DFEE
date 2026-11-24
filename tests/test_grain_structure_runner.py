import copy
import importlib.util
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch


PATH = Path(__file__).resolve().parents[1] / "cpp_engine/tools/grain_structure.py"
SPEC = importlib.util.spec_from_file_location("grain_structure", PATH)
runner = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(runner)


def complete_report():
    metrics = {name: 0.1 for name in runner.METRICS}
    return {
        "schema": "dfee.grain-structure.v1", "status": "complete", "input_kind": "developed_raw",
        "scene_analysis_version": 2,
        "exports": [{"name": name, "seconds": 1.0} for name in ("off", "default", "size_100", "size_150")],
        "probes": [dict(metrics, name=name, seed=seed, seconds=1.0, field_storage_bytes=86163456,
                        flat_linear_luma_residual=copy.deepcopy(metrics))
                   for seed in runner.SEEDS for name in runner.PROBES],
    }


class GrainStructureRunnerTests(unittest.TestCase):
    def test_complete_matrix_accepts_actual_developed_raw_path(self):
        runner.validate_report(complete_report())

    def test_failed_or_rendered_input_is_not_a_complete_raw_assay(self):
        for key, value in (("status", "failed"), ("input_kind", "rendered")):
            report = complete_report()
            report[key] = value
            with self.assertRaises(ValueError):
                runner.validate_report(report)

    def test_export_only_scope_requires_explicit_validation(self):
        report = complete_report()
        report["exports_only"] = True
        report["probes"] = []
        with self.assertRaises(ValueError):
            runner.validate_report(report)
        runner.validate_report(report, exports_only=True)

    def test_duplicate_or_missing_probe_is_rejected(self):
        report = complete_report()
        report["probes"][-1] = report["probes"][0]
        with self.assertRaises(ValueError):
            runner.validate_report(report)

    def test_nonfinite_and_invalid_metrics_are_rejected(self):
        for key, value in (("stddev", float("nan")), ("stddev", -1.0),
                           ("correlation_lag_4", 1.5), ("stddev", True)):
            report = complete_report()
            report["probes"][0][key] = value
            with self.assertRaises(ValueError):
                runner.validate_report(report)

    def test_strength_field_change_is_rejected(self):
        report = complete_report()
        report["probes"][1]["mean"] += 0.01
        with self.assertRaises(ValueError):
            runner.validate_report(report)

    def test_existing_output_is_preserved_before_binary_launch(self):
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "existing"
            output.mkdir()
            with self.assertRaisesRegex(ValueError, "already exist"):
                runner.run(Path("missing.exe"), Path(directory), Path("missing.cr2"), output, 1)
            self.assertTrue(output.is_dir())

    def test_incomplete_exports_and_wrong_storage_are_rejected(self):
        report = complete_report()
        report["exports"].pop()
        with self.assertRaises(ValueError):
            runner.validate_report(report)
        report = complete_report()
        report["probes"][0]["field_storage_bytes"] += 4
        with self.assertRaises(ValueError):
            runner.validate_report(report)

    def test_invalid_timing_is_rejected(self):
        report = complete_report()
        report["exports"][0]["seconds"] = "not a number"
        with self.assertRaises(ValueError):
            runner.validate_report(report)

    def test_timeout_preserves_failed_manifest_and_partial_logs(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            binary, raw, output = root / "binary.exe", root / "source.cr2", root / "new"
            binary.write_bytes(b"test executable")
            raw.write_bytes(b"test RAW")

            def timeout(command, **kwargs):
                kwargs["stdout"].write(b"export start off\n")
                raise runner.subprocess.TimeoutExpired(command, 1)

            with patch.object(runner, "digest", return_value="test-hash"), \
                    patch.object(runner.subprocess, "run", side_effect=timeout):
                with self.assertRaises(runner.subprocess.TimeoutExpired):
                    runner.run(binary, root, raw, output, 1)
            manifest = runner.json.loads((root / "new.run.json").read_text())
            self.assertEqual(manifest["status"], "failed")
            self.assertIn("timed out", manifest["error"])
            self.assertEqual((root / "new.stdout.log").read_bytes(), b"export start off\n")


if __name__ == "__main__":
    unittest.main()
