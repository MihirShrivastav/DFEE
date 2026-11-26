"""Offline mapped-exposure/material/readout diagnostics; never a shipping renderer."""

import argparse
from collections import Counter
import hashlib
import json
import logging
from pathlib import Path
import subprocess
import sys
import time

import cv2
import numpy as np
from scipy.interpolate import PchipInterpolator
import yaml

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import forward_mapping_reference as mapping
from tools import float_raw_reference as raw
from tools import raw_baseline_reference as baseline
from tools.clipped_highlight_reference import digest, encode_srgb, load_crop, panel
from tools.halation_reference import save_json

LOG = logging.getLogger("film-material-reference")
NATIVE = REPO / "cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_material_reference.exe"
STOCKS = {
    "portra": ("portra_400_independent_v1.yaml", "portra_400_sensitivity_v0.json",
               "70b15171673c5d01505f58ace448995ad72acbe5e401d1966563a61ac0712838"),
    "e100": ("e100_independent_v1.yaml", "e100_sensitivity_v1.json",
             "d6e6fa1497c4fc16010997b1a8510d9df3b4692e34c48599c8a4338d5768fab6"),
}


def finite_ev(value):
    if isinstance(value, bool) or not np.isfinite(value) or abs(value) > 16:
        raise ValueError("EV must be finite within [-16,16]")
    return float(value)


def sensitivity_samples(fixture, expected_source):
    """Nominal zero-outside-plot assumption, not evidence of measured zero tails."""
    if fixture.get("schema_version") != 1 or fixture.get("source_sha256") != expected_source:
        raise ValueError("Sensitivity source/format mismatch")
    wavelengths = np.arange(380., 781., 5)
    columns = []
    for label in ("red", "green", "blue"):
        samples = np.asarray(fixture["records"][label]["samples_nm_log10_sensitivity"], float)
        if (samples.ndim != 2 or samples.shape[1] != 2 or len(samples) < 3
                or not np.isfinite(samples).all() or np.any(np.diff(samples[:, 0]) <= 0)
                or np.max(np.abs(samples[:, 1])) > 10):
            raise ValueError("Invalid sensitivity coordinates")
        values = 10.**np.interp(wavelengths, samples[:, 0], samples[:, 1])
        values[(wavelengths < samples[0, 0]) | (wavelengths > samples[-1, 0])] = 0
        columns.append(values)
    return np.column_stack(columns)


class MappingRuntime:
    def __init__(self):
        self.upstream, _, self.sources = mapping.load_reference()
        import colour
        self.colour = colour
        white = baseline.PROPHOTO_TO_PCS @ np.ones(3)
        self.space = colour.RGB_Colourspace(
            "DFEE native PCS", primaries=colour.RGB_COLOURSPACES["ProPhoto RGB"].primaries,
            whitepoint=white[:2]/white.sum(), whitepoint_name="DFEE D50",
            matrix_RGB_to_XYZ=baseline.PROPHOTO_TO_PCS,
            matrix_XYZ_to_RGB=np.linalg.inv(baseline.PROPHOTO_TO_PCS))

    def xyz(self, rgb):
        return self.colour.RGB_to_XYZ(
            rgb, self.space, illuminant=self.upstream["_illuminant_to_xy"]("D50"),
            chromatic_adaptation_transform="CAT16", apply_cctf_decoding=False)

    def predict(self, rgb, table):
        return self.upstream["rgb_to_raw_hanatos2025"](
            rgb[:, None, :], None, self.space, False, "D50", table)[:, 0, :]


