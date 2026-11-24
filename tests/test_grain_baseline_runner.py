"""Contract tests for the offline native grain benchmark runner (no render cost)."""
import csv
import importlib.util
import json
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch


SPEC = importlib.util.spec_from_file_location(
    "grain_baseline", Path(__file__).resolve().parents[1] / "cpp_engine/tools/grain_baseline.py")
baseline = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(baseline)
SMALL_GEOMETRIES = ((2, 2), (3, 3), (4, 4), (5, 5))
FIELDS = ("width", "height", "chroma", "pattern", "phase", "iteration", "ms", "hash", "peak_working_bytes")


class GrainBaselineContractTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.geometries = patch.object(baseline, "GEOMETRIES", SMALL_GEOMETRIES)
        self.geometries.start()
        self.addCleanup(self.geometries.stop)
        self.directory = self.root / "fixtures"
        self.directory.mkdir()
        (self.directory / "COMPLETE").write_text("complete", encoding="ascii")
        self.rows = []
        for width, height in SMALL_GEOMETRIES:
            for chroma in (0, 0.18000000715255737):
                for phase, count in (("fixture", 3), ("cold", 10), ("warm", 30)):
                    for iteration in range(count):
                        self.rows.append(dict(zip(FIELDS, (width, height, chroma,
                            iteration if phase == "fixture" else 2, phase,
                            0 if phase == "fixture" else iteration, iteration + 0.5,
                            iteration if phase == "cold" else 9, 1024))))
                for pattern in range(3):
                    name = f"{width}x{height}-{'mono' if chroma == 0 else 'color'}-{pattern}.f32"
                    (self.directory / name).write_bytes(b"\0" * (width * height * 12))
        self.write_rows()

    def write_rows(self):
        with (self.directory / "events.csv").open("w", newline="") as stream:
            writer = csv.DictWriter(stream, fieldnames=FIELDS)
            writer.writeheader()
            writer.writerows(self.rows)

    def test_complete_corpus_and_partial_previous_match(self):
        previous = self.root / "previous"
        previous.mkdir()
        original = next(self.directory.glob("*.f32"))
        (previous / original.name).write_bytes(original.read_bytes())
        report = baseline.validate(self.directory, previous)
        self.assertEqual(report["rows"], 344)
        self.assertEqual(len(report["cases"]), 8)
        self.assertEqual(len(report["fixture_sha256"]), 24)
        self.assertEqual(report["previous_exact_matches"], [original.name])
        self.assertEqual(report["cases"][0]["cold_p95_ms"], 9.5)
        self.assertEqual(report["cases"][0]["warm_p95_ms"], 28.5)

    def test_missing_samples_rejected(self):
        self.rows.pop()
        self.write_rows()
        with self.assertRaisesRegex(ValueError, "344 rows"):
            baseline.validate(self.directory)

    def test_duplicate_iterations_rejected(self):
        warm = [row for row in self.rows if row["phase"] == "warm"]
        warm[0]["iteration"] = 1
        self.write_rows()
        with self.assertRaisesRegex(ValueError, "duplicate warm"):
            baseline.validate(self.directory)

    def test_nondeterministic_cache_rejected(self):
        next(row for row in self.rows if row["phase"] == "warm")["hash"] = 10
        self.write_rows()
        with self.assertRaisesRegex(ValueError, "not deterministic"):
            baseline.validate(self.directory)

    def test_truncated_float_fixture_rejected(self):
        next(self.directory.glob("*.f32")).write_bytes(b"short")
        with self.assertRaisesRegex(ValueError, "truncated fixture"):
            baseline.validate(self.directory)

    def test_changed_previous_output_rejected(self):
        previous = self.root / "previous"
        previous.mkdir()
        original = next(self.directory.glob("*.f32"))
        (previous / original.name).write_bytes(b"different")
        with self.assertRaisesRegex(ValueError, "previous exact output differs"):
            baseline.validate(self.directory, previous)

    def test_missing_marker_rejected(self):
        (self.directory / "COMPLETE").unlink()
        with self.assertRaisesRegex(ValueError, "completion marker"):
            baseline.validate(self.directory)

    def test_invalid_csv_schema_rejected(self):
        (self.directory / "events.csv").write_text("wrong,header\n", encoding="ascii")
        with self.assertRaisesRegex(ValueError, "CSV schema"):
            baseline.validate(self.directory)

    def test_timeout_preserves_failed_report(self):
        output = self.root / "timeout"
        with patch.object(baseline.subprocess, "run", side_effect=subprocess.TimeoutExpired("native", 900)) as run:
            report = baseline.execute(Path(__file__), output, 900)
        self.assertEqual(report["status"], "timeout")
        self.assertEqual(run.call_args.kwargs["timeout"], 900)
        self.assertEqual(run.call_args.args[0][-2:], ["--timeout-seconds", "900"])
        self.assertEqual(json.loads((output / "report.json").read_text())["status"], "timeout")
        self.assertFalse((output / "fixtures/COMPLETE").exists())

    def test_nonzero_native_exit_preserves_failure(self):
        with patch.object(baseline.subprocess, "run", return_value=subprocess.CompletedProcess([], 7)):
            report = baseline.execute(Path(__file__), self.root / "failed", 900)
        self.assertEqual(report["status"], "failed")
        self.assertEqual(report["returncode"], 7)

    def test_existing_output_is_never_overwritten(self):
        with self.assertRaises(FileExistsError):
            baseline.execute(Path(__file__), self.directory, 900)
        self.assertEqual((self.directory / "COMPLETE").read_text(), "complete")

    def test_invalid_timeout_rejected_without_output(self):
        for seconds in (0, -1, 86401):
            with self.assertRaisesRegex(ValueError, "1 to 86400"):
                baseline.execute(Path(__file__), self.root / "invalid", seconds)
        self.assertFalse((self.root / "invalid").exists())


if __name__ == "__main__":
    unittest.main()
