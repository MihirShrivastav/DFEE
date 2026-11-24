"""Run and independently validate the fixed native TEX-01A baseline corpus."""
from __future__ import annotations

import argparse
import csv
import hashlib
import json
import math
import os
from pathlib import Path
import subprocess
import sys
import time


GEOMETRIES = ((512, 512), (2048, 2048), (2304, 2176), (4096, 3072))
EVENT_FIELDS = ("width", "height", "chroma", "pattern", "phase", "iteration", "ms", "hash", "peak_working_bytes")
REPO_ROOT = Path(__file__).resolve().parents[2]


def sha256(path: Path) -> str:
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def validate(directory: Path, previous: Path | None = None) -> dict:
    require((directory / "COMPLETE").is_file(), "native completion marker is missing")
    with (directory / "events.csv").open(newline="") as stream:
        reader = csv.DictReader(stream)
        require(tuple(reader.fieldnames or ()) == EVENT_FIELDS, "unexpected CSV schema")
        rows = list(reader)
    require(len(rows) == 344, f"expected 344 rows, got {len(rows)}")
    groups = {}
    for row in rows:
        require(None not in row and all(row[key] is not None for key in EVENT_FIELDS), "malformed CSV row")
        chroma = float(row["chroma"])
        # CSV may print the exact float32 representation of the .18 setting.
        require(chroma == 0 or math.isclose(chroma, 0.18, rel_tol=0, abs_tol=1e-7), "unexpected chroma setting")
        key = (int(row["width"]), int(row["height"]), 0.0 if chroma == 0 else 0.18)
        require(key[:2] in GEOMETRIES, "unexpected corpus geometry")
        require(row["phase"] in ("fixture", "cold", "warm"), "unexpected sample phase")
        require(math.isfinite(float(row["ms"])) and float(row["ms"]) >= 0, "invalid timing")
        require(0 <= int(row["hash"]) < 2**64, "invalid pixel hash")
        require(int(row["peak_working_bytes"]) >= 0, "invalid process memory observation")
        groups.setdefault(key, []).append(row)
    require(len(groups) == 8, "not all geometry/color cases completed")
    cases = []
    fixtures = {}
    for (width, height, chroma), samples in sorted(groups.items()):
        fixture_rows = [row for row in samples if row["phase"] == "fixture"]
        require(len(fixture_rows) == 3 and sorted(int(row["pattern"]) for row in fixture_rows) == [0, 1, 2],
                "missing or duplicate flat/ramp/texture fixture")
        case = {"width": width, "height": height, "chroma": chroma}
        for phase, count in (("cold", 10), ("warm", 30)):
            selected = [row for row in samples if row["phase"] == phase]
            require(len(selected) == count and sorted(int(row["iteration"]) for row in selected) == list(range(count)),
                    f"missing or duplicate {phase} iterations")
            require(all(row["pattern"] == "2" for row in selected), "timed input pattern changed")
            timings = sorted(float(row["ms"]) for row in selected)
            case[f"{phase}_p95_ms"] = timings[math.ceil(count * 0.95) - 1]
        cold = [row for row in samples if row["phase"] == "cold"]
        warm = [row for row in samples if row["phase"] == "warm"]
        last_cold = next(row for row in cold if row["iteration"] == "9")
        require(len({row["hash"] for row in cold}) == 10, "changed cold seeds did not produce distinct outputs")
        require(all(row["hash"] == last_cold["hash"] for row in warm), "warm cached output is not deterministic")
        for pattern in range(3):
            name = f"{width}x{height}-{'mono' if chroma == 0 else 'color'}-{pattern}.f32"
            path = directory / name
            require(path.stat().st_size == width * height * 3 * 4, f"truncated fixture: {name}")
            fixtures[name] = sha256(path)
        cases.append(case)
    require({path.name for path in directory.glob("*.f32")} == set(fixtures), "unexpected fixture files")
    matched = []
    if previous is not None:
        for path in sorted(previous.glob("*.f32")):
            require(path.name in fixtures, f"unknown previous fixture: {path.name}")
            require(sha256(path) == fixtures[path.name], f"previous exact output differs: {path.name}")
            matched.append(path.name)
        require(bool(matched), "no previous fixtures found for requested comparison")
    return {"cases": cases, "fixture_sha256": fixtures, "rows": len(rows),
            "previous_exact_matches": matched,
            "peak_working_bytes_cumulative": max(int(row["peak_working_bytes"]) for row in rows),
            "memory_scope": "process cumulative peak working set, not isolated field storage or per-case peak"}


