"""NUM-02 focused backend and pilot safety checks, not full color qualification."""

import json
from pathlib import Path
import sys
import time
from types import SimpleNamespace

import numpy as np
import pytest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "cpp_engine/experiments"))
import spectral_qp as qp
import spectral_qp_pilot as pilot


def small_operator():
    return np.eye(5)[[0, 2, 4]]


@pytest.mark.parametrize("xyz", [[.2, .4, .6], [0, 0, 0], [1, 1, 1], [.5, .5, .5]])
def test_analytical_small_qp(xyz):
    workspace = qp.Workspace(small_operator())
    result = workspace.solve(xyz)
    qp.validate_result(workspace, xyz, result)
    expected = np.interp(np.arange(5), [0, 2, 4], xyz)
    np.testing.assert_allclose(result["spectrum"], expected, rtol=0, atol=1e-8)
    assert abs(result["diagnostics"]["first_difference_energy"]-np.sum(np.diff(expected)**2)) < 1e-10


def test_fixed_state_after_other_patch():
    workspace = qp.Workspace(small_operator())
    first = workspace.solve([.2, .4, .6])
    workspace.solve([.9, .01, .8])
    repeated = workspace.solve([.2, .4, .6])
    np.testing.assert_allclose(first["spectrum"], repeated["spectrum"], rtol=0, atol=1e-8)
    assert workspace.solver.settings.adaptive_rho_interval == 25
    assert workspace.solver.settings.max_iter == 20000


def test_matrix_matches_original_energy_and_sparse_structure():
    c = np.ones((3, 471))
    p, a = qp.matrices(c)
    assert p.nnz == 1411 and a.shape == (474, 471)
    r = np.linspace(0, .8, 471)
    assert abs(.5*r @ p @ r-np.sum(np.diff(r)**2)) < 1e-12


@pytest.mark.parametrize("c", [np.zeros((2, 5)), np.ones((3, 2)), np.full((3, 5), np.nan)])
def test_operator_domain_validation(c):
    with pytest.raises(ValueError):
        qp.Workspace(c)


def test_reject_inaccurate_and_independently_bad_kkt():
    for status in (2, 3, 7):
        with pytest.raises(ValueError, match="not fully solved"):
            qp.require_valid(dict(success=False, solver_status=status, message="not solved"))
    with pytest.raises(ValueError, match="KKT"):
        qp.require_valid(dict(success=True, solver_status=1,
                             diagnostics=dict(stationarity_abs_max=1e-7, complementarity_abs_max=0)))
    workspace = qp.Workspace(small_operator())
    result = workspace.solve([.2, .4, .6])
    result["dual"][3] += 1
    with pytest.raises(ValueError, match="KKT"):
        qp.validate_result(workspace, [.2, .4, .6], result)


def test_compact_pilot_is_fixed_and_covers_both_domains():
    fixture = ROOT / "cpp_engine/tests/fixtures/portra_400_sensitivity_v0.json"
    cache = ROOT / "cpp_engine/out/build/cie-spectral-cache"
    baseline = ROOT / "cpp_engine/out/build/col01a-benchmark.json"
    if not baseline.is_file():
        pytest.skip("Verified research inputs required")
    _, samples, scenarios, _, _ = pilot.reference.prepare(fixture, cache, baseline)
    cases = pilot.pilot_cases(samples, scenarios)
    assert len(cases) == 48
    assert sum(c["variant"] == "known_light" for c in cases) == 36
    assert sum(c["variant"] == "flat" for c in cases) == 6
    assert sum(c["variant"] == "assumed_D50" for c in cases) == 6
    assert len({c["id"] for c in cases}) == 48
    assert any(c.get("sample_id") == "bump_390_30" for c in cases)


def test_raw_failure_flushed_before_validation(tmp_path):
    class Failed:
        def call(self, task):
            return dict(success=False, solver_status=7, message="max iterations")
    reports = pilot.reference.Reports(tmp_path / "failure")
    result = pilot.checked_call(Failed(), None, reports, {"kind": "qp"})
    with pytest.raises(ValueError):
        qp.require_valid(result)
    reports.finish({"status": "failed"})
    assert json.loads((reports.path / "cases.jsonl").read_text())["solver_status"] == 7


def test_hard_timeout_and_absolute_deadline():
    class Connection:
        def send(self, task):
            pass
        def poll(self, seconds):
            assert 0 < seconds <= 10
            return False
    worker = pilot.Worker(time.monotonic()+30)
    worker.connection = Connection()
    with pytest.raises(TimeoutError, match="Hard 10-second"):
        worker.call(None)
    worker.deadline = time.monotonic()-1
    with pytest.raises(TimeoutError, match="One-hour"):
        worker.call(None)


def test_spawned_worker_no_app_imports_and_cleanup():
    with pilot.Worker(time.monotonic()+30) as worker:
        assert worker.ready["baseline_peak_bytes"] > 0
        result = worker.call(("setup", {"small": small_operator()}))
        assert "error" not in result
        result = worker.call(("solve", ("small", np.array([.2, .4, .6]))))
        assert result["success"] and result["incremental_peak_bytes"] >= 0
        process = worker.process
    assert not process.is_alive()


