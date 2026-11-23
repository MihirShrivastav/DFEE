"""NUM-02 N1 fixed pilot. Offline only; see spectral-qp-pilot-v1-contract.md."""

import argparse
import ctypes
import hashlib
import importlib.metadata
import json
import logging
import multiprocessing as mp
import os
from pathlib import Path
import platform
import sys
import time

IMPORT_STARTED = time.perf_counter()
import numpy as np
import scipy
from scipy.optimize import linprog
import osqp

import film_record_uncertainty as reference
import spectral_qp as qp
IMPORT_SECONDS = time.perf_counter() - IMPORT_STARTED

REFERENCE_SHA = "1045d903bb515957f23e53716492fbb2dc068410be697cb56772dc92c7a98340"
FAILED_SHA = "77e023bef3b8b86bd16dc9b55115428d57eade9f7187ee23cc45ad54314e9ff5"
PRIOR_N1_SHA = "fd1046cb93f3e61eece7b958f4c0c3a89629ae4eba7f086d69da4b8a2cb75b5e"
SAMPLE_IDS = ("neutral_0.02", "neutral_0.05", "neutral_0.18", "neutral_0.5", "neutral_0.9",
              "bump_390_12", "bump_390_30", "bump_390_65", "bump_710_12", "bump_550_30",
              "edge_620_10_-1", "double_630")
THREADS = ("OPENBLAS_NUM_THREADS", "OMP_NUM_THREADS", "MKL_NUM_THREADS")
GATES = dict(p95_seconds=.250, max_seconds=1., setup_seconds=1.,
             incremental_peak_bytes=256*1024**2, repeat_abs=1e-8,
             objective_excess=1e-8)


class Reports(reference.Reports):
    def __init__(self, output):
        self.io_seconds = 0.
        super().__init__(output)

    def log(self, name, **fields):
        started = time.perf_counter()
        super().log(name, **fields)
        self.io_seconds += time.perf_counter()-started

    def add(self, row):
        started = time.perf_counter()
        super().add(row)
        self.io_seconds += time.perf_counter()-started

    def finish(self, report):
        started = time.perf_counter()
        super().finish(report)
        self.io_seconds += time.perf_counter()-started


def memory():
    """OS high-water working set includes native factors, unlike tracemalloc."""
    if os.name == "nt":
        from ctypes import wintypes

        class Counters(ctypes.Structure):
            _fields_ = [("cb", wintypes.DWORD), ("PageFaultCount", wintypes.DWORD)] + [
                (name, ctypes.c_size_t) for name in ("PeakWorkingSetSize", "WorkingSetSize",
                "QuotaPeakPagedPoolUsage", "QuotaPagedPoolUsage", "QuotaPeakNonPagedPoolUsage",
                "QuotaNonPagedPoolUsage", "PagefileUsage", "PeakPagefileUsage")]

        kernel, psapi = ctypes.WinDLL("kernel32"), ctypes.WinDLL("psapi")
        kernel.GetCurrentProcess.restype = wintypes.HANDLE
        psapi.GetProcessMemoryInfo.argtypes = [wintypes.HANDLE, ctypes.POINTER(Counters), wintypes.DWORD]
        counters = Counters()
        counters.cb = ctypes.sizeof(counters)
        if not psapi.GetProcessMemoryInfo(kernel.GetCurrentProcess(), ctypes.byref(counters), counters.cb):
            raise ctypes.WinError()
        return int(counters.PeakWorkingSetSize)
    import resource
    peak = resource.getrusage(resource.RUSAGE_SELF).ru_maxrss
    return int(peak if sys.platform == "darwin" else peak*1024)