def compare_reports(candidate: dict, reference: dict) -> dict:
    require(reference.get("status") == "complete" and reference.get("rows") == 344,
            "reference must be a complete validated baseline")
    require(candidate["threads"] == reference["threads"], "benchmark thread policy changed")
    require(len(reference["fixture_sha256"]) == 24, "reference fixture coverage is incomplete")
    cases = []
    old = {(c["width"], c["height"], c["chroma"]): c for c in reference["cases"]}
    require(len(old) == 8, "reference timing cases are incomplete")
    for case in candidate["cases"]:
        key = (case["width"], case["height"], case["chroma"])
        require(key in old, "benchmark geometry/color corpus changed")
        result = {"width": key[0], "height": key[1], "chroma": key[2]}
        for phase, ratio, extra in (("cold", 1.10, 5.0), ("warm", 1.05, 1.0)):
            before, after = old[key][f"{phase}_p95_ms"], case[f"{phase}_p95_ms"]
            require(math.isfinite(before) and before >= 0, "invalid reference timing")
            limit = max(before * ratio, before + extra)
            result[phase] = {"reference_p95_ms": before, "candidate_p95_ms": after,
                             "limit_ms": limit, "passed": after <= limit}
        cases.append(result)
    require(len(cases) == 8, "candidate timing cases are incomplete")
    exact = candidate["fixture_sha256"] == reference["fixture_sha256"]
    peak_growth = candidate["peak_working_bytes_cumulative"] - reference["peak_working_bytes_cumulative"]
    peak_pass = peak_growth <= 2 * 1024 * 1024
    return {"exact_fixtures": exact, "cases": cases, "cumulative_peak_growth_bytes": peak_growth,
            "cumulative_peak_pass": peak_pass,
            "passed": exact and peak_pass and all(c[phase]["passed"] for c in cases for phase in ("cold", "warm")),
            "memory_limitations": "cumulative process peak only; unique field, replacement and per-thread storage require separate checks"}


def execute(binary: Path, output: Path, timeout: int, previous: Path | None = None,
            reference_report: Path | None = None) -> dict:
    require(1 <= timeout <= 86400, "timeout must be from 1 to 86400 seconds")
    binary = binary.resolve(strict=True)
    if previous is not None:
        previous = previous.resolve(strict=True)
        require(previous.is_dir(), "previous fixture path must be a directory")
    reference = None
    if reference_report is not None:
        reference = json.loads(reference_report.read_text(encoding="ascii"))
        require(isinstance(reference, dict) and reference.get("status") == "complete", "reference report is not complete")
        require(all(key in reference for key in ("threads", "rows", "fixture_sha256", "cases", "peak_working_bytes_cumulative")),
                "reference report fields are missing")
    # Exclusive creation keeps old success and failure evidence intact.
    output.mkdir(parents=True, exist_ok=False)
    command = [str(binary), "--grain-baseline", str(output / "fixtures"), "--timeout-seconds", str(timeout)]
    report = {"schema": "dfee.grain-baseline.v1", "status": "running", "command": command,
              "timeout_seconds": timeout, "threads": {"opencv": 1, "openmp": 1},
              "binary_sha256": sha256(binary), "previous": str(previous) if previous else None,
              "reference_report_sha256": sha256(reference_report) if reference_report else None,
              "source_sha256": {name: sha256(REPO_ROOT / name) for name in (
                  "cpp_engine/src/renderer.cpp", "cpp_engine/include/dfee/renderer.hpp", "cpp_engine/include/dfee/solver.hpp",
                  "cpp_engine/tests/test_spatial.cpp", "cpp_engine/tools/grain_baseline.py")}}
    start = time.monotonic()
    env = dict(os.environ, DFEE_NATIVE_THREADS="1", OMP_NUM_THREADS="1", OMP_DYNAMIC="FALSE")
    try:
        (output / "report.json").write_text(json.dumps(report, indent=2), encoding="ascii")
        with (output / "stdout.log").open("w") as stdout, (output / "stderr.log").open("w") as stderr:
            result = subprocess.run(command, stdout=stdout, stderr=stderr, timeout=timeout, env=env,
                                    creationflags=subprocess.CREATE_NO_WINDOW if os.name == "nt" else 0, check=False)
        report["native_elapsed_seconds"] = time.monotonic() - start
        report["returncode"] = result.returncode
        require(result.returncode == 0, f"native assay failed with exit {result.returncode}; inspect stderr.log")
        report.update(validate(output / "fixtures", previous))
        if reference is not None:
            report["comparison"] = compare_reports(report, reference)
            require(report["comparison"]["passed"], "candidate did not pass fixed parity/timing/cumulative-memory gates")
        report["status"] = "complete"
    except (OSError, ValueError, KeyError, TypeError, subprocess.TimeoutExpired) as error:
        report["status"] = "timeout" if isinstance(error, subprocess.TimeoutExpired) else "failed"
        report["error"] = str(error)
    finally:
        report["total_elapsed_seconds"] = time.monotonic() - start
        (output / "report.json").write_text(json.dumps(report, indent=2, allow_nan=False), encoding="ascii")
    return report


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True, help="new directory; never overwrites prior evidence")
    parser.add_argument("--timeout-seconds", type=int, default=900)
    parser.add_argument("--compare-fixtures", type=Path, help="previous native fixture directory, including partial runs")
    parser.add_argument("--reference-report", type=Path, help="complete baseline report for unchanged extraction gates")
    args = parser.parse_args()
    try:
        report = execute(args.binary, args.output.resolve(), args.timeout_seconds, args.compare_fixtures, args.reference_report)
    except (OSError, ValueError) as error:
        print(f"FAILED: {error}", file=sys.stderr)
        return 1
    print(json.dumps(report, indent=2))
    return 0 if report["status"] == "complete" else 1


if __name__ == "__main__":
    raise SystemExit(main())
