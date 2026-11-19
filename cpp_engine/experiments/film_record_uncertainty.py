"""COL-01B B2/B3 offline research, never a renderer or measured calibration.

See docs/research/film-record-uncertainty-v1-contract.md for CLI and schema.
"""

import argparse
import hashlib
import json
import logging
import multiprocessing as mp
import os
from pathlib import Path
import sys
import time

import numpy as np
import scipy
from scipy import sparse
from scipy.optimize import Bounds, LinearConstraint, linprog, minimize

import film_record_benchmark as frozen


TAILS = ("zero_outside_plot", "endpoint_decay_20nm")
LIGHTS = {"D50": "CIE_std_illum_D50.csv", "D65": "CIE_std_illum_D65.csv", "A": "CIE_std_illum_A_1nm.csv"}
BENCHMARK_SHA = "6823cfbc4c14ce5ffff645ab20e6d6418c7f02366f53e372615f34b48cc55515"
BASELINE_SHA = "721aa93c2bb483857b2ed48e2c55e61dc81c604207d9a18df3a2f86e51743033"
FIXTURE_SHA = "da6549af3b75a7b519daabede5f12c5d12c29a8491f84dbc64ae2b119cb87b97"
MENG_SOURCE = {"url": "https://raw.githubusercontent.com/colour-science/colour/v0.4.6/colour/recovery/meng2015.py",
               "sha256": "6e83c65bc4c1a325aa105462f9e6195a3ca553087b89e3664f22a375360638fb",
               "audit_date": "2026-11-19", "runtime_imported": False}
XYZ_TOL = 1e-6
BOUND_TOL = 1e-8
INTERVAL_TOL = 1e-6
SOLVE_SECONDS = 10.0
RUN_SECONDS = 3600.0
EXPECTED_SOLVES = 3312


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def digest_array(array):
    return hashlib.sha256(np.asarray(array).astype("<f8").tobytes()).hexdigest()


def operators(illuminant, cmfs, sensitivity, gains):
    """Exact frozen trapezoid weights and normalized energy, no photon factor."""
    weights = np.ones(len(frozen.WAVELENGTHS))
    weights[[0, -1]] = .5
    energy = illuminant / frozen.integrate((illuminant * cmfs[:, 1])[None])[0]
    return (cmfs * (energy * weights)[:, None]).T, (sensitivity * (energy * weights)[:, None] / gains).T


def adaptation(c):
    white = c @ np.ones(c.shape[1])
    pcs = frozen.PROPHOTO_TO_XYZ @ np.ones(3)
    return np.linalg.inv(frozen.BRADFORD) @ np.diag((frozen.BRADFORD @ pcs) / (frozen.BRADFORD @ white)) @ frozen.BRADFORD


def rgb_to_xyz(rgb, c, exposure=1.0):
    """Undo only the adaptation declared by c, with known scalar exposure."""
    if not np.isfinite(exposure) or exposure <= 0:
        raise ValueError("Known exposure must be finite and positive")
    rgb = np.asarray(rgb, dtype=float)
    if rgb.shape != (3,) or not np.isfinite(rgb).all():
        raise ValueError("RGB must be a finite colorimetric triple")
    return np.linalg.solve(adaptation(c), frozen.PROPHOTO_TO_XYZ @ (rgb / exposure))


def validate_spectrum(c, xyz, spectrum):
    r = np.asarray(spectrum, dtype=float)
    if r.shape != (c.shape[1],) or not np.isfinite(r).all():
        raise ValueError("Missing or nonfinite spectral witness")
    residual = float(np.max(np.abs(c @ r - xyz)))
    violation = float(max(0, -r.min(), r.max() - 1))
    if residual > XYZ_TOL or violation > BOUND_TOL:
        raise ValueError(f"Invalid witness: XYZ={residual}, bounds={violation}")
    return {"xyz_abs_max": residual, "bound_violation": violation,
            "first_difference_energy": float(np.sum(np.diff(r)**2)),
            "max_adjacent_step": float(np.max(np.abs(np.diff(r)))),
            "near_bound_samples": int(np.count_nonzero((r < 1e-7) | (r > 1-1e-7)))}


