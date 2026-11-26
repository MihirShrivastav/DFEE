"""Isolated pinned spectral-table assay. Never imported by the native/app renderer."""

import argparse
import ast
import hashlib
import importlib.util
import json
import logging
import os
from pathlib import Path
import sys
import time
from types import SimpleNamespace

import numpy as np
import scipy

if str(Path(__file__).resolve().parents[1]) not in sys.path:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools import install_mapping_reference as dependency

REPO = dependency.REPO
CACHE = REPO / "cpp_engine/out/build/cie-spectral-cache"
FIXTURE = REPO / "cpp_engine/tests/fixtures/portra_400_sensitivity_v0.json"


def module(path, name):
    spec = importlib.util.spec_from_file_location(name, path)
    result = importlib.util.module_from_spec(spec)
    sys.modules[name] = result
    spec.loader.exec_module(result)
    return result


def selected_functions(path, names, namespace):
    """Execute intact function ASTs from verified upstream files; no package import."""
    tree = ast.parse(path.read_text(encoding="utf-8"))
    nodes = [node for node in tree.body if isinstance(node, ast.FunctionDef) and node.name in names]
    if {node.name for node in nodes} != set(names):
        raise ValueError("Pinned function selection mismatch")
    exec(compile(ast.Module(body=nodes, type_ignores=[]), str(path), "exec"), namespace)


def load_reference():
    from tools.install_film_research_venv import TARGET, ROOT, verify
    if Path(sys.prefix).resolve() != TARGET.resolve():
        raise RuntimeError("Run with the pinned film-reference-venv interpreter; no JIT fallback is allowed")
    verify()
    os.environ["NUMBA_CACHE_DIR"] = str(ROOT / "numba-cache")
    os.environ["NUMBA_NUM_THREADS"] = "8"
    if os.environ.get("NUMBA_DISABLE_JIT", "0") != "0":
        raise RuntimeError("This assay requires upstream JIT execution")
    sources = dependency.verify_sources()
    dependency.load_dependencies()
    import colour
    from opt_einsum import contract

    root = dependency.VENDOR / "src/spektrafilm"
    fast = module(root / "utils/fast_interp_lut.py", "dfee_upstream_fast_lut")
    shape = colour.SpectralShape(380, 780, 5)
    namespace = {"np": np, "colour": colour, "scipy": scipy, "contract": contract,
                 "SPECTRAL_SHAPE": shape,
                 "STANDARD_OBSERVER_CMFS": colour.MSDS_CMFS["CIE 1931 2 Degree Standard Observer"].copy().align(shape),
                 "apply_lut_cubic_2d": fast.apply_lut_cubic_2d}
    selected_functions(root / "model/illuminants.py", ["standard_illuminant"], namespace)
    selected_functions(root / "utils/spectral_upsampling.py",
                       ["_tri2quad", "_rgb_to_tc_b", "_illuminant_to_xy", "compute_hanatos2025_tc_lut",
                        "rgb_to_raw_hanatos2025"], namespace)
    spectra = np.load(root / "data/luts/spectral_upsampling/irradiance_xy_tc.npy", allow_pickle=False)
    if spectra.shape != (192, 192, 81) or spectra.dtype != np.float16 or not np.isfinite(spectra).all() or np.any(spectra < 0):
        raise ValueError("Unexpected spectral table")
    namespace["HANATOS2025_SPECTRA_LUT"] = spectra.astype(np.float64)
    namespace["HANATOS2025_NO_ADAPTATION"] = SimpleNamespace(spectral_gaussian_blur=0, apply_window=False, apply_surface=False)
    return namespace, fast, sources


def domain_status(xyz):
    """Strict eligibility of the published lookup, not proof of physical spectra."""
    xyz = np.asarray(xyz, dtype=float)
    if xyz.ndim != 2 or xyz.shape[1] != 3 or not np.isfinite(xyz).all():
        raise ValueError("Expected finite XYZ rows")
    zero = np.all(xyz == 0, axis=1)
    b = xyz.sum(axis=1)
    xy = xyz[:, :2] / np.maximum(b[:, None], 1e-10)
    denominator = 1-xy[:, 0]
    raw_tc = np.column_stack([(1-xy[:, 0])**2, xy[:, 1]/np.maximum(denominator, 1e-10)])
    bounded = np.any((raw_tc < 0) | (raw_tc > 1), axis=1)
    result = np.full(len(xyz), "supported_lookup_domain", dtype=object)
    result[np.any(xyz < 0, axis=1)] = "negative_xyz"
    result[bounded] = "lookup_coordinate_bounded"
    result[(denominator <= 1e-10) & ~zero] = "coordinate_denominator_floor"
    result[(b <= 1e-10) & ~zero] = "intensity_floor"
    result[(xyz[:, 1] <= 0) & ~zero] = "nonpositive_y"
    result[zero] = "zero"
    return result, {"intensity_floor_samples": int(((b <= 1e-10) & ~zero).sum()),
                    "coordinate_floor_samples": int(((denominator <= 1e-10) & ~zero).sum()),
                    "coordinate_bounded_samples": int((bounded & ~zero).sum()),
                    "negative_xyz_samples": int(np.any(xyz < 0, axis=1).sum())}