def test_failure_report_and_exclusive_outputs(tmp_path):
    output = tmp_path / "run"
    args = ["missing", "missing", "missing", str(output), "--b2", "missing",
            "--reference-b3", "missing", "--wheels", str(tmp_path)]
    assert pilot.main(args) == 1
    report = json.loads((output / "report.json").read_text())
    assert report["status"] == "failed" and report["accuracy_gate_pass"] is None
    assert report["decision"] == "no_N2_no_runtime_integration"
    assert report["completed_solves"] == 0
    assert (output / "completion.json").is_file()
    before = (output / "report.json").read_bytes()
    assert pilot.main(args) == 1
    assert (output / "report.json").read_bytes() == before


def test_n1b_changes_only_correction_count_and_keeps_default_isolated():
    original = dict(qp.SETTINGS)
    candidate = qp.configuration_settings("n1b_six_corrections")
    assert candidate == {**original, "polish_refine_iter": 6}
    candidate["eps_abs"] = 1
    assert qp.SETTINGS == original
    assert qp.configuration_settings("n1") == original
    assert qp.configuration_settings("n1b_unpolished_control") == {**original, "polishing": False}
    with pytest.raises(ValueError, match="Unknown"):
        qp.configuration_settings("try_another_setting")


def test_effective_settings_capture_and_original_defaults():
    original = qp.Workspace(small_operator())
    candidate = qp.Workspace(small_operator(), "n1b_six_corrections")
    assert original.effective_settings["polish_refine_iter"] == 3
    assert candidate.effective_settings == {**original.effective_settings, "polish_refine_iter": 6}
    assert candidate.effective_settings["sigma"] == 1e-6
    assert candidate.effective_settings["delta"] == 1e-6
    json.dumps(candidate.effective_settings, allow_nan=False)


@pytest.mark.parametrize("residual,accepted", [(1e-10, True), (1.4299179039254513e-10, False)])
def test_observed_precision_rejection_boundary(residual, accepted):
    result = dict(success=True, solver_status=1, diagnostics=dict(
        stationarity_abs_max=residual, complementarity_abs_max=0))
    if accepted:
        qp.require_valid(result)
    else:
        with pytest.raises(ValueError, match="KKT"):
            qp.require_valid(result)


def test_candidate_configuration_reaches_spawned_worker():
    with pilot.Worker(time.monotonic()+30, "n1b_six_corrections") as worker:
        result = worker.call(("setup", {"small": small_operator()}))
        assert result["configuration"] == "n1b_six_corrections"
        assert result["effective_initial_settings"]["small"]["polish_refine_iter"] == 6


def test_n1b_report_retains_partial_failure_and_original_gate(tmp_path, monkeypatch):
    monkeypatch.setattr(pilot, "environment", lambda _: {})
    monkeypatch.setattr(pilot, "verify_prior_n1", lambda *args: (_ for _ in ()).throw(ValueError("prior mismatch")))
    output = tmp_path / "candidate"
    args = ["missing", "missing", "missing", str(output), "--b2", "missing",
            "--reference-b3", "missing", "--wheels", str(tmp_path), "--prior-n1", "missing"]
    assert pilot.main(args, configuration="n1b_six_corrections") == 1
    report = json.loads((output / "report.json").read_text())
    assert report["experiment"] == "num02_n1b"
    assert report["settings"] == {**qp.SETTINGS, "polish_refine_iter": 6}
    assert report["gates"] == pilot.GATES
    assert report["status"] == "failed" and report["error"]["detail"] == "prior mismatch"
    assert report["completed_solves"] == 0


def test_unpolished_control_cannot_satisfy_candidate_gates(tmp_path, monkeypatch):
    c = small_operator()
    p, a = qp.matrices(c)

    class ControlWorker:
        def __init__(self, deadline, configuration):
            assert configuration == "n1b_unpolished_control"
            self.ready = {}
        def __enter__(self):
            return self
        def __exit__(self, *args):
            pass
        def call(self, task):
            if task[0] == "setup":
                return {"setup_seconds": {"D50": 0}}
            return dict(success=True, solver_status=1, spectrum=[.2]*5, dual=[1.]*8)

    monkeypatch.setattr(pilot, "Worker", ControlWorker)
    cases = [dict(id=f"case_{i}", xyz=np.full(3, .2)) for i in range(5)]
    reports = pilot.Reports(tmp_path / "control")
    report = {"completed_solves": 0}
    pilot.run_control(cases, {"D50": c}, {"D50": (p, a)}, reports, report, time.monotonic()+1)
    reports.finish(report)
    assert report["completed_solves"] == 0
    assert report["unpolished_control"]["completed_solves"] == 5
    assert all(not r["independent_kkt_pass"] for r in report["unpolished_control"]["results"])


def test_n1b_rejects_missing_prior_evidence(tmp_path):
    with pytest.raises(ValueError, match="preserved N1"):
        pilot.verify_prior_n1(None, {})


def test_stale_polish_status_is_not_treated_as_current_attempt(monkeypatch):
    workspace = qp.Workspace(small_operator(), "n1b_six_corrections")
    fields = {name: 0. for name in ("prim_res", "dual_res", "obj_val", "setup_time",
                                   "solve_time", "update_time", "polish_time", "run_time")}
    info = SimpleNamespace(status_val=7, status="maximum iterations reached", iter=20000,
                           status_polish=1, rho_updates=0, **fields)
    raw = SimpleNamespace(info=info, x=np.full(5, .5), y=np.zeros(8))
    monkeypatch.setattr(workspace.solver, "solve", lambda **kwargs: raw)
    result = workspace.solve([.5]*3)
    assert result["polish_status"] == 1  # Raw value retained for audit.
    assert result["polish_attempted"] is False
    assert result["success"] is False