def solve_task(task):
    """Established SciPy solvers only; analytic gradient/Hessian are not a solver."""
    kind, c, xyz, objective = task
    started = time.monotonic()
    if kind == "lp":
        result = linprog(objective, A_eq=c, b_eq=xyz, bounds=(0, 1), method="highs",
                         options={"time_limit": SOLVE_SECONDS, "primal_feasibility_tolerance": 1e-9,
                                  "dual_feasibility_tolerance": 1e-9})
    elif kind == "qp":
        n = c.shape[1]
        difference = sparse.diags([-np.ones(n-1), np.ones(n-1)], [0, 1], shape=(n-1, n), format="csr")
        hessian = 2 * difference.T @ difference
        result = minimize(lambda r: float(np.sum(np.diff(r)**2)), np.full(n, .5),
                          jac=lambda r: hessian @ r, hess=lambda r: hessian,
                          method="trust-constr", bounds=Bounds(0, 1),
                          constraints=LinearConstraint(sparse.csr_matrix(c), xyz, xyz),
                          options={"gtol": 1e-10, "xtol": 1e-12, "barrier_tol": 1e-12,
                                   "maxiter": 500, "sparse_jacobian": True})
    else:
        raise ValueError("Unknown solve kind")
    elapsed = time.monotonic() - started
    output = {"solver_status": int(result.status), "success": bool(result.success),
              "message": str(result.message), "iterations": int(result.nit), "seconds": elapsed,
              "spectrum": None, "objective": None}
    if result.x is not None and np.isfinite(result.x).all():
        output["spectrum"] = result.x.tolist()
    if result.fun is not None and np.isfinite(result.fun):
        output["objective"] = float(result.fun)
    return output


def worker(connection):
    connection.send("ready")
    try:
        while True:
            task = connection.recv()
            if task is None:
                break
            try:
                connection.send(solve_task(task))
            except Exception as error:
                connection.send({"success": False, "solver_status": -1, "message": str(error), "spectrum": None})
    finally:
        connection.close()


class Solver:
    """One persistent subprocess: hard wall deadline, no hung native solver."""

    def __enter__(self):
        context = mp.get_context("spawn")
        self.connection, child = context.Pipe()
        self.process = context.Process(target=worker, args=(child,), daemon=True)
        self.process.start()
        child.close()
        if not self.connection.poll(30) or self.connection.recv() != "ready":
            self.__exit__(None, None, None)
            raise TimeoutError("Solver worker startup failed")
        return self

    def call(self, task, remaining):
        if remaining <= 0:
            raise TimeoutError("One-hour study cap reached")
        self.connection.send(task)
        if not self.connection.poll(min(SOLVE_SECONDS, remaining)):
            return {"success": False, "solver_status": -2, "message": "Hard solve/run wall deadline", "spectrum": None}
        return self.connection.recv()

    def __exit__(self, *args):
        if self.process.is_alive():
            try:
                self.connection.send(None)
            except (BrokenPipeError, EOFError, OSError):
                pass
            self.process.join(.2)
            if self.process.is_alive():
                self.process.terminate()
        self.process.join()
        self.connection.close()


class Reports:
    """Reserve an exclusive directory; append/flush diagnostics before validation."""

    def __init__(self, output):
        self.path = Path(output)
        self.path.mkdir()  # No parents, no overwrite, even if empty.
        self.cases = (self.path / "cases.jsonl").open("x", encoding="utf-8")
        self.events = (self.path / "events.jsonl").open("x", encoding="utf-8")

    def log(self, name, **fields):
        row = {"event": name, **fields}
        line = json.dumps(row, allow_nan=False)
        self.events.write(line + "\n")
        self.events.flush()
        logging.info(line)

    def add(self, row):
        self.cases.write(json.dumps(row, allow_nan=False) + "\n")
        self.cases.flush()

    def finish(self, report):
        self.cases.close()
        report["cases_sha256"] = sha(self.path / "cases.jsonl")
        try:
            frozen.write_new_json(self.path / "report.json", report)
        finally:
            self.events.close()


def assert_nested_close(actual, expected):
    if isinstance(expected, dict):
        if actual.keys() != expected.keys():
            raise ValueError("Frozen baseline score schema mismatch")
        for key in expected:
            assert_nested_close(actual[key], expected[key])
    elif isinstance(expected, list):
        if len(actual) != len(expected):
            raise ValueError("Frozen baseline length mismatch")
        for a, b in zip(actual, expected):
            assert_nested_close(a, b)
    elif isinstance(expected, (int, float)):
        if not np.isclose(actual, expected, rtol=0, atol=1e-10):
            raise ValueError("Frozen baseline score mismatch")
    elif actual != expected:
        raise ValueError("Frozen baseline mismatch")


