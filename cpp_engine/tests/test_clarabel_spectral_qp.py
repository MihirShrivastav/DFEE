"""Final backend's formulation, raw logging, independent checks and isolation."""

import json
from pathlib import Path
import sys
import time
from types import SimpleNamespace

import numpy as np
import pytest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "cpp_engine/experiments"))
import clarabel_spectral_qp as backend
import clarabel_spectral_pilot as entry
import spectral_qp_pilot as pilot


def operator():
    return np.eye(5)[[0, 2, 4]]


def response(n=5):
    return dict(success=True, solver_status="Solved", message="Solved", spectrum=[.5]*n,
                dual=[0.]*(3+2*n), slack=[0.]*3+[.5]*(2*n))


def test_exact_matrix_cone_formulation_and_effective_settings():
    workspace = backend.Workspace(operator())
    expected = np.vstack([operator(), -np.eye(5), np.eye(5)])
    np.testing.assert_array_equal(workspace.a.toarray(), expected)
    assert workspace.a.shape == (13, 5)
    for name, value in backend.SETTINGS.items():
        assert workspace.effective_settings[name] == value
    json.dumps(workspace.effective_settings, allow_nan=False)
    with pytest.raises(ValueError, match="Only the fixed"):
        backend.Workspace(operator(), "a_different_solver")


def test_constant_interior_witness_has_exact_original_kkt():
    workspace = backend.Workspace(operator())
    result = response()
    result["diagnostics"] = backend.diagnostics(operator(), np.full(3, .5), workspace.p,
                                                result["spectrum"], result["dual"])
    backend.require_valid(result)
    assert result["diagnostics"]["stationarity_abs_max"] == 0
    assert result["diagnostics"]["complementarity_abs_max"] == 0


def test_opposing_bound_duals_cannot_hide_complementarity():
    workspace = backend.Workspace(operator())
    result = response()
    result["dual"] = [0.]*3+[1.]*10
    result["diagnostics"] = backend.diagnostics(operator(), np.full(3, .5), workspace.p,
                                                result["spectrum"], result["dual"])
    assert result["diagnostics"]["stationarity_abs_max"] == 0
    assert result["diagnostics"]["complementarity_abs_max"] == .5
    with pytest.raises(ValueError, match="KKT"):
        backend.require_valid(result)


@pytest.mark.parametrize("status", ["AlmostSolved", "MaxIterations", "MaxTime", "NumericalError", "InsufficientProgress"])
def test_only_fully_solved_is_accepted(status):
    with pytest.raises(ValueError, match="not fully solved"):
        backend.require_valid(dict(success=False, solver_status=status, message=status))


def test_dual_negativity_is_independently_rejected():
    result = response()
    result["diagnostics"] = dict(stationarity_abs_max=0, complementarity_abs_max=0, dual_negativity=1e-8)
    with pytest.raises(ValueError, match="KKT"):
        backend.require_valid(result)


@pytest.mark.parametrize("slack", [None, [0.], [float("nan")]*13])
def test_missing_nonfinite_or_wrong_shape_slack_rejected(slack):
    result = response()
    result["slack"] = slack
    result["diagnostics"] = dict(stationarity_abs_max=0, complementarity_abs_max=0, dual_negativity=0)
    with pytest.raises(ValueError, match="slack"):
        backend.require_valid(result)


def test_nonfinite_and_wrong_shape_duals_rejected():
    workspace = backend.Workspace(operator())
    for dual in (np.zeros(8), np.full(13, np.nan)):
        with pytest.raises(ValueError, match="duals"):
            backend.diagnostics(operator(), np.full(3, .5), workspace.p, np.full(5, .5), dual)


def test_update_reuses_structure_without_selecting_oracle_start(monkeypatch):
    workspace = backend.Workspace(operator())
    calls = []
    raw = SimpleNamespace(status=backend.clarabel.SolverStatus.Solved, iterations=5,
                          x=[.5]*5, z=[0.]*13, s=[0.]*3+[.5]*10,
                          solve_time=0., obj_val=0., obj_val_dual=0., r_prim=0., r_dual=0.)
    workspace.solver = SimpleNamespace(update=lambda **kw: calls.append(kw), solve=lambda: raw)
    result = workspace.solve([.5]*3)
    assert result["success"] and result["solver_status"] == "Solved"
    assert len(calls) == 1 and calls[0].keys() == {"b"}
    np.testing.assert_array_equal(calls[0]["b"], [.5]*3+[0.]*5+[1.]*5)


def test_spawned_worker_selects_fixed_clarabel_backend():
    with pilot.Worker(time.monotonic()+30, backend.CONFIGURATION) as worker:
        result = worker.call(("setup", {"small": operator()}))
        assert "error" not in result, result
        assert result["configuration"] == backend.CONFIGURATION
        assert result["effective_initial_settings"]["small"]["direct_solve_method"] == "qdldl"
        process = worker.process
    assert not process.is_alive()


def test_partial_failure_parks_recovery_and_reserves_output(tmp_path, monkeypatch):
    monkeypatch.setattr(entry, "environment", lambda _: (_ for _ in ()).throw(ValueError("wheel mismatch")))
    output = tmp_path / "failure"
    args = ["missing", "missing", "missing", str(output), "--b2", "missing",
            "--reference-b3", "missing", "--prior-n1b", "missing", "--wheels", str(tmp_path)]
    assert entry.main(args) == 1
    report = json.loads((output / "report.json").read_text())
    assert report["decision"] == "park_recovery_no_N2_no_runtime"
    assert report["accuracy_gate_pass"] is None
    assert report["completed_solves"] == 0 and report["settings"] == backend.SETTINGS
    assert report["gates"] == pilot.GATES
    before = (output / "report.json").read_bytes()
    assert entry.main(args) == 1
    assert (output / "report.json").read_bytes() == before


def test_environment_requires_exact_locked_artifacts(tmp_path):
    with pytest.raises(ValueError, match="wheel directory"):
        entry.environment(tmp_path)
