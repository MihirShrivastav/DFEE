"""Run compact independent-material controls under tools/research_storage.py."""

import argparse
import hashlib
import json
import logging
from pathlib import Path
import subprocess
import time

REPO = Path(__file__).resolve().parents[1]
NATIVE = REPO / "cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_material_reference.exe"
PROFILES = [REPO / "profiles/experimental" / name for name in
            ("portra_400_independent_v1.yaml", "e100_independent_v1.yaml")]


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def validate_report(report):
    if report["schema"] != "dfee.independent-material-reference.v1":
        raise ValueError("Unexpected report schema")
    atlas = report["atlas"]
    if atlas["controls"] != 3977 or sum(atlas["record_status_counts"].values()) != 3977 * len(report["records"]):
        raise ValueError("Atlas accounting mismatch")
    for record in report["records"]:
        if len(record["neutral_samples"]) != 41 or len(record["neutral_windows"]) != 7:
            raise ValueError("Incomplete neutral descriptor")
        if sum(window["total"] for window in record["neutral_windows"]) != 41:
            raise ValueError("Window overlap or omitted boundary")
        for sample in record["neutral_samples"]:
            if (sample["support"] == "supported") != (sample["density"] is not None):
                raise ValueError("Unsupported density presented as valid")
        if record["zero_exposure"] != {"support": "unknown_zero_limit", "density": None, "slope_per_ev": None}:
            raise ValueError("Published zero limit must remain unknown")
    if report["perceptual_features"]["status"] != "unavailable":
        raise ValueError("No readout has been qualified")


def validate_e100_audit(report, audit):
    if audit["source_sha256"] != report["source_sha256"] or audit["page"] != 3:
        raise ValueError("E100 source identity/page mismatch")
    for record in report["records"]:
        if record["source_knots"] != audit["sampled_curves"][record["label"]]:
            raise ValueError("E100 profile differs from audited vector transcription")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--native", type=Path, default=NATIVE)
    parser.add_argument("--e100-audit", type=Path, help="Retained source-audit.json from the pinned extractor")
    args = parser.parse_args()
    output = args.output.resolve()
    if output.exists() or not output.is_relative_to(REPO / "test-outputs"):
        raise ValueError("Choose a new child of test-outputs")
    paths = [args.native.resolve(), *PROFILES, Path(__file__).resolve(),
             REPO / "cpp_engine/src/independent_material.cpp",
             REPO / "cpp_engine/include/dfee/independent_material.hpp",
             REPO / "cpp_engine/tools/dfee_material_reference.cpp"]
    if args.e100_audit:
        paths.append(args.e100_audit.resolve())
    e100_audit = json.loads(args.e100_audit.read_text()) if args.e100_audit else None
    before = {str(path.relative_to(REPO)) if path.is_relative_to(REPO) else str(path): digest(path) for path in paths}
    output.mkdir(parents=True)
    start = time.perf_counter()
    results = []
    for profile in PROFILES:
        destination = output / (profile.stem + ".json")
        logging.info("Evaluating %s -> %s", profile.name, destination)
        subprocess.run([str(args.native.resolve()), str(profile), str(destination)], check=True, cwd=REPO)
        report = json.loads(destination.read_text(encoding="utf-8"))
        validate_report(report)
        if e100_audit is not None and profile.stem == "e100_independent_v1":
            validate_e100_audit(report, e100_audit)
        results.append({"profile": profile.name, "report": destination.name,
                        "report_sha256": digest(destination), "atlas": report["atlas"]})
    after = {str(path.relative_to(REPO)) if path.is_relative_to(REPO) else str(path): digest(path) for path in paths}
    if before != after:
        raise RuntimeError("Control inputs or executable changed during the run")
    summary = {"schema": "dfee.material-control-session.v1", "inputs_sha256": before,
               "elapsed_seconds": time.perf_counter() - start, "results": results,
               "e100_vector_transcription": "verified_all_samples" if e100_audit is not None else "audit_not_provided",
               "decision": "accept_scoped_independent_numerical_controls_only",
               "limitations": ["authored off-neutral independent surrogate", "no camera mapping",
                               "no qualified photographic readout", "unknown zero and unsupported tails",
                               "no perceptual color or real-image acceptance claimed"]}
    (output / "summary.json").write_text(json.dumps(summary, indent=2) + "\n", encoding="ascii")
    print(json.dumps(summary, indent=2))


if __name__ == "__main__":
    logging.basicConfig(level=logging.INFO, format="%(levelname)s %(message)s")
    main()
