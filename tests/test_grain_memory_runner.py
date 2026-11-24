import csv
import io
from pathlib import Path
import sys
import unittest
from argparse import Namespace
from contextlib import redirect_stdout
import json
import subprocess
import tempfile
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "cpp_engine/tools"))
import grain_memory as memory


class GrainMemoryContractTests(unittest.TestCase):
    def samples(self):
        return [dict(stage=stage, threads=2, private_bytes=10000000,
                     working_bytes=12000000, peak_working_bytes=15000000) for stage in memory.STAGES]

    def csv(self, samples):
        stream = io.StringIO()
        writer = csv.DictWriter(stream, fieldnames=memory.FIELDS)
        writer.writeheader()
        writer.writerows(samples)
        return stream.getvalue()

    def test_full_stages_and_comparison(self):
        samples = self.samples()
        self.assertEqual(memory.read_samples(self.csv(samples), 2), samples)
        self.assertTrue(memory.compare(samples, samples)["passed"])

    def test_memory_gate_boundary(self):
        old, new = self.samples(), self.samples()
        new[3]["private_bytes"] += 2 * 1024 * 1024
        self.assertTrue(memory.compare(old, new)["passed"])
        new[3]["private_bytes"] += 1
        self.assertFalse(memory.compare(old, new)["passed"])

    def test_missing_stage_or_thread_mismatch(self):
        samples = self.samples()
        with self.assertRaisesRegex(ValueError, "incomplete memory stages"):
            memory.read_samples(self.csv(samples[:-1]), 2)
        with self.assertRaisesRegex(ValueError, "thread count"):
            memory.read_samples(self.csv(samples), 1)

    def test_empty_measurement_or_schema_rejected(self):
        samples = self.samples()
        samples[1]["working_bytes"] = 0
        with self.assertRaisesRegex(ValueError, "missing process-memory"):
            memory.read_samples(self.csv(samples), 2)
        with self.assertRaisesRegex(ValueError, "CSV schema"):
            memory.read_samples("wrong,headers\n", 2)

    def test_mismatched_comparison_rejected(self):
        old, new = self.samples(), self.samples()
        new.reverse()
        with self.assertRaisesRegex(ValueError, "cases changed"):
            memory.compare(old, new)

    def test_timeout_preserves_partial_native_evidence(self):
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "timeout"
            args = Namespace(reference=Path(__file__), candidate=Path(__file__), output=output, timeout_seconds=900)
            error = subprocess.TimeoutExpired("native", 900, output=b"partial CSV\n", stderr=b"partial stderr\n")
            with patch.object(memory.argparse.ArgumentParser, "parse_args", return_value=args), \
                 patch.object(memory.subprocess, "run", side_effect=error), redirect_stdout(io.StringIO()):
                self.assertEqual(memory.main(), 1)
            self.assertEqual(json.loads((output / "report.json").read_text())["status"], "timeout")
            self.assertEqual((output / "reference-1.csv").read_text(), "partial CSV\n")
            self.assertEqual((output / "reference-1.stderr.log").read_text(), "partial stderr\n")


if __name__ == "__main__":
    unittest.main()