class MaterialControl:
    def __init__(self, stock, runtime):
        profile_name, fixture_name, expected_source = STOCKS[stock]
        self.path = REPO / "profiles/experimental" / profile_name
        self.fixture_path = REPO / "cpp_engine/tests/fixtures" / fixture_name
        self.profile = yaml.safe_load(self.path.read_text())
        fixture = json.loads(self.fixture_path.read_text())
        if self.profile["source_sha256"] != expected_source:
            raise ValueError("Material/sensitivity source mismatch")
        records = self.profile["records"]
        if [r["label"] for r in records] != ["red", "green", "blue"]:
            raise ValueError("Expected explicit RGB effective-record ordering")
        directions = {r["direction"] for r in records}
        if len(directions) != 1 or not directions <= {"increasing", "decreasing"}:
            raise ValueError("Mixed/unknown development directions")
        self.sign = 1 if directions == {"increasing"} else -1
        self.curves = []
        for record in records:
            knots = np.asarray(record["knots"], float)
            self.curves.append(PchipInterpolator(knots[:, 0], knots[:, 1], extrapolate=False))
        self.reference = np.array([float(c(self.profile["reference_log_h"])) for c in self.curves])
        if not np.isfinite(self.reference).all():
            raise ValueError("Unsupported reference exposure")
        self.runtime = runtime
        self.table = runtime.upstream["compute_hanatos2025_tc_lut"](
            sensitivity_samples(fixture, expected_source), runtime.upstream["HANATOS2025_NO_ADAPTATION"])
        self.white_gains = runtime.predict(np.ones((1, 3)), self.table)[0]
        if not np.isfinite(self.white_gains).all() or np.any(self.white_gains <= 0):
            raise ValueError("Invalid fixed white-reference gains")

    def map_scene(self, scene):
        flat = baseline.rgb_array(scene).reshape(-1, 3).astype(float)
        before = hashlib.sha256(flat.tobytes()).hexdigest()
        exposure = np.full(flat.shape, np.nan)
        statuses = np.empty(len(flat), dtype=object)
        # Collapse the spectral table once, then evaluate only three records per pixel.
        for start in range(0, len(flat), 65536):
            chunk = flat[start:start+65536]
            status, _ = mapping.domain_status(self.runtime.xyz(chunk))
            allowed = status == "supported_lookup_domain"
            values = np.full(chunk.shape, np.nan)
            if allowed.any():
                mapped = self.runtime.predict(chunk[allowed], self.table)/self.white_gains/.18
                valid = np.isfinite(mapped).all(axis=1) & (mapped >= 0).all(axis=1)
                indexes = np.flatnonzero(allowed)
                values[indexes[valid]] = mapped[valid]
                status[indexes[~valid]] = "invalid_mapped_exposure"
            values[status == "zero"] = 0
            exposure[start:start+len(chunk)] = values
            statuses[start:start+len(chunk)] = status
        if hashlib.sha256(flat.tobytes()).hexdigest() != before:
            raise ValueError("Mapper mutated scene input")
        return exposure.reshape(scene.shape), statuses.reshape(scene.shape[:2])

    def develop(self, exposure, film_ev=0, view_ev=0):
        film_ev, view_ev = finite_ev(film_ev), finite_ev(view_ev)
        values = np.asarray(exposure, float)*2.**film_ev
        if values.ndim < 2 or values.shape[-1] != 3:
            raise ValueError("Expected three effective exposure records")
        density = np.full(values.shape, np.nan)
        support = np.full(values.shape, "mapping_unavailable", dtype=object)
        for channel, curve in enumerate(self.curves):
            h = values[..., channel]
            positive = np.isfinite(h) & (h > 0)
            x = np.full(h.shape, np.nan)
            x[positive] = self.profile["reference_log_h"] + np.log10(h[positive])
            tolerance = 16*np.finfo(float).eps*np.maximum.reduce(
                [np.ones(h.shape), np.abs(x), np.full(h.shape, abs(self.profile["reference_log_h"]))])
            for endpoint in (curve.x[0], curve.x[-1]):
                x[np.abs(x-endpoint) <= tolerance] = endpoint
            inside = positive & (x >= curve.x[0]) & (x <= curve.x[-1])
            density[..., channel][inside] = curve(x[inside])
            support[..., channel][inside] = "supported"
            support[..., channel][positive & (x < curve.x[0])] = "below_support"
            support[..., channel][positive & (x > curve.x[-1])] = "above_support"
            support[..., channel][h == 0] = "unknown_zero_limit"
        positive_records = .18*10.**(self.sign*(density-self.reference))*2.**view_ev
        return density, positive_records, support

    def provenance(self):
        return {"material": str(self.path.relative_to(REPO)), "material_sha256": digest(self.path),
                "sensitivity": str(self.fixture_path.relative_to(REPO)), "sensitivity_sha256": digest(self.fixture_path),
                "source_sha256": self.profile["source_sha256"], "basis": self.profile["input_basis"],
                "fixed_white_gains": self.white_gains.tolist(), "sign": self.sign,
                "normalization": "authored_D50_white1_then_divide_by_0.18; not_film_plane_calibration",
                "sensitivity_tails": "zero_outside_published_plot_assumption",
                "readout": "authored_positive_records_as_ProPhoto_D50; not_physical_scan_or_print"}