def worker(connection, configuration="n1"):
    backend = qp
    backend_import_started = time.perf_counter()
    if configuration == "n1c_clarabel":
        import clarabel_spectral_qp as backend
    backend_import_seconds = time.perf_counter()-backend_import_started
    workspaces = {}
    baseline = memory()
    connection.send(dict(event="ready", baseline_peak_bytes=baseline, import_seconds=IMPORT_SECONDS,
                         backend_import_seconds=backend_import_seconds,
                         entrypoint_import_seconds=getattr(sys.modules.get("__main__"), "IMPORT_SECONDS", None)))
    try:
        while True:
            task = connection.recv()
            if task is None:
                return
            kind, payload = task
            try:
                if kind == "setup":
                    workspaces = {name: backend.Workspace(c, configuration) for name, c in payload.items()}
                    result = {"setup_seconds": {name: w.setup_seconds for name, w in workspaces.items()},
                              "configuration": configuration,
                              "effective_initial_settings": {name: w.effective_settings for name, w in workspaces.items()}}
                elif kind == "solve":
                    light, xyz = payload
                    result = workspaces[light].solve(xyz)
                elif kind == "feasibility":
                    c, xyz = payload
                    start = time.perf_counter()
                    raw = linprog(np.zeros(c.shape[1]), A_eq=c, b_eq=xyz, bounds=(0, 1), method="highs",
                                  options={"time_limit": 10., "primal_feasibility_tolerance": 1e-9,
                                           "dual_feasibility_tolerance": 1e-9})
                    result = dict(status=int(raw.status), message=raw.message,
                                  spectrum=raw.x.tolist() if raw.success else None,
                                  seconds=time.perf_counter()-start)
                else:
                    raise ValueError(f"Unknown worker task: {kind}")
                result.update(peak_bytes=memory(), incremental_peak_bytes=max(0, memory()-baseline))
                connection.send(result)
            except Exception as error:
                connection.send(dict(error=type(error).__name__, message=str(error)))
    finally:
        connection.close()


class Worker:
    def __init__(self, deadline, configuration="n1"):
        self.deadline = deadline
        self.configuration = configuration

    def __enter__(self):
        started = time.perf_counter()
        context = mp.get_context("spawn")
        self.connection, child = context.Pipe()
        self.process = context.Process(target=worker, args=(child, self.configuration), daemon=True)
        self.process.start()
        child.close()
        try:
            if not self.connection.poll(min(30., max(0., self.deadline-time.monotonic()))):
                raise TimeoutError("Worker startup deadline")
            self.ready = self.connection.recv()
            self.ready["startup_seconds"] = time.perf_counter()-started
            return self
        except BaseException:
            self.__exit__()
            raise

    def call(self, task):
        remaining = self.deadline-time.monotonic()
        if remaining <= 0:
            raise TimeoutError("One-hour study cap reached")
        started = time.perf_counter()
        self.connection.send(task)
        if not self.connection.poll(min(10., remaining)):
            raise TimeoutError("Hard 10-second solve/run wall deadline")
        result = self.connection.recv()
        result["roundtrip_seconds"] = time.perf_counter()-started
        return result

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


def pilot_cases(samples, scenarios):
    index = {s["id"]: i for i, s in enumerate(samples)}
    cases = []
    for light in reference.LIGHTS:
        scenario = scenarios[f"{reference.TAILS[0]}/{light}"]
        for sample_id in SAMPLE_IDS:
            i = index[sample_id]
            cases.append(dict(id=f"known/{light}/{sample_id}", light=light, source_light=light,
                              sample_id=sample_id, index=i, variant="known_light",
                              xyz=reference.rgb_to_xyz(scenario["rgb"][i], scenario["c"])))
        for level in (0., 1e-8):
            cases.append(dict(id=f"flat/{light}/{level}", light=light, source_light=light,
                              level=level, variant="flat", xyz=scenario["c"] @ np.full(471, level)))
    d50 = scenarios[f"{reference.TAILS[0]}/D50"]
    for light in ("D65", "A"):
        scenario = scenarios[f"{reference.TAILS[0]}/{light}"]
        for sample_id in ("bump_390_30", "bump_710_12", "double_630"):
            i = index[sample_id]
            cases.append(dict(id=f"assumed/{light}/{sample_id}", light="D50", source_light=light,
                              sample_id=sample_id, index=i, variant="assumed_D50",
                              xyz=reference.rgb_to_xyz(scenario["rgb"][i], d50["c"])))
    if len(cases) != 48 or len({c["id"] for c in cases}) != 48:
        raise ValueError("Pilot identity/coverage mismatch")
    return cases