def prepare(fixture_path, cache, baseline_path):
    for path, expected in ((frozen.__file__, BENCHMARK_SHA), (fixture_path, FIXTURE_SHA), (baseline_path, BASELINE_SHA)):
        if sha(path) != expected:
            raise ValueError(f"Frozen input hash mismatch: {path}")
    if (np.__version__, scipy.__version__) != ("2.5.1", "1.16.1"):
        raise ValueError("Use pinned research NumPy 2.5.1 / SciPy 1.16.1")
    baseline = frozen.read_json(baseline_path)
    fixture = frozen.read_json(fixture_path)
    data, manifest = frozen.load_cie(cache)
    spectra, samples = frozen.corpus()
    if len(samples) != 92 or digest_array(spectra) != baseline["corpus_sha256"]:
        raise ValueError("Frozen corpus mismatch")
    cmfs = data["CIE_xyz_1931_2deg.csv"]
    d50 = data[LIGHTS["D50"]][:, 0]
    nominal = frozen.sensitivity_table(fixture, TAILS[0])
    energy = d50 / frozen.integrate((d50 * cmfs[:, 1])[None])[0]
    gains = np.array([frozen.integrate((energy * nominal[:, j])[None])[0] for j in range(3)])
    np.testing.assert_allclose(gains, baseline["integration"]["reference_gains"], rtol=0, atol=1e-10)
    matrix = np.asarray(baseline["candidate_matrix"])
    if baseline["integration_decision"] != "reject_candidate_for_integration":
        raise ValueError("Expected frozen rejected matrix baseline")
    scenarios = {}
    heldout = np.array([s["role"] == "heldout" for s in samples])
    for tail in TAILS:
        sensitivity = frozen.sensitivity_table(fixture, tail)
        for light, filename in LIGHTS.items():
            illuminant = data[filename][:, 0]
            c, f = operators(illuminant, cmfs, sensitivity, gains)
            rgb, target = frozen.project(spectra, illuminant, cmfs, sensitivity, gains)
            np.testing.assert_allclose(spectra @ f.T, target, rtol=0, atol=1e-12)
            key = f"{tail}/{light}"
            for name, model in (("identity", np.eye(3)), ("constrained", matrix)):
                assert_nested_close(frozen.score(rgb[heldout], target[heldout], model), baseline["scenarios"][key]["heldout"][name])
                for family, scores in baseline["scenarios"][key]["families"].items():
                    mask = np.array([s["family"] == family and s["role"] != "train" for s in samples])
                    assert_nested_close(frozen.score(rgb[mask], target[mask], model), scores[name])
            scenarios[key] = {"c": c, "f": f, "rgb": rgb, "target": target}
    return spectra, samples, scenarios, matrix, {"benchmark_sha256": BENCHMARK_SHA, "baseline_sha256": BASELINE_SHA,
        "fixture_sha256": FIXTURE_SHA, "corpus_sha256": digest_array(spectra), "cie_sources": manifest,
        "reference_gains": gains.tolist(), "baseline_scores_verified": True,
        "numpy": np.__version__, "scipy": scipy.__version__, "python": sys.version,
        "comparator_source": MENG_SOURCE, "implementation_sha256": sha(__file__)}


def checked_solve(solver, task, deadline, reports, context):
    result = solver.call(task, deadline - time.monotonic())
    reports.add({**context, **result})
    if not result["success"]:
        raise RuntimeError(f"Unresolved solver failure: {context}: {result['message']}")
    diagnostics = validate_spectrum(task[1], task[2], result["spectrum"])
    reports.add({**context, "kind": "validation", **diagnostics})
    return np.asarray(result["spectrum"]), diagnostics


