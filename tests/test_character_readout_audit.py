from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from tools import character_readout_audit as audit


class ReadoutAuditTests(unittest.TestCase):
    def test_exposure_ratio_and_nonpositive_missingness(self):
        self.assertEqual(audit.ev_change(.18, .36), 1.)
        self.assertEqual(audit.ev_change(.36, .18), -1.)
        for before, after in ((0, 0), (-1, 1), (1, 0)):
            self.assertIsNone(audit.ev_change(before, after))
        for value in (float("nan"), float("inf")):
            with self.assertRaises(ValueError):
                audit.ev_change(value, 1.)

    def test_stage_statistics_keep_missing_samples_explicit(self):
        rows = [{stage: {"Y_D65": value} for stage in
                 ("exposed", "toned", "chroma_mapped", "density_mapped", "output")}
                for value in (0., .18, 1.)]
        rows[1]["toned"]["Y_D65"] = .36
        result = audit.summaries(rows)["exposed_to_toned"]
        self.assertEqual(result["valid_samples"], 2)
        self.assertEqual(result["undefined_samples"], 1)
        self.assertEqual(result["ev_min_median_max"], [0., .5, 1.])

    def test_empty_and_duplicate_inputs_fail_before_output(self):
        with patch.object(audit.research_storage, "validate_output") as output:
            for paths in ([], [Path("a"), Path("a")]):
                with self.assertRaises(ValueError):
                    audit.run(Path("not-created"), paths)
            output.assert_not_called()

    def test_failed_replay_does_not_publish_a_successful_report(self):
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "new"
            with patch.object(audit.research_storage, "validate_output", return_value=output), \
                    patch.object(audit.baseline, "AcesView"), \
                    patch.object(audit, "ColorMetrology"), \
                    patch.object(audit, "audit_case", side_effect=ValueError("stale trace")):
                with self.assertRaisesRegex(ValueError, "stale trace"):
                    audit.run(output, [Path("case.json")])
            self.assertFalse(output.exists())


if __name__ == "__main__":
    unittest.main()