def reference_objectives(path):
    if reference.sha(path / "report.json") != FAILED_SHA:
        raise ValueError("Stopped B3 report hash mismatch")
    report = reference.frozen.read_json(path / "report.json")
    if reference.sha(path / "cases.jsonl") != report["cases_sha256"]:
        raise ValueError("Stopped B3 cases hash mismatch")
    rows = [json.loads(line) for line in (path / "cases.jsonl").read_text().splitlines()]
    successful = [r for r in rows if r["kind"] == "qp" and r["success"]]
    if len(successful) != 6:
        raise ValueError("Expected exactly six saved reference successes")
    return {r["sample_id"]: dict(objective=float(np.sum(np.diff(r["spectrum"])**2)),
                                spectrum=r["spectrum"]) for r in successful}


def environment(wheels):
    versions = {name: importlib.metadata.version(name) for name in
                ("numpy", "scipy", "osqp", "jinja2", "markupsafe", "joblib", "setuptools")}
    if (np.__version__, scipy.__version__, osqp.__version__) != ("2.5.1", "1.16.1", "1.1.3"):
        raise ValueError("Use pinned isolated NUM-02 environment")
    lock = Path(__file__).with_name("requirements-spectral-qp-win-py313.txt")
    # pip verifies the lock at install time; retain hashes of exact wheel artifacts and backend.
    artifacts = sorted(wheels.glob("*.whl"))
    if not artifacts:
        raise ValueError("Pinned wheel artifact directory is required")
    allowed = set()
    for line in lock.read_text().splitlines():
        if "--hash=sha256:" in line:
            allowed.add(line.split("--hash=sha256:")[1].strip())
    wheel_hashes = {p.name: reference.sha(p) for p in artifacts}
    if not set(wheel_hashes.values()).issubset(allowed) or len(wheel_hashes) != len(allowed):
        raise ValueError("Wheel artifacts differ from research lock")
    import osqp.ext_builtin as binary
    return dict(python=sys.version, executable=sys.executable, platform=platform.platform(),
                cpu=platform.processor(), logical_cpus=os.cpu_count(), versions=versions,
                threads={name: os.environ.get(name) for name in THREADS}, backend="builtin/direct/float64",
                backend_sha256=reference.sha(binary.__file__), wheels=wheel_hashes,
                requirements_sha256=reference.sha(lock), parent_import_seconds=IMPORT_SECONDS)


def checked_call(worker, task, reports, context):
    try:
        result = worker.call(task)
    except Exception as error:
        reports.add({**context, "error": type(error).__name__, "message": str(error)})
        raise
    reports.add({**context, **result})
    if "error" in result:
        raise RuntimeError(f"Worker failed: {result}")
    return result


def check_records(case, r, scenarios, intervals):
    for tail in reference.TAILS:
        model = scenarios[f"{tail}/{case['light']}"]
        records = model["f"] @ r
        if not np.isfinite(records).all() or np.any(records < 0):
            raise ValueError("Nonfinite/negative film record (no clipping permitted)")
        if case["variant"] == "known_light":
            if not reference.within_interval(records, intervals[(f"{tail}/{case['source_light']}", case["index"])]):
                raise ValueError("Known-light records outside B2 interval")
        if case.get("level") == 0 and np.max(np.abs(records)) > 1e-6:
            raise ValueError("Zero response exceeds original absolute tolerance")


def evaluate(case, result, operators, matrices, configuration="n1"):
    c = operators[case["light"]]
    p, a = matrices[case["light"]]
    if configuration == "n1c_clarabel":
        import clarabel_spectral_qp as backend
        if not result["success"]:
            backend.require_valid(result)
        result["diagnostics"] = backend.diagnostics(c, case["xyz"], p, result["spectrum"], result["dual"])
        backend.require_valid(result)
        return np.asarray(result["spectrum"])
    if not result["success"]:
        qp.require_valid(result)
    result["diagnostics"] = qp.diagnostics(c, case["xyz"], p, a, result["spectrum"], result["dual"])
    qp.require_valid(result)
    return np.asarray(result["spectrum"])