def run_b2(spectra, samples, scenarios, solver, reports, deadline, report):
    bounds = []
    metamer_pairs = 0
    count = 0
    max_residual = 0.0
    for key, scenario in scenarios.items():
        c, f = scenario["c"], scenario["f"]
        for index, (source, sample) in enumerate(zip(spectra, samples)):
            xyz = c @ source
            validate_spectrum(c, xyz, source)
            row = {"scenario": key, "sample": sample, "xyz": xyz.tolist(), "source_records": (f @ source).tolist(), "records": []}
            for record in range(3):
                witnesses, diagnostics = [], []
                for extreme, sign in (("min", 1), ("max", -1)):
                    context = {"kind": "lp", "scenario": key, "index": index, "sample_id": sample["id"], "record": record, "extreme": extreme}
                    r, diag = checked_solve(solver, ("lp", c, xyz, sign*f[record]), deadline, reports, context)
                    count += 1
                    report["completed_solves"] = count
                    witnesses.append(r)
                    diagnostics.append(diag)
                    max_residual = max(max_residual, diag["xyz_abs_max"])
                lo, hi = [float(f[record] @ r) for r in witnesses]
                source_value = float(f[record] @ source)
                if lo > hi + INTERVAL_TOL or not lo-INTERVAL_TOL <= source_value <= hi+INTERVAL_TOL:
                    raise ValueError("Known feasible source outside LP interval")
                discrepancy = float(np.max(np.abs(c @ witnesses[0] - c @ witnesses[1])))
                differing = hi-lo > 1e-6
                metamer_pairs += int(differing)
                row["records"].append({"record": record, "lower": lo, "upper": hi,
                    "ev_width": float(np.log2(max(hi, frozen.ERROR_FLOOR)/max(lo, frozen.ERROR_FLOOR))),
                    "source_inside": True, "pair_xyz_abs_max": discrepancy,
                    "differing_film_metamer": differing, "witness_diagnostics": diagnostics})
            bounds.append(row)
            reports.add({"kind": "interval", "index": index, **row})
            if index % 10 == 0:
                reports.log("progress", scenario=key, completed_solves=count)
    if count != EXPECTED_SOLVES or metamer_pairs == 0:
        raise ValueError("Incomplete envelope or no differing-film metamer pair")
    report.update(status="valid", completed_solves=count, differing_record_pairs=metamer_pairs,
                  max_xyz_residual=max_residual, intervals=bounds)


def verify_b2(path, scenarios, spectra, provenance):
    """Recheck every saved witness; do not trust a status string or interval alone."""
    path = Path(path)
    report = frozen.read_json(path / "report.json")
    if report.get("stage") != "b2" or report.get("status") != "valid" or report.get("completed_solves") != EXPECTED_SOLVES:
        raise ValueError("B3 requires a complete valid B2 report")
    for name in ("benchmark_sha256", "fixture_sha256", "corpus_sha256", "baseline_sha256", "implementation_sha256"):
        if report["provenance"][name] != provenance[name]:
            raise ValueError("B2 provenance mismatch")
    if report["cases_sha256"] != sha(path / "cases.jsonl"):
        raise ValueError("B2 cases hash mismatch")
    witnesses = {}
    with (path / "cases.jsonl").open(encoding="utf-8") as stream:
        for line in stream:
            row = json.loads(line)
            if row["kind"] != "lp":
                continue
            key, index = row["scenario"], row["index"]
            scenario = scenarios[key]
            if not row["success"]:
                raise ValueError("Failed B2 witness")
            r = np.asarray(row["spectrum"])
            validate_spectrum(scenario["c"], scenario["c"] @ spectra[index], r)
            identity = (key, index, row["record"], row["extreme"])
            if identity in witnesses:
                raise ValueError("Duplicate B2 witness")
            witnesses[identity] = float(scenario["f"][row["record"]] @ r)
    intervals = {}
    for key, scenario in scenarios.items():
        for index, source in enumerate(spectra):
            pair = np.array([[witnesses[(key, index, record, extreme)] for extreme in ("min", "max")] for record in range(3)])
            values = scenario["f"] @ source
            if np.any(pair[:, 0] > values + INTERVAL_TOL) or np.any(pair[:, 1] < values - INTERVAL_TOL):
                raise ValueError("B2 source interval mismatch")
            intervals[(key, index)] = pair
    if len(witnesses) != EXPECTED_SOLVES:
        raise ValueError("Incomplete B2 witness coverage")
    return intervals


def within_interval(values, interval):
    return bool(np.all(values >= interval[:, 0]-INTERVAL_TOL) and np.all(values <= interval[:, 1]+INTERVAL_TOL))


