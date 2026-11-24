import copy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "cpp_engine/tools"))
import grain_candidate_cost as cost
from grain_baseline import GEOMETRIES


def report():
    return {"status": "complete", "rows": 344, "threads": {"opencv": 1, "openmp": 1},
            "fixture_sha256": {str(i): "old" for i in range(24)}, "peak_working_bytes_cumulative": 10000000,
            "cases": [{"width": w, "height": h, "chroma": c,
                       "cold_p95_ms": 100.0, "warm_p95_ms": 100.0}
                      for w, h in GEOMETRIES for c in (0.0, 0.18)]}


class GrainCandidateCostTests(unittest.TestCase):
    def test_changed_appearance_is_not_reported_as_exact_parity(self):
        old, new = report(), report()
        new["fixture_sha256"]["0"] = "changed"
        before = copy.deepcopy(old)
        result = cost.compare(new, old)
        self.assertTrue(result["cost_passed"])
        self.assertFalse(result["unchanged_extraction_comparison"]["passed"])
        self.assertFalse(result["unchanged_extraction_comparison"]["exact_fixtures"])
        self.assertEqual(old, before)

    def test_original_cost_limits_remain_fixed(self):
        old, new = report(), report()
        new["cases"][0]["warm_p95_ms"] = 105.0001
        self.assertFalse(cost.compare(new, old)["cost_passed"])
        new = report()
        new["peak_working_bytes_cumulative"] += 2 * 1024 * 1024 + 1
        self.assertFalse(cost.compare(new, old)["cost_passed"])

    def test_partial_candidate_is_rejected(self):
        new = report()
        new["status"] = "failed"
        with self.assertRaises(ValueError):
            cost.compare(new, report())