def run_control(cases, operators, matrices, reports, report, deadline):
    started = time.perf_counter()
    report["unpolished_control"] = dict(completed_solves=0, results=[])
    control = report["unpolished_control"]
    with Worker(deadline, "n1b_unpolished_control") as solver:
        control["worker"] = solver.ready
        control["setup"] = checked_call(solver, ("setup", {"D50": operators["D50"]}), reports,
                                        {"kind": "control_setup"})
        for case in cases[:5]:
            result = checked_call(solver, ("solve", ("D50", case["xyz"])), reports,
                                  {"kind": "unpolished_control_qp", "id": case["id"], "xyz": case["xyz"].tolist()})
            if not result["success"]:
                qp.require_valid(result)
            diagnostics = qp.diagnostics(operators["D50"], case["xyz"], *matrices["D50"],
                                         result["spectrum"], result["dual"])
            row = dict(id=case["id"], **diagnostics,
                       independent_kkt_pass=diagnostics["stationarity_abs_max"] <= qp.KKT_TOL
                       and diagnostics["complementarity_abs_max"] <= qp.KKT_TOL)
            control["results"].append(row)
            control["completed_solves"] += 1
            reports.add(dict(kind="control_validation", **row))
    control["elapsed_seconds"] = time.perf_counter()-started


def verify_prior_n1(path, current_environment):
    if path is None or reference.sha(path / "report.json") != PRIOR_N1_SHA:
        raise ValueError("N1b requires the preserved N1 failure report")
    prior = reference.frozen.read_json(path / "report.json")
    if reference.sha(path / "cases.jsonl") != prior["cases_sha256"]:
        raise ValueError("Prior N1 cases hash mismatch")
    for field in ("wheels", "backend_sha256", "requirements_sha256", "versions", "python"):
        if prior["environment"][field] != current_environment[field]:
            raise ValueError(f"N1b environment differs from N1: {field}")
    if prior["settings"] != qp.SETTINGS or prior["gates"] != GATES:
        raise ValueError("Original N1 settings/gates changed")
    return dict(report_sha256=PRIOR_N1_SHA, cases_sha256=prior["cases_sha256"],
                implementation_sha256=prior["implementation_sha256"],
                backend_implementation_sha256=prior["backend_implementation_sha256"])