def grouped_scores(samples, rgb, target, matrix, predictions):
    groups = {role: np.array([s["role"] == role for s in samples]) for role in ("train", "heldout", "validation")}
    for family in sorted({s["family"] for s in samples}):
        groups[f"family/{family}/nontrain"] = np.array([s["family"] == family and s["role"] != "train" for s in samples])
        for role in ("train", "heldout", "validation"):
            groups[f"family/{family}/{role}"] = np.array([s["family"] == family and s["role"] == role for s in samples])
    output = {}
    for name, mask in groups.items():
        if not mask.any():
            continue
        output[name] = {"identity": frozen.score(rgb[mask], target[mask], np.eye(3)),
                        "rejected_matrix": frozen.score(rgb[mask], target[mask], matrix)}
        for variant, prediction in predictions.items():
            output[name][variant] = frozen.score(prediction[mask], target[mask], np.eye(3))
    return output


def gate(scores):
    checks = []
    for key, groups in scores.items():
        baseline = groups["heldout"]["identity"]["aggregate"]
        for variant in ("known_light", "assumed_D50"):
            candidate = groups["heldout"][variant]["aggregate"]
            d50 = key.endswith("/D50")
            required = d50 or variant == "known_light"
            median_limit = (.8 if d50 else 1) * baseline["median_ev"]
            passed = candidate["median_ev"] <= median_limit + 1e-10 and candidate["p95_ev"] <= baseline["p95_ev"] + 1e-10
            regressions = [i for i, (a, b) in enumerate(zip(groups["heldout"][variant]["per_record"], groups["heldout"]["identity"]["per_record"]))
                           if a["median_ev"] > b["median_ev"]+1e-10 or a["p95_ev"] > b["p95_ev"]+1e-10]
            checks.append({"scenario": key, "variant": variant, "required": required, "pass": bool(passed),
                           "median_limit_ev": median_limit, "p95_limit_ev": baseline["p95_ev"], "regressed_records": regressions})
    return checks, all(c["pass"] for c in checks if c["required"])


def special_checks(scenarios, solver, reports, deadline):
    results = []
    # Input is declared synthetic colorimetry, not the corpus spectrum as initialization.
    for key, scenario in scenarios.items():
        c, f = scenario["c"], scenario["f"]
        for variant in ("known_light", "assumed_D50"):
            model = scenario if variant == "known_light" else scenarios[f"{key.split('/')[0]}/D50"]
            model_c, model_f = model["c"], model["f"]
            for level in (0.0, 1e-8, .18):
                xyz = c @ np.full(c.shape[1], level)
                rgb = np.linalg.solve(frozen.PROPHOTO_TO_XYZ, adaptation(c) @ xyz)
                solutions = []
                for exposure in (1.0, 1.0, 4.0):
                    recovered_xyz = rgb_to_xyz(rgb * exposure, model_c, exposure)
                    r, _ = checked_solve(solver, ("qp", model_c, recovered_xyz, None), deadline, reports,
                                         {"kind": "special_qp", "scenario": key, "variant": variant, "level": level, "exposure": exposure})
                    solutions.append(r)
                repeat = float(np.max(np.abs(solutions[0]-solutions[1])))
                gain = float(np.max(np.abs(model_f @ solutions[0] * 4 - model_f @ solutions[2] * 4)))
                records = model_f @ solutions[0]
                if repeat > 1e-8 or gain > 1e-8 or not np.isfinite(records).all() or np.any(records < 0):
                    raise ValueError("Repeat/gain/finite special check failed")
                if level == 0 and np.max(np.abs(records)) > 1e-6:
                    raise ValueError("Zero response exceeds absolute XYZ-scale tolerance")
                results.append({"scenario": key, "variant": variant, "level": level, "repeat_max": repeat,
                                "external_gain_max": gain, "records": records.tolist(), "source_records": (f @ np.full(c.shape[1], level)).tolist()})
    return results