def verify_native(control, exposure, output):
    """Cross-check actual image-derived exposures, plus fixed probes, against C++."""
    valid = exposure.reshape(-1, 3)
    valid = valid[np.isfinite(valid).all(axis=1)]
    selected = valid[np.linspace(0, len(valid)-1, min(32, len(valid)), dtype=int)] if len(valid) else np.empty((0, 3))
    probes = np.vstack((np.zeros((1, 3)), np.full((1, 3), 1e-15), np.ones((1, 3)),
                        np.full((1, 3), 1e15), selected))
    request, report = output / "native-probes.json", output / "native-check.json"
    save_json(request, {"basis": control.profile["input_basis"], "source_revision": "offline_diagnostic_v1",
                        "samples": probes.tolist()})
    subprocess.run([str(NATIVE), str(control.path), str(report), str(request)], check=True, capture_output=True)
    actual = json.loads(report.read_text())["sample_probes"]
    density, positive, support = control.develop(probes)
    for index, row in enumerate(actual):
        if row["support"] != support[index].tolist():
            raise ValueError("Native/Python support disagreement")
        for key, expected in (("density", density[index]), ("positive_records", positive[index])):
            got = np.array([np.nan if v is None else v for v in row[key]])
            np.testing.assert_allclose(got, expected, rtol=2e-11, atol=2e-11, equal_nan=True)
    return {"probes": len(probes), "passed": True, "absolute_relative_tolerance": 2e-11}


