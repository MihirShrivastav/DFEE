"""Offline COL-01A tests. CIE integration tests use a separately verified cache."""

import importlib.util
import json
import os
from pathlib import Path
import subprocess

import numpy as np
import pytest

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("film_record_benchmark", ROOT / "cpp_engine/experiments/film_record_benchmark.py")
bench = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(bench)
FIXTURE = ROOT / "cpp_engine/tests/fixtures/portra_400_sensitivity_v0.json"
CACHE = ROOT / "cpp_engine/out/build/cie-spectral-cache"
PDF = ROOT / "cpp_engine/out/build/portra400-e4050-reference.pdf"


@pytest.fixture
def cie():
    if not all((CACHE/name).is_file() for name in bench.CIE_FILES):
        pytest.skip("Run the explicit CIE fetch command to enable source integration tests")
    return bench.load_cie(CACHE)[0]


def test_fixture_reproduces_reviewed_pdf():
    if not PDF.is_file():
        pytest.skip("Reviewed PDF is not bundled")
    assert bench.extract_sensitivity(PDF) == bench.read_json(FIXTURE)
    coarse = bench.extract_sensitivity(PDF, subdivisions=128)
    exact = bench.read_json(FIXTURE)
    for record in ("red", "green", "blue"):
        a = np.asarray(coarse["records"][record]["samples_nm_log10_sensitivity"])
        b = np.asarray(exact["records"][record]["samples_nm_log10_sensitivity"])
        np.testing.assert_allclose(a, b, rtol=0, atol=1e-4)


def test_support_and_tails():
    fixture = bench.read_json(FIXTURE)
    zero = bench.sensitivity_table(fixture, "zero_outside_plot")
    decay = bench.sensitivity_table(fixture, "endpoint_decay_20nm")
    assert np.isfinite(zero).all() and (zero >= 0).all()
    assert np.isfinite(decay).all() and (decay > 0).all()
    for c, name in enumerate(("red", "green", "blue")):
        points = np.asarray(fixture["records"][name]["samples_nm_log10_sensitivity"])
        mask = (bench.WAVELENGTHS >= points[0, 0]) & (bench.WAVELENGTHS <= points[-1, 0])
        np.testing.assert_array_equal(zero[mask, c], decay[mask, c])
        assert np.all(zero[~mask, c] == 0)
        assert abs(bench.WAVELENGTHS[np.argmax(zero[:, c])] - (650, 550, 440)[c]) < 50


def test_reject_invalid_evidence(tmp_path):
    path = tmp_path/"wrong.pdf"; path.write_bytes(b"not the reviewed PDF")
    with pytest.raises(ValueError):
        bench.extract_sensitivity(path)
    fixture = bench.read_json(FIXTURE)
    fixture["source_sha256"] = "0"*64
    with pytest.raises(ValueError):
        bench.sensitivity_table(fixture, "zero_outside_plot")
    fixture = bench.read_json(FIXTURE)
    fixture["records"]["red"]["samples_nm_log10_sensitivity"][0][1] = float("nan")
    with pytest.raises(ValueError):
        bench.sensitivity_table(fixture, "zero_outside_plot")
    with pytest.raises(ValueError):
        bench.sensitivity_table(bench.read_json(FIXTURE), "unknown")
    for name in bench.CIE_FILES:
        (tmp_path/name).write_text("bad", encoding="ascii")
    with pytest.raises(ValueError):
        bench.load_cie(tmp_path)


def test_no_output_overwrite_or_nonfinite_json(tmp_path):
    path = tmp_path/"report.json"
    bench.write_new_json(path, {"ok": True})
    before = path.read_bytes()
    with pytest.raises(FileExistsError):
        bench.write_new_json(path, {"ok": False})
    assert path.read_bytes() == before
    bad = tmp_path/"invalid.json"
    with pytest.raises(ValueError):
        bench.write_new_json(bad, {"value": float("nan")})
    assert not bad.exists()


def test_partial_write_cleanup_including_close_failure(tmp_path, monkeypatch):
    original_open = Path.open
    for fail_on_close in (False, True):
        path = tmp_path / f"partial_{fail_on_close}.json"

        class FailingWriter:
            def __init__(self, stream):
                self.stream = stream

            def __enter__(self):
                return self

            def write(self, payload):
                self.stream.write(payload[:4])
                if not fail_on_close:
                    raise OSError("simulated write failure")

            def __exit__(self, *args):
                self.stream.close()
                if fail_on_close:
                    raise OSError("simulated flush/close failure")

        def failing_open(target, *args, **kwargs):
            return FailingWriter(original_open(target, *args, **kwargs))

        with monkeypatch.context() as patch:
            patch.setattr(Path, "open", failing_open)
            with pytest.raises(OSError):
                bench.write_new_json(path, {"ok": True})
        assert not path.exists()


def test_corpus_split():
    spectra, rows = bench.corpus()
    assert len(rows) == len(spectra) == 92
    assert len({row["id"] for row in rows}) == len(rows)
    assert all(row["role"] == "heldout" for row in rows if row["family"] == "double_peak")
    assert len({row.tobytes() for row in spectra}) == len(spectra)
    assert {row["id"] for row in rows if row["role"] == "train"}.isdisjoint(row["id"] for row in rows if row["role"] == "heldout")