def run_b3(spectra, samples, scenarios, matrix, intervals, solver, reports, deadline, report):
    scores = {}
    count = 0
    for key, scenario in scenarios.items():
        predictions = {}
        for variant in ("known_light", "assumed_D50"):
            # Assumed-D50 never receives the true-light operator or unadapted XYZ.
            model = scenario if variant == "known_light" else scenarios[f"{key.split('/')[0]}/D50"]
            values = []
            for index, rgb in enumerate(scenario["rgb"]):
                xyz = rgb_to_xyz(rgb, model["c"])
                r, diag = checked_solve(solver, ("qp", model["c"], xyz, None), deadline, reports,
                    {"kind": "qp", "scenario": key, "variant": variant, "index": index, "sample_id": samples[index]["id"]})
                prediction = model["f"] @ r
                inside = within_interval(prediction, intervals[(key, index)])
                if not np.isfinite(prediction).all() or np.any(prediction < 0) or (variant == "known_light" and not inside):
                    raise ValueError("Invalid records or known-light recovery outside B2 envelope")
                reports.add({"kind": "prediction", "scenario": key, "variant": variant, "index": index,
                             "records": prediction.tolist(), "true_light_b2_inside": inside, "diagnostics": diag})
                values.append(prediction)
                count += 1
                report["completed_solves"] = count
                if index % 10 == 0:
                    reports.log("progress", scenario=key, variant=variant, completed_solves=count)
            predictions[variant] = np.asarray(values)
        scores[key] = grouped_scores(samples, scenario["rgb"], scenario["target"], matrix, predictions)
        report["scores"] = scores
    checks, passed = gate(scores)
    report.update(gate_checks=checks, accuracy_gate_pass=passed)
    report["special_checks"] = special_checks(scenarios, solver, reports, deadline)
    report.update(status="valid", decision="eligible_for_separate_native_patch_assay_not_runtime" if passed else "reject_comparator_no_runtime_integration")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", choices=("b2", "b3"))
    parser.add_argument("fixture", type=Path)
    parser.add_argument("cache", type=Path)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("output", type=Path, help="New directory; never reused or overwritten")
    parser.add_argument("--b2", type=Path, help="Complete B2 report directory, required for B3")
    args = parser.parse_args(argv)
    logging.basicConfig(level=logging.INFO, format="%(message)s")
    # Set before spawning; no changes to the service or user's installed packages.
    for name in ("OPENBLAS_NUM_THREADS", "OMP_NUM_THREADS", "MKL_NUM_THREADS"):
        os.environ[name] = "1"
    try:
        reports = Reports(args.output)
    except OSError as error:
        frozen.event("error", detail=str(error))
        return 1
    started = time.monotonic()
    report = {"schema_version": 1, "experiment": "col01b_uncertainty_v1", "stage": args.stage,
              "status": "failed", "completed_solves": 0, "accuracy_gate_pass": False,
              "decision": "no_runtime_integration", "solve_cap_seconds": SOLVE_SECONDS, "run_cap_seconds": RUN_SECONDS,
              "limitations": ["conditional discretized known-illuminant reflectance model, not a camera confidence interval",
                  "componentwise bounds need not be jointly attainable", "spiky LP spectra permitted; smoothness is a separate prior",
                  "no measured calibration, RAW spectral sensitivity, renderer, LED/mixed/emissive/HDR generalization",
                  "same benchmark is model selection, not independent confirmation"]}
    code = 1
    try:
        reports.log("start", stage=args.stage, output=str(args.output))
        spectra, samples, scenarios, matrix, provenance = prepare(args.fixture, args.cache, args.baseline)
        report["provenance"] = provenance
        intervals = None
        if args.stage == "b3":
            if args.b2 is None:
                raise ValueError("B3 requires --b2 valid report directory")
            intervals = verify_b2(args.b2, scenarios, spectra, provenance)
            report["b2_report_sha256"] = sha(args.b2 / "report.json")
        with Solver() as solver:
            if args.stage == "b2":
                run_b2(spectra, samples, scenarios, solver, reports, started + RUN_SECONDS, report)
            else:
                run_b3(spectra, samples, scenarios, matrix, intervals, solver, reports, started + RUN_SECONDS, report)
        code = 0
    except (Exception, KeyboardInterrupt) as error:
        report.update(status="failed", error={"type": type(error).__name__, "detail": str(error)}, decision="no_runtime_integration")
        reports.log("failure", **report["error"], completed_solves=report["completed_solves"])
    finally:
        report["elapsed_seconds"] = time.monotonic() - started
        reports.log("complete", status=report["status"], seconds=report["elapsed_seconds"], decision=report["decision"])
        reports.finish(report)
    return code


if __name__ == "__main__":
    sys.exit(main())