def run_pilot(cases, operators, scenarios, intervals, old, reports, report, deadline, configuration="n1"):
    matrices = {name: qp.matrices(c) for name, c in operators.items()}
    # Feasibility is a separate domain test, not inferred from QP convergence.
    with Worker(deadline, configuration) as solver:
        report["feasibility_worker"] = solver.ready
        small = np.eye(5)[[0, 2, 4]]
        checked_call(solver, ("setup", {"analytical": small}), reports, {"kind": "analytical_setup"})
        p, a = qp.matrices(small)
        for xyz in (np.array([.2, .4, .6]), np.zeros(3), np.ones(3), np.full(3, .5)):
            result = checked_call(solver, ("solve", ("analytical", xyz)), reports,
                                  {"kind": "analytical_qp", "xyz": xyz.tolist()})
            evaluate(dict(light="analytical", xyz=xyz), result, {"analytical": small},
                     {"analytical": (p, a)}, configuration)
            expected = np.interp(np.arange(5), [0, 2, 4], xyz)
            if np.max(np.abs(result["spectrum"]-expected)) > GATES["repeat_abs"]:
                raise ValueError("Analytical small-QP solution mismatch")
            if abs(result["diagnostics"]["first_difference_energy"]-np.sum(np.diff(expected)**2)) > qp.KKT_TOL:
                raise ValueError("Analytical small-QP objective mismatch")
        report["analytical_checks_pass"] = True
        infeasible = []
        for case in cases:
            if case["variant"] != "assumed_D50":
                continue
            result = checked_call(solver, ("feasibility", (operators["D50"], case["xyz"])), reports,
                                  {"kind": "feasibility", "id": case["id"], "xyz": case["xyz"].tolist()})
            if result["status"] == 2:
                infeasible.append(case["id"])
            elif result["status"] == 0:
                reference.validate_spectrum(operators["D50"], case["xyz"], result["spectrum"])
            else:
                raise ValueError("Unresolved assumed-light LP feasibility")
        report["infeasible_assumed_inputs"] = infeasible
        if infeasible:
            raise ValueError("Assumed-light domain infeasibility; full sweep not authorized")

    if configuration == "n1b_six_corrections":
        run_control(cases, operators, matrices, reports, report, deadline)
    controls = {row["id"]: row for row in report.get("unpolished_control", {}).get("results", [])}

    first = {}
    durations, peaks = [], []
    report["passes"] = []
    for pass_index in range(3):
        with Worker(deadline, configuration) as solver:
            summary = {"pass": pass_index, **solver.ready}
            report["passes"].append(summary)
            setup = checked_call(solver, ("setup", operators), reports, {"kind": "setup", "pass": pass_index})
            summary.update(setup)
            if max(setup["setup_seconds"].values()) > GATES["setup_seconds"]:
                raise ValueError("Workspace setup efficiency gate failed")
            order = list(reversed(cases)) if pass_index == 1 else cases
            for case in order:
                start = time.perf_counter()
                context = {"kind": "qp", "pass": pass_index, "xyz": case["xyz"].tolist(),
                           **{k: v for k, v in case.items() if k != "xyz"}}
                result = checked_call(solver, ("solve", (case["light"], case["xyz"])), reports, context)
                r = evaluate(case, result, operators, matrices, configuration)
                if pass_index == 0 and case["id"] in controls:
                    controls[case["id"]]["candidate_stationarity_abs_max"] = result["diagnostics"]["stationarity_abs_max"]
                check_records(case, r, scenarios, intervals)
                objective = result["diagnostics"]["first_difference_energy"]
                if case["variant"] == "known_light" and case["light"] == "D50" and case["sample_id"] in old:
                    if objective > old[case["sample_id"]]["objective"] + GATES["objective_excess"]:
                        raise ValueError("Objective worse than saved reference")
                repeat = 0. if pass_index == 0 else float(np.max(np.abs(r-first[case["id"]])))
                if repeat > GATES["repeat_abs"]:
                    raise ValueError("Fresh-worker/order repeatability gate failed")
                if pass_index == 0:
                    first[case["id"]] = r
                duration = time.perf_counter()-start
                durations.append(duration)
                peaks.append(result["incremental_peak_bytes"])
                reports.add({**context, "kind": "validation", **result["diagnostics"],
                             "repeat_abs_max": repeat, "evaluation_seconds": duration})
                report["completed_solves"] += 1
                if duration > GATES["max_seconds"] or peaks[-1] > GATES["incremental_peak_bytes"]:
                    raise ValueError("Evaluation time/memory efficiency gate failed")
            # Fresh, cache-free repeat and known scalar exposure check for all 48 inputs.
            # Fourth solve is not needed: the first solve already supplies the reference.
            for case in cases:
                c = operators[case["light"]]
                rgb = np.linalg.solve(reference.frozen.PROPHOTO_TO_XYZ, reference.adaptation(c) @ case["xyz"])
                xyz = reference.rgb_to_xyz(rgb*4, c, 4)
                gain_case = {**case, "xyz": xyz}
                start = time.perf_counter()
                result = checked_call(solver, ("solve", (case["light"], xyz)), reports,
                                      {"kind": "gain_qp", "pass": pass_index, "id": case["id"], "xyz": xyz.tolist()})
                r = evaluate(gain_case, result, operators, matrices, configuration)
                check_records(gain_case, r, scenarios, intervals)
                errors = {}
                for tail in reference.TAILS:
                    f = scenarios[f"{tail}/{case['light']}"]["f"]
                    error = float(np.max(np.abs(4*(f @ r-f @ first[case["id"]]))))
                    errors[tail] = error
                    if error > GATES["repeat_abs"]:
                        raise ValueError("Explicit-gain gate failed")
                duration = time.perf_counter()-start
                durations.append(duration)
                peaks.append(result["incremental_peak_bytes"])
                reports.add(dict(kind="gain_validation", id=case["id"], **result["diagnostics"],
                                 gain_abs_max_by_tail=errors, pass_index=pass_index, evaluation_seconds=duration))
                report["completed_gain_solves"] += 1
                if duration > GATES["max_seconds"] or peaks[-1] > GATES["incremental_peak_bytes"]:
                    raise ValueError("Gain evaluation time/memory efficiency gate failed")
            reports.log("pass_complete", **summary)
    report["timings"] = dict(count=len(durations), minimum=float(np.min(durations)),
                             median=float(np.median(durations)), p95=float(np.percentile(durations, 95)),
                             maximum=float(np.max(durations)), total=float(np.sum(durations)))
    report["max_incremental_peak_bytes"] = max(peaks)
    if report["timings"]["p95"] > GATES["p95_seconds"]:
        raise ValueError("P95 efficiency gate failed")
    report.update(status="qualified", decision="N2_exact_reuse_study_permitted_not_runtime",
                  numerical_gate_pass=True, efficiency_gate_pass=True)