def diagnostic_view(positive, render=True):
    supported = np.isfinite(positive).all(axis=2)
    linear = positive @ np.linalg.solve(baseline.SRGB_TO_PCS, baseline.PROPHOTO_TO_PCS).T
    usable = linear[supported]
    counts = {"supported_pixels": int(supported.sum()), "unavailable_pixels": int((~supported).sum()),
              "negative_display_components": int((usable < 0).sum()),
              "above_one_display_components": int((usable > 1).sum())}
    if not render:
        return None, counts
    # Missing data is a visible diagnostic mask, never a substitute film color.
    encoded = encode_srgb(np.where(np.isfinite(linear), linear, 0))
    yy, xx = np.indices(supported.shape)
    checker = np.where(((xx//8+yy//8) % 2)[..., None], [1., 0., 1.], [.12, .12, .12])
    return np.where(supported[..., None], encoded, checker), counts


def record_statistics(values):
    result = []
    for channel in np.asarray(values).reshape(-1, 3).T:
        finite = channel[np.isfinite(channel)]
        result.append({"finite": int(len(finite)), "unavailable": int(len(channel)-len(finite)),
                       "min_p01_p50_p99_max": np.percentile(finite, [0, 1, 50, 99, 100]).tolist()
                       if len(finite) else None})
    return result


def write_image(path, rows):
    pixels = np.rint(np.clip(np.concatenate(rows, axis=0), 0, 1)*255).astype(np.uint8)
    if not cv2.imwrite(str(path), pixels[:, :, ::-1]):
        raise RuntimeError("Could not write diagnostic image")


def run(output, cases, stocks, reports_only=False):
    if output.exists() or not output.resolve().is_relative_to(REPO / "test-outputs"):
        raise ValueError("Choose a new child of test-outputs")
    if (not cases or not stocks or len(cases) != len(set(cases)) or len(stocks) != len(set(stocks))
            or not set(cases) <= raw.CORPUS.keys() or not set(stocks) <= STOCKS.keys()):
        raise ValueError("Choose unique known cases and materials")
    started = time.perf_counter()
    runtime = MappingRuntime()
    controls = {name: MaterialControl(name, runtime) for name in stocks}
    output.mkdir(parents=True)
    report = {"schema": "dfee.film-material-reference.v1", "status": "running",
              "runner_sha256": digest(Path(__file__)), "native_readout_sha256": digest(NATIVE),
              "interpreter": sys.executable, "numpy": np.__version__,
              "mapping_pin": mapping.dependency.PIN, "upstream_sources": runtime.sources,
              "stocks": {key: value.provenance() for key, value in controls.items()}, "cases": [],
              "film_ev": [-2, 0, 2], "view_ev": 0, "reports_only": reports_only,
              "view": "single_sRGB_encoding_clipped_diagnostic_no_ACES",
              "review_status": "not_visually_reviewed", "app_changed": False}
    save_json(output / "report.json", report)
    try:
        for case in cases:
            LOG.info("Preparing technical scene for %s", case)
            root = output / case
            root.mkdir()
            entry = {"case": case, "status": "running", "results": []}
            report["cases"].append(entry)
            try:
                regions, trace = raw.run_case(Path("E:/new_raws") / raw.CORPUS[case], root / "technical",
                                              "on", bounded=True, clip_policy="auto")
            except raw.UnsupportedCase as error:
                entry.update(status="unsupported_input", reason=str(error))
                save_json(output / "report.json", report)
                continue
            entry["scene_descriptor"] = trace["scene_input_descriptor"]
            entry["clipping_policy"] = trace["clipping_policy"]
            names = ["overview", *[f"crop{i}" for i in range(min(2, len(regions)))]]
            for name in names:
                scene = load_crop(root / "technical", name+".pfm")
                for stock, control in controls.items():
                    LOG.info("%s/%s/%s: mapping and developing", case, name, stock)
                    exposure, status = control.map_scene(scene)
                    dest = root / (name+"-"+stock)
                    dest.mkdir()
                    record = {"region": name, "stock": stock, "geometry": list(scene.shape),
                              "scene_sha256": baseline.array_sha256(scene),
                              "scene_record_statistics": record_statistics(scene),
                              "mapped_exposure_statistics": record_statistics(exposure),
                              "mapping_status": dict(Counter(status.ravel())), "film_steps": []}
                    if name == "overview":
                        record["native_equivalence"] = verify_native(control, exposure, dest)
                    rows = []
                    for ev in (-2, 0, 2):
                        density, positive, support = control.develop(exposure, ev)
                        image, display = diagnostic_view(positive, render=not reports_only)
                        record["film_steps"].append({"film_ev": ev,
                            "material_record_status": dict(Counter(support.ravel())), "display": display,
                            "density_statistics": record_statistics(density),
                            "positive_record_statistics": record_statistics(positive)})
                        if not reports_only:
                            rows.append(panel(image, f"{stock} | {name} | Film {ev:+d} EV | view 0 EV"))
                    save_json(dest / "report.json", record)
                    entry["results"].append(record)
                    if rows:
                        write_image(dest / "film-steps.png", rows)
            # Only exact regenerable producer outputs from this newly created run.
            removed = []
            technical = root / "technical"
            for path in technical.glob("*.pfm"):
                if path.is_symlink() or path.is_junction() or path.resolve().parent != technical.resolve():
                    raise ValueError("Unsafe proxy cleanup path")
                removed.append({"name": path.name, "bytes": path.stat().st_size, "sha256": digest(path)})
                path.unlink()
            entry.update(status="complete", pruned_regenerable_proxies=removed)
            save_json(output / "report.json", report)
        if digest(Path(__file__)) != report["runner_sha256"] or digest(NATIVE) != report["native_readout_sha256"]:
            raise ValueError("Diagnostic producer changed during run")
        for stock, control in controls.items():
            original = report["stocks"][stock]
            if digest(control.path) != original["material_sha256"] or digest(control.fixture_path) != original["sensitivity_sha256"]:
                raise ValueError("Material evidence changed during run")
        report["status"] = "complete"
    except Exception:
        report["status"] = "failed"
        raise
    finally:
        report["seconds"] = time.perf_counter()-started
        save_json(output / "report.json", report)
    print(json.dumps({"status": report["status"], "seconds": report["seconds"],
                      "cases": [{"case": c["case"], "status": c["status"]} for c in report["cases"]]}))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cases", choices=raw.CORPUS, nargs="+", default=["night", "reflective", "lighthouse", "portrait"])
    parser.add_argument("--stocks", choices=STOCKS, nargs="+", default=list(STOCKS))
    parser.add_argument("--reports-only", action="store_true")
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO)
    run(args.output, args.cases, args.stocks, args.reports_only)