def summarize_error(prediction, target, floor):
    valid = target > floor
    error = np.abs(np.log2(np.maximum(prediction, floor)/np.maximum(target, floor)))
    def stats(values):
        return {"median_ev": float(np.median(values)), "p95_ev": float(np.percentile(values, 95)),
                "max_ev": float(np.max(values))} if len(values) else None
    return {"aggregate": stats(error[valid]), "per_record": [stats(error[:, i][valid[:, i]]) for i in range(3)],
            "excluded_target_records": int((~valid).sum()), "nonpositive_predictions": int((prediction <= 0).sum())}


def run(output):
    if output.exists() or not output.resolve().is_relative_to(REPO / "test-outputs"):
        raise ValueError("Choose a new child of test-outputs")
    start = time.perf_counter()
    upstream, fast, sources = load_reference()
    bench = module(REPO / "cpp_engine/experiments/film_record_benchmark.py", "dfee_col_benchmark")
    import colour

    data, cie_manifest = bench.load_cie(CACHE)
    fixture = bench.read_json(FIXTURE)
    reflectances, samples = bench.corpus()
    cmf = data["CIE_xyz_1931_2deg.csv"]
    d50 = data["CIE_std_illum_D50.csv"][:, 0]
    nominal = bench.sensitivity_table(fixture, "zero_outside_plot")
    energy = d50 / bench.integrate((d50*cmf[:, 1])[None, :])[0]
    gains = np.array([bench.integrate((energy*nominal[:, i])[None, :])[0] for i in range(3)])
    white = bench.PROPHOTO_TO_XYZ @ np.ones(3)
    colourspace = colour.RGB_Colourspace("DFEE native PCS", primaries=colour.RGB_COLOURSPACES["ProPhoto RGB"].primaries,
                                        whitepoint=white[:2]/white.sum(), whitepoint_name="DFEE D50",
                                        matrix_RGB_to_XYZ=bench.PROPHOTO_TO_XYZ,
                                        matrix_XYZ_to_RGB=np.linalg.inv(bench.PROPHOTO_TO_XYZ))
    wavelength = np.arange(380., 781., 5)
    heldout = np.array([sample["role"] == "heldout" for sample in samples])
    tables = {}
    for tail in ("zero_outside_plot", "endpoint_decay_20nm"):
        s = bench.sensitivity_table(fixture, tail)
        s5 = np.column_stack([np.interp(wavelength, bench.WAVELENGTHS, s[:, c]) for c in range(3)])
        tables[tail] = upstream["compute_hanatos2025_tc_lut"](s5, upstream["HANATOS2025_NO_ADAPTATION"])

    def predict(rgb, table):
        # Upstream scalar LUT helpers take image-shaped arrays.
        return upstream["rgb_to_raw_hanatos2025"](np.asarray(rgb)[:, None, :], None, colourspace, False, "D50", table)[:, 0, :]

    fixed_white_gains = predict(np.ones((1, 3)), tables["zero_outside_plot"])[0]
    if not np.isfinite(fixed_white_gains).all() or np.any(fixed_white_gains <= 0):
        raise ValueError("Invalid fixed reference gains")
    scenarios = {}
    for tail, table in tables.items():
        s = bench.sensitivity_table(fixture, tail)
        for light, filename in (("D50", "CIE_std_illum_D50.csv"), ("D65", "CIE_std_illum_D65.csv"), ("A", "CIE_std_illum_A_1nm.csv")):
            rgb, target = bench.project(reflectances, data[filename][:, 0], cmf, s, gains)
            prediction = predict(rgb, table)/fixed_white_gains
            adapted_xyz = colour.RGB_to_XYZ(rgb, colourspace, illuminant=upstream["_illuminant_to_xy"]("D50"),
                                            chromatic_adaptation_transform="CAT16", apply_cctf_decoding=False)
            status, domain = domain_status(adapted_xyz)
            normalized_energy = data[filename][:, 0]/bench.integrate((data[filename][:, 0]*cmf[:, 1])[None, :])[0]
            e5 = np.interp(wavelength, bench.WAVELENGTHS, normalized_energy)
            r5 = np.array([np.interp(wavelength, bench.WAVELENGTHS, r) for r in reflectances])
            s5 = np.column_stack([np.interp(wavelength, bench.WAVELENGTHS, s[:, c]) for c in range(3)])
            grid_target = np.column_stack([np.trapezoid(r5*e5*s5[:, c], wavelength, axis=1) for c in range(3)])/gains
            coordinates, intensity = upstream["_rgb_to_tc_b"](rgb, colourspace, False, "D50")
            reconstructed = fast.apply_lut_cubic_2d(upstream["HANATOS2025_SPECTRA_LUT"], coordinates[:, None, :])[:, 0, :]
            dense_prediction = reconstructed @ s5 * intensity[:, None] / fixed_white_gains
            per_family = {}
            for family in ("bump", "edge", "double_peak"):
                mask = heldout & np.array([s["family"] == family for s in samples])
                per_family[family] = summarize_error(prediction[mask], target[mask], bench.ERROR_FLOOR)
            scenarios[f"{tail}/{light}"] = {
                "identity": summarize_error(rgb[heldout], target[heldout], bench.ERROR_FLOOR),
                "candidate": summarize_error(prediction[heldout], target[heldout], bench.ERROR_FLOOR),
                "families": per_family, "domain": domain, "supported_heldout": int((status[heldout] == "supported_lookup_domain").sum()),
                "grid_only_error": summarize_error(grid_target[heldout], target[heldout], bench.ERROR_FLOOR),
                "table_vs_interpolated_spectrum_max_abs": float(np.max(np.abs(prediction-dense_prediction))),
                "per_patch_heldout": [{"id": samples[i]["id"], "input_rgb": rgb[i].tolist(), "target": target[i].tolist(),
                                       "prediction": prediction[i].tolist(), "status": status[i]} for i in np.flatnonzero(heldout)]}
    def gate(key):
        scenario = scenarios[key]
        a, b = scenario["identity"]["aggregate"], scenario["candidate"]["aggregate"]
        return bool(b["median_ev"] <= (.8*a["median_ev"] if a["median_ev"] > 1e-10 else 1e-10)
                    and b["p95_ev"] <= a["p95_ev"]+1e-10 and scenario["supported_heldout"] == int(heldout.sum())
                    and scenario["candidate"]["nonpositive_predictions"] == 0)
    probes = np.array([[0,0,0], [.18,.18,.18], [1,-.1,.1], [-1,-1,-1], [1,0,0], [1e-15,1e-15,1e-15]])
    xyz = colour.RGB_to_XYZ(probes, colourspace, illuminant=upstream["_illuminant_to_xy"]("D50"),
                            chromatic_adaptation_transform="CAT16", apply_cctf_decoding=False)
    status, diagnostics = domain_status(xyz)
    base = predict(np.array([[.18,.18,.18], [.2,.3,.1]]), tables["zero_outside_plot"])
    scale_errors = []
    for ev in range(-10, 11):
        actual = predict(np.array([[.18,.18,.18], [.2,.3,.1]])*2.**ev, tables["zero_outside_plot"])
        scale_errors.append(float(np.max(np.abs(actual-base*2.**ev)/np.maximum(np.abs(base*2.**ev), 1e-20))))
    nominal_pass, tail_pass = gate("zero_outside_plot/D50"), gate("endpoint_decay_20nm/D50")
    report = {"schema": "dfee.forward-mapping-reference.v1", "pin": dependency.PIN, "sources": sources,
              "reuse": dependency.POLICY, "cie_sources": cie_manifest,
              "normalization": "one_fixed_nominal_D50_candidate_white_gain_per_record; never per patch/illuminant/tail",
              "fixed_white_gains": fixed_white_gains.tolist(), "integration_targets": "unchanged_COL_360_830_1nm",
              "candidate_grid": "380_780_5nm_upstream_discrete_sum", "corrections": "OFF",
              "upstream_execution": "pinned upstream interpolation module with original Numba JIT decorators enabled",
              "scenarios": scenarios, "domain_probes": [{"rgb": p.tolist(), "status": s} for p, s in zip(probes, status)],
              "domain_probe_diagnostics": diagnostics, "max_exposure_scaling_relative_error": max(scale_errors),
              "nominal_gate_pass": nominal_pass, "tail_gate_pass": tail_pass,
              "decision": "candidate_passes_benchmark_only_not_app_approved" if nominal_pass and tail_pass else "reject_candidate_skip_RAW_rendering",
              "elapsed_seconds": time.perf_counter()-start,
              "environment": {"interpreter": sys.executable, "prefix": sys.prefix,
                              "colour": colour.__version__, "numpy": np.__version__, "scipy": scipy.__version__,
                              "numba_cache": os.environ["NUMBA_CACHE_DIR"],
                              "compiled_lut_signatures": [str(s) for s in fast._apply_lut_cubic_2d.nopython_signatures]},
              "source_fixture_sha256": hashlib.sha256(FIXTURE.read_bytes()).hexdigest()}
    output.mkdir(parents=True)
    (output / "report.json").write_text(json.dumps(report, indent=2, allow_nan=False)+"\n", encoding="ascii")
    print(json.dumps({"decision": report["decision"], "nominal": scenarios["zero_outside_plot/D50"]["candidate"],
                      "tail": scenarios["endpoint_decay_20nm/D50"]["candidate"], "seconds": report["elapsed_seconds"]}))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO)
    run(args.output)