def test_projection_zero_gray_gain_and_illuminant(cie):
    sensitivity = bench.sensitivity_table(bench.read_json(FIXTURE), "zero_outside_plot")
    cmfs = cie["CIE_xyz_1931_2deg.csv"]
    d50 = cie["CIE_std_illum_D50.csv"][:, 0]
    weights = d50/bench.integrate((d50*cmfs[:, 1])[None, :])[0]
    gains = np.array([bench.integrate((weights*sensitivity[:, c])[None, :])[0] for c in range(3)])
    gray = np.full((1, len(bench.WAVELENGTHS)), .18)
    x, y = bench.project(gray, d50, cmfs, sensitivity, gains)
    np.testing.assert_allclose(x, .18, atol=1e-12)
    np.testing.assert_allclose(y, .18, atol=1e-12)
    spectra, _ = bench.corpus()
    x, y = bench.project(spectra, d50, cmfs, sensitivity, gains)
    x2, y2 = bench.project(spectra*2, d50, cmfs, sensitivity, gains)
    np.testing.assert_allclose(x2, x*2, atol=1e-12)
    np.testing.assert_allclose(y2, y*2, atol=1e-12)
    x0, y0 = bench.project(spectra*0, d50, cmfs, sensitivity, gains)
    assert np.all(x0 == 0) and np.all(y0 == 0)
    xa, ya = bench.project(gray, cie["CIE_std_illum_A_1nm.csv"][:, 0], cmfs, sensitivity, gains)
    np.testing.assert_allclose(xa, .18, atol=1e-12)
    assert np.max(np.abs(ya-.18)) > .01


def test_fit_constraints_and_score(cie):
    report = bench.run_benchmark(FIXTURE, CACHE)
    matrix = np.asarray(report["candidate_matrix"])
    assert np.isfinite(matrix).all() and (matrix >= 0).all()
    np.testing.assert_allclose(matrix.sum(axis=1), 1, atol=1e-8)
    assert len(report["scenarios"]) == 6
    assert report["coupling"] == 0
    assert report["calibration_status"] == "model_derived_not_measured_film"
    score = bench.score(np.array([[-1., -1., -1.]]), np.ones((1, 3)), np.eye(3))
    assert score["nonpositive_predictions"] == 3
    assert score["aggregate"]["median_ev"] > 10
    assert report == bench.run_benchmark(FIXTURE, CACHE)


@pytest.fixture(scope="module")
def native_assay():
    build = ROOT / "cpp_engine/out/build/windows-msvc-vcpkg"
    executable = Path(os.environ.get("DFEE_RECORD_ASSAY", build / "Release/dfee_record_matrix_assay.exe"))
    if not executable.is_file() or not all((CACHE/name).is_file() for name in bench.CIE_FILES):
        pytest.skip("Build native assay and fetch CIE cache to enable native contract tests")
    environment = os.environ.copy()
    bins = (build / "vcpkg_installed/x64-windows/bin", build / "vcpkg_installed/x64-windows/debug/bin")
    environment["PATH"] = os.pathsep.join(str(path) for path in bins) + os.pathsep + environment.get("PATH", "")
    return executable, environment, bench.run_benchmark(FIXTURE, CACHE)


def invoke_native(assay, source, destination):
    executable, environment, _ = assay
    return subprocess.run([str(executable), str(source), str(destination)], env=environment,
                          capture_output=True, text=True, timeout=30)


def test_native_assay_views_and_no_overwrite(native_assay, tmp_path):
    source, destination = tmp_path / "benchmark.json", tmp_path / "assay.json"
    bench.write_new_json(source, native_assay[2])
    result = invoke_native(native_assay, source, destination)
    assert result.returncode == 0, result.stderr
    report = bench.read_json(destination)
    assert not report["desktop_enabled"] and not report["profile_written"]
    assert report["heldout_record_count"] == 48 * 3
    assert len(report["stage_order"]) == 3
    assert len(report["samples"]) == 92
    for row in report["samples"]:
        for key in ("identity_density_diagnostic_neutral", "candidate_density_diagnostic_neutral",
                    "spectral_reference_density_diagnostic_neutral"):
            values = np.asarray(row[key])
            assert values.shape == (3, 3) and np.isfinite(values).all()
    before = destination.read_bytes()
    assert invoke_native(native_assay, source, destination).returncode != 0
    assert destination.read_bytes() == before
    repeat = tmp_path / "assay-repeat.json"
    assert invoke_native(native_assay, source, repeat).returncode == 0
    assert repeat.read_bytes() == before


@pytest.mark.parametrize("case", ["schema", "negative_reference", "negative_matrix", "vector_shape", "no_heldout"])
def test_native_rejects_invalid_contract(native_assay, tmp_path, case):
    data = json.loads(json.dumps(native_assay[2]))
    if case == "schema":
        data["schema_version"] = 999
    elif case == "negative_reference":
        data["samples"][0]["reference_records_nominal"][0] = -1
    elif case == "negative_matrix":
        data["candidate_matrix"][0] = [-.1, .1, 1]
    elif case == "vector_shape":
        data["samples"][0]["input_prophoto_d50"] = [1, 1]
    else:
        for row in data["samples"]:
            row["role"] = "train"
    source, destination = tmp_path / "invalid.json", tmp_path / "must-not-exist.json"
    bench.write_new_json(source, data)
    result = invoke_native(native_assay, source, destination)
    assert result.returncode != 0
    assert not destination.exists()
    assert json.loads(result.stderr.splitlines()[-1])["status"] == "error"
