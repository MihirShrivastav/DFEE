"""Compare isolated legacy/candidate grain memory with one and two calling threads."""
import argparse
import csv
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import time

from grain_baseline import require, sha256


STAGES = ("startup", "warm_frames", "replacement_frames", "cache_only", "threads_joined")
FIELDS = ("stage", "threads", "private_bytes", "working_bytes", "peak_working_bytes")


def read_samples(text: str, threads: int) -> list[dict]:
    reader = csv.DictReader(io.StringIO(text))
    require(tuple(reader.fieldnames or ()) == FIELDS, "invalid memory CSV schema")
    rows = list(reader)
    require(tuple(row["stage"] for row in rows) == STAGES, "incomplete memory stages")
    for row in rows:
        require(None not in row and all(row[key] is not None for key in FIELDS), "malformed memory CSV row")
        for key in FIELDS[1:]:
            row[key] = int(row[key])
        require(row["threads"] == threads, "wrong calling-thread count")
        require(all(row[key] > 0 for key in FIELDS[2:]), "missing process-memory measurement")
    return rows


def compare(old: list[dict], new: list[dict]) -> dict:
    require(len(old) == len(new) == len(STAGES), "incomplete memory comparison")
    stages = []
    for before, after in zip(old, new):
        require(before["stage"] == after["stage"] and before["threads"] == after["threads"], "memory cases changed")
        growth = {key: after[key] - before[key] for key in FIELDS[2:]}
        stages.append({"stage": before["stage"], "growth_bytes": growth,
                       "passed": all(value <= 2 * 1024 * 1024 for value in growth.values())})
    return {"stages": stages, "passed": all(row["passed"] for row in stages),
            "limit_bytes": 2 * 1024 * 1024}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference", type=Path, required=True)
    parser.add_argument("--candidate", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--timeout-seconds", type=int, default=900)
    args = parser.parse_args()
    require(1 <= args.timeout_seconds <= 86400, "timeout must be 1..86400 seconds")
    binaries = {key: getattr(args, key).resolve(strict=True) for key in ("reference", "candidate")}
    args.output.mkdir(parents=True, exist_ok=False)
    report = {"schema": "dfee.grain-memory.v1", "status": "running", "cases": [],
              "binary_sha256": {key: sha256(path) for key, path in binaries.items()},
              "timeout_seconds": args.timeout_seconds}
    start = time.monotonic()
    try:
        for threads in (1, 2):
            samples = {}
            for key, binary in binaries.items():
                remaining = args.timeout_seconds - (time.monotonic() - start)
                require(remaining > 0, "memory audit wall deadline exhausted")
                result = subprocess.run([str(binary), str(threads)], capture_output=True, text=True,
                    timeout=remaining, check=False,
                    creationflags=subprocess.CREATE_NO_WINDOW if os.name == "nt" else 0,
                    env=dict(os.environ, DFEE_NATIVE_THREADS="1", OMP_NUM_THREADS="1", OMP_DYNAMIC="FALSE"))
                (args.output / f"{key}-{threads}.csv").write_text(result.stdout, encoding="ascii")
                (args.output / f"{key}-{threads}.stderr.log").write_text(result.stderr, encoding="utf-8")
                require(result.returncode == 0, f"{key}/{threads} failed: {result.returncode}")
                samples[key] = read_samples(result.stdout, threads)
            report["cases"].append({"threads": threads, "samples": samples,
                                    "comparison": compare(samples["reference"], samples["candidate"])})
        require(all(case["comparison"]["passed"] for case in report["cases"]), "memory growth exceeds fixed 2 MiB allowance")
        report["status"] = "complete"
    except (OSError, ValueError, subprocess.TimeoutExpired) as error:
        report["status"] = "timeout" if isinstance(error, subprocess.TimeoutExpired) else "failed"
        report["error"] = str(error)
        if isinstance(error, subprocess.TimeoutExpired):
            for suffix, partial in (("csv", error.stdout), ("stderr.log", error.stderr)):
                if partial is not None:
                    text = partial.decode("utf-8", errors="replace") if isinstance(partial, bytes) else partial
                    (args.output / f"{key}-{threads}.{suffix}").write_text(text, encoding="utf-8")
    finally:
        report["elapsed_seconds"] = time.monotonic() - start
        (args.output / "report.json").write_text(json.dumps(report, indent=2), encoding="ascii")
    print(json.dumps(report, indent=2))
    return 0 if report["status"] == "complete" else 1


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError) as error:
        print(f"FAILED: {error}", file=sys.stderr)
        raise SystemExit(1)