def main(argv=None, *, configuration="n1"):
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("fixture", "cache", "baseline", "output"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--b2", required=True, type=Path)
    parser.add_argument("--reference-b3", required=True, type=Path)
    parser.add_argument("--wheels", required=True, type=Path)
    if configuration != "n1":
        parser.add_argument("--prior-n1", required=True, type=Path)
    args = parser.parse_args(argv)
    logging.basicConfig(level=logging.INFO, format="%(message)s")
    for name in THREADS:
        os.environ[name] = "1"
    try:
        reports = Reports(args.output)
    except OSError as error:
        logging.error("Cannot reserve output: %s", error)
        return 1
    started = time.monotonic()
    report = dict(schema_version=1, experiment="num02_n1" if configuration == "n1" else "num02_n1b",
                  configuration=configuration, status="failed", completed_solves=0,
                  completed_gain_solves=0, numerical_gate_pass=False, efficiency_gate_pass=False,
                  accuracy_gate_pass=None, decision="no_N2_no_runtime_integration",
                  settings=qp.configuration_settings(configuration),
                  gates=GATES, solve_cap_seconds=10., run_cap_seconds=3600., result_cache=False)
    code = 1
    try:
        reports.log("start", output=str(args.output))
        if reference.sha(reference.__file__) != REFERENCE_SHA:
            raise ValueError("Frozen reference implementation hash mismatch")
        report["environment"] = environment(args.wheels)
        if configuration != "n1":
            report["prior_n1"] = verify_prior_n1(args.prior_n1, report["environment"])
        report["implementation_sha256"] = reference.sha(__file__)
        report["backend_implementation_sha256"] = reference.sha(qp.__file__)
        if configuration != "n1":
            report["entrypoint_sha256"] = reference.sha(Path(__file__).with_name("spectral_qp_refinement_pilot.py"))
        prepared_at = time.perf_counter()
        spectra, samples, scenarios, _, provenance = reference.prepare(args.fixture, args.cache, args.baseline)
        intervals = reference.verify_b2(args.b2, scenarios, spectra, provenance)
        old = reference_objectives(args.reference_b3)
        d50 = scenarios[f"{reference.TAILS[0]}/D50"]["c"]
        for sample_id, row in old.items():
            index = next(i for i, s in enumerate(samples) if s["id"] == sample_id)
            reference.validate_spectrum(d50, d50 @ spectra[index], row["spectrum"])
        report.update(provenance=provenance, b2_report_sha256=reference.sha(args.b2 / "report.json"),
                      reference_b3_sha256=FAILED_SHA,
                      reference_loading_validation_seconds=time.perf_counter()-prepared_at)
        operators = {light: scenarios[f"{reference.TAILS[0]}/{light}"]["c"] for light in reference.LIGHTS}
        report["operators_sha256"] = {light: reference.digest_array(c) for light, c in operators.items()}
        cases = pilot_cases(samples, scenarios)
        report["pilot_input_sha256"] = hashlib.sha256(b"".join(
            case["id"].encode("ascii")+case["xyz"].astype("<f8").tobytes() for case in cases)).hexdigest()
        run_pilot(cases, operators, scenarios, intervals, old, reports, report, started+3600., configuration)
        code = 0
    except (Exception, KeyboardInterrupt) as error:
        report["error"] = dict(type=type(error).__name__, detail=str(error))
        logging.exception("Pilot stopped")
        reports.log("failure", **report["error"], completed_solves=report["completed_solves"])
    finally:
        report["elapsed_before_final_report_seconds"] = time.monotonic()-started
        report["report_io_before_final_seconds"] = reports.io_seconds
        reports.log("complete", status=report["status"], decision=report["decision"])
        reports.finish(report)
        # Includes final serialization; stored separately to avoid self-referential timing.
        reference.frozen.write_new_json(args.output / "completion.json", dict(
            end_to_end_seconds=time.perf_counter()-IMPORT_STARTED, report_io_seconds=reports.io_seconds,
            report_sha256=reference.sha(args.output / "report.json")))
    return code


if __name__ == "__main__":
    sys.exit(main())
