"""Focused COL-01B solver, provenance, domain and failure-report tests."""

import importlib.util
import json
from pathlib import Path
import sys
import time

import numpy as np
import pytest

ROOT = Path(__file__).resolve().parents[2]
EXPERIMENTS = ROOT / "cpp_engine/experiments"
sys.path.insert(0, str(EXPERIMENTS))
SPEC = importlib.util.spec_from_file_location("film_record_uncertainty", EXPERIMENTS / "film_record_uncertainty.py")
u = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = u
SPEC.loader.exec_module(u)
FIXTURE = ROOT / "cpp_engine/tests/fixtures/portra_400_sensitivity_v0.json"
CACHE = ROOT / "cpp_engine/out/build/cie-spectral-cache"
BASELINE = ROOT / "cpp_engine/out/build/col01a-benchmark.json"


@pytest.fixture(scope="module")
def prepared():
    if not BASELINE.is_file() or not all((CACHE / name).is_file() for name in u.frozen.CIE_FILES):
        pytest.skip("Frozen COL-01A report and verified CIE research cache required")
    return u.prepare(FIXTURE, CACHE, BASELINE)


def test_frozen_baselines_units_adaptation_and_all_scenarios(prepared):
    spectra, samples, scenarios, matrix, provenance = prepared
    assert len(samples) == 92 and len(scenarios) == 6
    assert provenance["baseline_scores_verified"]
    assert matrix.shape == (3, 3)
    for key, scenario in scenarios.items():
        for i in (0, 8, 35, 91):
            xyz = u.rgb_to_xyz(scenario["rgb"][i], scenario["c"])
            np.testing.assert_allclose(xyz, scenario["c"] @ spectra[i], rtol=0, atol=1e-14)
            np.testing.assert_allclose(u.rgb_to_xyz(scenario["rgb"][i]*4, scenario["c"], 4), xyz, rtol=0, atol=1e-14)
        nominal = scenarios[f"{key.split('/')[0]}/D50"]
        assumed = u.rgb_to_xyz(scenario["rgb"][8], nominal["c"])
        if key.endswith("/A"):
            assert np.max(np.abs(assumed - scenario["c"] @ spectra[8])) > .001
        np.testing.assert_allclose(scenario["f"] @ spectra.T, scenario["target"].T, rtol=0, atol=1e-12)


def test_pinned_inputs_and_cache_reject_corruption(tmp_path):
    bad = tmp_path / "fixture.json"
    bad.write_text("{}", encoding="ascii")
    with pytest.raises(ValueError, match="hash mismatch"):
        u.prepare(bad, CACHE, BASELINE)
    with pytest.raises(ValueError):
        u.assert_nested_close({"x": 1.1}, {"x": 1.0})


def test_small_lp_and_qp_explicit_bounded_equality():
    c = np.array([[1., 0, 0, 0, 0], [0, 0, 1., 0, 0], [0, 0, 0, 0, 1.]])
    xyz = np.array([.2, .4, .6])
    expected = np.linspace(.2, .6, 5)
    result = u.solve_task(("qp", c, xyz, None))
    assert result["success"], result
    u.validate_spectrum(c, xyz, result["spectrum"])
    np.testing.assert_allclose(result["spectrum"], expected, atol=1e-6)
    objective = np.array([0, 1., 0, 0, 0])
    low = u.solve_task(("lp", c, xyz, objective))
    high = u.solve_task(("lp", c, xyz, -objective))
    assert low["success"] and high["success"]
    assert low["spectrum"][1] == 0 and high["spectrum"][1] == 1


def test_full_grid_solver_smoke_and_source_interval(prepared):
    spectra, _, scenarios, _, _ = prepared
    s = scenarios["zero_outside_plot/D50"]
    xyz = s["c"] @ spectra[8]
    r = u.solve_task(("qp", s["c"], xyz, None))
    assert r["success"], r
    assert r["seconds"] < u.SOLVE_SECONDS
    u.validate_spectrum(s["c"], xyz, r["spectrum"])
    repeat = u.solve_task(("qp", s["c"], xyz, None))
    np.testing.assert_allclose(r["spectrum"], repeat["spectrum"], rtol=0, atol=1e-8)
    for record in range(3):
        lo = u.solve_task(("lp", s["c"], xyz, s["f"][record]))
        hi = u.solve_task(("lp", s["c"], xyz, -s["f"][record]))
        assert lo["success"] and hi["success"]
        values = s["f"][record] @ np.array([lo["spectrum"], spectra[8], r["spectrum"], hi["spectrum"]]).T
        assert values[0]-u.INTERVAL_TOL <= min(values[1:3])
        assert values[-1]+u.INTERVAL_TOL >= max(values[1:3])


