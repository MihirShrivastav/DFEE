"""Final N1c qualification. One fixed candidate; failure parks this recovery route."""

import time
STARTED = time.perf_counter()

import argparse
import hashlib
import importlib
import importlib.metadata
import logging
import os
from pathlib import Path
import platform
import sys

import numpy as np

import clarabel_spectral_qp as backend
import spectral_qp_pilot as pilot

IMPORT_SECONDS = time.perf_counter()-STARTED
PRIOR_SHA = "10bb3d373a5cad5c46158d6c85fcc9c416340995d176d1d9a8b0be1b7ece0b30"


def environment(wheels):
    directory = Path(__file__).parent
    locks = [directory / name for name in
             ("requirements-spectral-qp-win-py313.txt", "requirements-clarabel-qp-win-py313.txt")]
    allowed, versions = set(), {}
    for lock in locks:
        for line in lock.read_text().splitlines():
            if " --hash=sha256:" not in line:
                continue
            requirement, digest = line.split(" --hash=sha256:")
            name, version = requirement.split("==")
            actual = importlib.metadata.version(name)
            if actual != version:
                raise ValueError(f"Pinned research version mismatch: {name}")
            versions[name] = actual
            allowed.add(digest)
    artifacts = {p.name: pilot.reference.sha(p) for p in wheels.glob("*.whl")}
    if set(artifacts.values()) != allowed or len(artifacts) != len(allowed):
        raise ValueError("N1c wheel directory differs from hash locks")
    binary = importlib.import_module("clarabel.clarabel")
    return dict(python=sys.version, executable=sys.executable, platform=platform.platform(),
                cpu=platform.processor(), logical_cpus=os.cpu_count(), versions=versions,
                threads={name: os.environ.get(name) for name in pilot.THREADS},
                backend="clarabel/qdldl/float64", backend_sha256=pilot.reference.sha(binary.__file__),
                wheels=artifacts, locks={p.name: pilot.reference.sha(p) for p in locks},
                parent_import_seconds=IMPORT_SECONDS)


def verify_prior(path, current):
    reference = pilot.reference
    if reference.sha(path / "report.json") != PRIOR_SHA:
        raise ValueError("N1c requires the preserved N1b failure report")
    prior = reference.frozen.read_json(path / "report.json")
    if reference.sha(path / "cases.jsonl") != prior["cases_sha256"]:
        raise ValueError("Prior N1b cases hash mismatch")
    if prior["gates"] != pilot.GATES:
        raise ValueError("Independent cost/repeat/objective gates changed")
    if prior["environment"]["python"] != current["python"]:
        raise ValueError("Original Python build changed")
    for name, digest in prior["environment"]["wheels"].items():
        if current["wheels"].get(name) != digest:
            raise ValueError(f"Original wheel changed: {name}")
    return prior


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("fixture", "cache", "baseline", "output"):
        parser.add_argument(name, type=Path)
    for name in ("b2", "reference-b3", "prior-n1b", "wheels"):
        parser.add_argument(f"--{name}", required=True, type=Path)
    args = parser.parse_args(argv)
    logging.basicConfig(level=logging.INFO, format="%(message)s")
    for name in pilot.THREADS:
        os.environ[name] = "1"
    reference = pilot.reference
    try:
        reports = pilot.Reports(args.output)
    except OSError as error:
        logging.error("Cannot reserve output: %s", error)
        return 1
    started = time.monotonic()
    report = dict(schema_version=1, experiment="num02_n1c", configuration=backend.CONFIGURATION,
                  status="failed", completed_solves=0, completed_gain_solves=0,
                  numerical_gate_pass=False, efficiency_gate_pass=False, accuracy_gate_pass=None,
                  decision="park_recovery_no_N2_no_runtime", result_cache=False,
                  settings=backend.SETTINGS, gates=pilot.GATES, solve_cap_seconds=10., run_cap_seconds=3600.,
                  initialization="Clarabel default_start each solve; not inherited patch or source spectrum")
    code = 1
    try:
        reports.log("start", output=str(args.output), configuration=backend.CONFIGURATION)
        if reference.sha(reference.__file__) != pilot.REFERENCE_SHA:
            raise ValueError("Frozen reference source changed")
        report["environment"] = environment(args.wheels)
        prior = verify_prior(args.prior_n1b, report["environment"])
        report["prior_n1b_report_sha256"] = PRIOR_SHA
        report["implementation_sha256"] = reference.sha(__file__)
        report["backend_implementation_sha256"] = reference.sha(backend.__file__)
        report["shared_pilot_sha256"] = reference.sha(pilot.__file__)
        report["original_qp_helper_sha256"] = reference.sha(pilot.qp.__file__)
        prepared_at = time.perf_counter()
        spectra, samples, scenarios, _, provenance = reference.prepare(args.fixture, args.cache, args.baseline)
        intervals = reference.verify_b2(args.b2, scenarios, spectra, provenance)
        old = pilot.reference_objectives(args.reference_b3)
        d50 = scenarios[f"{reference.TAILS[0]}/D50"]["c"]
        for sample_id, row in old.items():
            index = next(i for i, s in enumerate(samples) if s["id"] == sample_id)
            reference.validate_spectrum(d50, d50 @ spectra[index], row["spectrum"])
        report.update(provenance=provenance, b2_report_sha256=reference.sha(args.b2 / "report.json"),
                      reference_b3_report_sha256=reference.sha(args.reference_b3 / "report.json"),
                      reference_loading_validation_seconds=time.perf_counter()-prepared_at)
        cases = pilot.pilot_cases(samples, scenarios)
        digest = hashlib.sha256(b"".join(case["id"].encode("ascii") + case["xyz"].astype("<f8").tobytes()
                                               for case in cases)).hexdigest()
        if digest != prior["pilot_input_sha256"]:
            raise ValueError("Fixed pilot inputs differ from N1b")
        report["pilot_input_sha256"] = digest
        operators = {light: scenarios[f"{reference.TAILS[0]}/{light}"]["c"] for light in reference.LIGHTS}
        report["operators_sha256"] = {name: reference.digest_array(c) for name, c in operators.items()}
        pilot.run_pilot(cases, operators, scenarios, intervals, old, reports, report,
                        started+3600., backend.CONFIGURATION)
        code = 0
    except (Exception, KeyboardInterrupt) as error:
        report.update(status="failed", decision="park_recovery_no_N2_no_runtime",
                      error=dict(type=type(error).__name__, detail=str(error)))
        logging.exception("Final recovery pilot stopped")
        reports.log("failure", **report["error"], completed_solves=report["completed_solves"])
    finally:
        report["elapsed_before_final_report_seconds"] = time.monotonic()-started
        reports.log("complete", status=report["status"], decision=report["decision"])
        reports.finish(report)
        reference.frozen.write_new_json(args.output / "completion.json", dict(
            end_to_end_seconds=time.perf_counter()-STARTED, report_io_seconds=reports.io_seconds,
            report_sha256=reference.sha(args.output / "report.json")))
    return code


if __name__ == "__main__":
    sys.exit(main())
