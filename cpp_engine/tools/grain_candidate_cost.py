"""Compare TEX-01C cost only; intended grain appearance changes are NOT parity passes.

Run grain_baseline.py first for each complete corpus. This preserves its original
exact-parity verdict while separately checking unchanged timing/memory limits.
"""
import argparse
import json
from pathlib import Path

from grain_baseline import compare_reports, require, sha256


def compare(candidate, reference):
    require(candidate.get("status") == "complete" and candidate.get("rows") == 344,
            "candidate corpus must be complete")
    original = compare_reports(candidate, reference)
    changed = [name for name, digest in candidate["fixture_sha256"].items()
               if reference["fixture_sha256"].get(name) != digest]
    return {
        "scope": "cost only; appearance requires separate visual/functional acceptance",
        "unchanged_extraction_comparison": original,
        "changed_fixture_names": changed,
        "cost_passed": original["cumulative_peak_pass"] and all(
            case[phase]["passed"] for case in original["cases"] for phase in ("cold", "warm")),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--candidate", type=Path, required=True)
    parser.add_argument("--reference", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    result = compare(json.loads(args.candidate.read_text()), json.loads(args.reference.read_text()))
    result["report_sha256"] = {"candidate": sha256(args.candidate), "reference": sha256(args.reference)}
    with args.output.open("x", encoding="ascii") as stream:
        json.dump(result, stream, indent=2, allow_nan=False)
    print(json.dumps(result, indent=2))
    return 0 if result["cost_passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