def test_validation_rejects_nonfinite_bounds_and_equality():
    c = np.eye(3)
    for r in ([np.nan, 0, 0], [-1e-4, 0, 0], [1.01, 0, 0], [.1, .1, .1]):
        with pytest.raises(ValueError):
            u.validate_spectrum(c, np.zeros(3), r)
    for exposure in (0, -1, np.nan):
        with pytest.raises(ValueError):
            u.rgb_to_xyz(np.zeros(3), c, exposure)


def test_exclusive_finite_reports_and_partial_failure(tmp_path, monkeypatch):
    output = tmp_path / "run"
    monkeypatch.setattr(u, "prepare", lambda *args: (_ for _ in ()).throw(ValueError("deliberate failure")))
    args = ["b2", str(FIXTURE), str(CACHE), str(BASELINE), str(output)]
    assert u.main(args) == 1
    report = json.loads((output / "report.json").read_text())
    assert report["status"] == "failed" and report["completed_solves"] == 0
    assert report["error"]["detail"] == "deliberate failure"
    before = (output / "report.json").read_bytes()
    assert u.main(args) == 1
    assert (output / "report.json").read_bytes() == before
    reports = u.Reports(tmp_path / "finite")
    with pytest.raises(ValueError):
        reports.add({"bad": float("nan")})
    reports.finish({"status": "test"})


def test_unresolved_solver_failure_stops_and_preserves_diagnostic(tmp_path):
    class Failed:
        def call(self, task, remaining):
            return {"success": False, "solver_status": 2, "message": "infeasible", "spectrum": None}
    reports = u.Reports(tmp_path / "failed")
    with pytest.raises(RuntimeError, match="Unresolved solver failure"):
        u.checked_solve(Failed(), ("lp", np.eye(3), np.zeros(3), np.ones(3)), time.monotonic()+1, reports, {"kind": "lp"})
    reports.finish({"status": "failed"})
    assert json.loads((reports.path / "cases.jsonl").read_text())["solver_status"] == 2


def test_hard_worker_and_run_caps():
    class Connection:
        def send(self, task):
            pass
        def poll(self, seconds):
            assert seconds <= u.SOLVE_SECONDS
            return False
    solver = u.Solver()
    solver.connection = Connection()
    assert solver.call(None, 100)["solver_status"] == -2
    with pytest.raises(TimeoutError, match="One-hour"):
        solver.call(None, 0)


def test_b3_requires_valid_complete_b2(tmp_path, prepared):
    spectra, _, scenarios, _, provenance = prepared
    u.frozen.write_new_json(tmp_path / "report.json", {"stage": "b2", "status": "failed"})
    with pytest.raises(ValueError, match="complete valid B2"):
        u.verify_b2(tmp_path, scenarios, spectra, provenance)


def test_interval_bounds_are_componentwise():
    interval = np.array([[0, 1], [0, 2], [0, 3]])
    assert u.within_interval(np.array([.5, 1., 2.]), interval)
    assert not u.within_interval(np.array([.5, 2.1, 2.]), interval)


def test_gate_requires_all_known_lights_both_tails():
    def score(median, p95):
        row = {"median_ev": median, "p95_ev": p95, "max_ev": 2.}
        return {"aggregate": row, "per_record": [row]*3}
    scores = {f"{tail}/{light}": {"heldout": {"identity": score(1, 2), "known_light": score(.7, 1.9),
                                               "assumed_D50": score(.7, 1.9)}} for tail in u.TAILS for light in u.LIGHTS}
    assert u.gate(scores)[1]
    scores["endpoint_decay_20nm/A"]["heldout"]["known_light"] = score(1.01, 1.9)
    checks, passed = u.gate(scores)
    assert not passed and any(c["regressed_records"] for c in checks)
