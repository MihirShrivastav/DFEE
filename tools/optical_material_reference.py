"""Versioned processed-profile exposure handoff and explicit printer-light controls.

Private offline research only. No effective Status-density bridge or app imports.
"""

import argparse
import ast
from collections import Counter
from dataclasses import dataclass
import hashlib
import json
from pathlib import Path
import sys
import time

import cv2
import numpy as np
import scipy
from scipy.interpolate import Akima1DInterpolator

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import optical_readout_reference as optical
from tools import forward_mapping_reference as mapping
from tools.film_material_reference import MappingRuntime, finite_ev
from tools.clipped_highlight_reference import digest, encode_srgb, load_crop, panel
from tools import float_raw_reference as raw
from tools.halation_reference import save_json

CONVENTION = "dfee.processed-profile-relative-exposure.v1"


@dataclass(frozen=True)
class ProcessedExposure:
    basis: str
    convention: str
    values: np.ndarray
    status: np.ndarray


class OpticalMaterial:
    """Use the pinned profile's own sensitivity scale, never Status M/A densities."""

    def __init__(self, profile, mapper):
        if profile.profile["info"]["support"] != "film":
            raise ValueError("Camera exposure requires a film profile, not print paper")
        self.profile, self.mapper = profile, mapper
        self.illuminant = profile.profile["info"]["reference_illuminant"]
        if self.illuminant != "D55":
            raise ValueError("This revision qualifies only the pinned D55 film profiles")
        self.table = mapper.upstream["compute_hanatos2025_tc_lut"](
            profile.sensitivity, mapper.upstream["HANATOS2025_NO_ADAPTATION"])

    def expose(self, scene, film_ev=0.):
        film_ev = finite_ev(film_ev)
        scene = np.asarray(scene, float)
        if scene.ndim != 2 or scene.shape[1] != 3 or not len(scene) or not np.isfinite(scene).all():
            raise ValueError("Expected finite scene-linear ProPhoto/D50 rows")
        values = np.full(scene.shape, np.nan)
        statuses = np.empty(len(scene), dtype=object)
        for start in range(0, len(scene), 65536):
            rows = scene[start:start+65536]
            xyz = self.mapper.colour.RGB_to_XYZ(
                rows, self.mapper.space,
                illuminant=self.mapper.upstream["_illuminant_to_xy"](self.illuminant),
                chromatic_adaptation_transform="CAT16", apply_cctf_decoding=False)
            status, _ = mapping.domain_status(xyz)
            allowed = status == "supported_lookup_domain"
            result = np.full(rows.shape, np.nan)
            if allowed.any():
                predicted = self.mapper.upstream["rgb_to_raw_hanatos2025"](
                    rows[allowed, None, :], self.profile.sensitivity, self.mapper.space,
                    False, self.illuminant, self.table)[:, 0, :] * 2.**film_ev
                good = np.isfinite(predicted).all(axis=1) & (predicted > 0).all(axis=1)
                indices = np.flatnonzero(allowed)
                result[indices[good]] = predicted[good]
                status[indices[~good]] = "invalid_mapped_exposure"
            # Exact black is known exposure zero, not an invented finite log exposure.
            result[status == "zero"] = 0
            values[start:start+len(rows)] = result
            statuses[start:start+len(rows)] = status
        return ProcessedExposure(self.profile.basis, CONVENTION, values, statuses)

    def develop(self, exposure):
        if exposure.basis != self.profile.basis or exposure.convention != CONVENTION:
            raise ValueError("Incompatible processed exposure contract")
        values = np.asarray(exposure.values, float)
        status = np.asarray(exposure.status, object).copy()
        if values.ndim != 2 or values.shape[1] != 3 or not len(values) or status.shape != (len(values),):
            raise ValueError("Malformed exposure handoff")
        supported = status == "supported_lookup_domain"
        if np.any(~np.isfinite(values[supported])) or np.any(values[supported] <= 0):
            raise ValueError("Supported exposure must be finite and positive")
        log_h = np.full(values.shape, np.nan)
        log_h[supported] = np.log10(values[supported])
        below = supported & (log_h < self.profile.exposure[0]).any(axis=1)
        above = supported & (log_h > self.profile.exposure[-1]).any(axis=1)
        status[below] = "below_processed_curve_support"
        status[above] = "above_processed_curve_support"
        status[below & above] = "mixed_outside_processed_curve_support"
        status[status == "zero"] = "zero_exposure_asymptote_unqualified"
        valid = supported & ~below & ~above
        amounts = np.full(values.shape, np.nan)
        if valid.any():
            amounts[valid] = self.profile.develop(log_h[valid]).values
        return optical.OpticalAmounts(self.profile.basis, amounts), valid, status


class PrinterLight:
    """Original upstream filter functions, with explicit finite/passive boundaries."""

    def __init__(self, runtime):
        self.runtime = runtime
        namespace = {"np": np, "scipy": scipy,
                     "SPECTRAL_SHAPE": runtime.namespace["SPECTRAL_SHAPE"]}
        path = optical.dependency.ROOT / "model/color_filters.py"
        names = {"create_combined_dichroic_filter", "DichroicFilters", "GenericFilter"}
        nodes = [n for n in ast.parse(path.read_text()).body
                 if isinstance(n, (ast.ClassDef, ast.FunctionDef)) and n.name in names]
        if {n.name for n in nodes} != names:
            raise ValueError("Pinned filter selection differs")
        exec(compile(ast.Module(body=nodes, type_ignores=[]), str(path), "exec"), namespace)
        self.filters = namespace["DichroicFilters"](brand="custom")
        kg3 = namespace["GenericFilter"](load_from_database=False)
        data = np.loadtxt(optical.dependency.ROOT / "data/filters/heat_absorbing/schott/KG3.csv", delimiter=",")
        data = data[np.unique(data[:, 0], return_index=True)[1]]
        # Same Akima interpolation as upstream load_filter; no package/GUI import.
        kg3.transmittance = Akima1DInterpolator(data[:, 0], data[:, 1])(runtime.wavelengths)
        if (not np.isfinite(kg3.transmittance).all() or np.any(kg3.transmittance < 0)
                or np.any(kg3.transmittance > 1)):
            raise ValueError("KG3 has missing or nonpassive support")
        self.kg3 = kg3.transmittance.copy()
        namespace = runtime.namespace.copy()
        namespace["schott_kg3_heat_filter"] = kg3
        mapping.selected_functions(optical.dependency.ROOT / "model/illuminants.py",
                                   ["black_body_spectrum", "standard_illuminant"], namespace)
        self.standard = namespace["standard_illuminant"]

    def spectrum(self, source="TH-KG3", cc=(0., 0., 0.)):
        cc = np.asarray(cc, float)
        if cc.shape != (3,) or not np.isfinite(cc).all() or np.any(cc < 0) or np.any(cc > 200):
            raise ValueError("CMY CC controls must be finite within [0,200]")
        if source not in ("D55", "TH-KG3"):
            raise ValueError("Unsupported declared printer light")
        light = np.asarray(self.standard(source), float)
        filtered = self.filters.apply_cc(light, cc)
        if (not np.isfinite(filtered).all() or np.any(filtered < 0)
                or np.any(filtered > light) or not filtered.any()):
            raise ValueError("Nonpassive printer spectrum")
        return filtered


def evaluate_raws(output, cases, control):
    """Sequential bounded technical decode; only comparisons survive proxy review."""
    entries = []
    for case in cases:
        root = output / case
        root.mkdir()
        entry = {"case": case, "regions": [], "status": "running"}
        entries.append(entry)
        try:
            regions, trace = raw.run_case(Path("E:/new_raws") / raw.CORPUS[case], root / "technical",
                                          "on", bounded=True, clip_policy="auto")
        except raw.UnsupportedCase as error:
            entry.update(status="unsupported_input", reason=str(error))
            continue
        entry["scene_descriptor"] = trace["scene_input_descriptor"]
        entry["clipping_policy"] = trace["clipping_policy"]
        for name in ["overview", *[f"crop{i}" for i in range(min(2, len(regions)))]]:
            scene = load_crop(root / "technical", name+".pfm")
            before = optical.baseline.array_sha256(scene)
            exposure = control.expose(scene.reshape(-1, 3))
            rows, steps = [], []
            for ev in (-2, 0, 2):
                shifted = ProcessedExposure(exposure.basis, exposure.convention,
                                             exposure.values*2.**ev, exposure.status)
                amounts, valid, status = control.develop(shifted)
                rgb = np.full(scene.reshape(-1, 3).shape, [.8, 0., .8])
                statistics = {}
                if valid.any():
                    xyz = control.profile.scan(optical.OpticalAmounts(amounts.basis, amounts.values[valid]))
                    linear = xyz @ np.linalg.inv(optical.baseline.SRGB_TO_PCS).T
                    rgb[valid] = encode_srgb(linear[None])[0]
                    statistics = {"negative_display_components": int((linear < 0).sum()),
                                  "above_one_display_components": int((linear > 1).sum()),
                                  "Y_percentiles": np.percentile(xyz[:, 1], [0, 1, 50, 99, 100]).tolist()}
                steps.append({"film_EV": ev, "view_EV": 0,
                              "material_status": dict(Counter(status)), **statistics})
                rows.append(panel(rgb.reshape(scene.shape), f"{case} {name} | E100 film {ev:+d} EV | view 0 EV"))
            if optical.baseline.array_sha256(scene) != before:
                raise ValueError("Scene input changed during material evaluation")
            if not cv2.imwrite(str(root / (name+"-e100.png")),
                               np.rint(np.concatenate(rows)*255).astype(np.uint8)[:, :, ::-1]):
                raise RuntimeError("Failed saving E100 RAW comparison")
            entry["regions"].append({"name": name, "geometry": list(scene.shape), "scene_sha256": before,
                                      "steps": steps, "mapping_status": dict(Counter(exposure.status)),
                                      "unavailable_color": "diagnostic_magenta_not_material_output"})
        technical = root / "technical"
        removed = []
        for path in technical.glob("*.pfm"):
            if path.is_symlink() or path.is_junction() or path.resolve().parent != technical.resolve():
                raise ValueError("Unsafe proxy cleanup path")
            removed.append({"name": path.name, "bytes": path.stat().st_size, "sha256": digest(path)})
            path.unlink()
        entry.update(status="complete", pruned_regenerable_proxies=removed,
                     visual_review="pending_human_inspection_not_implied_by_numerical_pass")
        save_json(root / "report.json", entry)
    return entries


def run(output, cases=()):
    output = output.resolve()
    if output.exists() or not output.is_relative_to(REPO / "test-outputs"):
        raise ValueError("Choose a new child of test-outputs")
    started = time.perf_counter()
    runtime, mapper = optical.OpticalRuntime(), MappingRuntime()
    slide, negative, paper = [optical.OpticalProfile(n, runtime) for n in optical.NAMES]
    material = OpticalMaterial(slide, mapper)
    printer = PrinterLight(runtime)
    ev = np.arange(-8., 9.)
    scene = .184*2.**ev[:, None]*np.ones((1, 3))
    exposure = material.expose(scene)
    amounts, valid, status = material.develop(exposure)
    xyz = np.full(scene.shape, np.nan)
    if valid.any():
        xyz[valid] = slide.scan(optical.OpticalAmounts(slide.basis, amounts.values[valid]))
    control = material.expose(np.full((1, 3), .184)).values
    doubled = material.expose(scene, 1.).values
    scaling_error = float(np.max(np.abs(doubled/exposure.values-2)))
    report = {"schema": "dfee.optical-material-reference.v1", "app_changed": False,
              "pin": optical.mapping.PIN, "sources": runtime.sources,
              "runner_sha256": hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
              "contract": CONVENTION, "material_basis": slide.basis,
              "exposure": {"working_space": "native_linear_ProPhoto_D50_CAT16_to_profile_D55",
                           "scale": "processed_profile_sensitivity_unmodified_no_record_white_gain",
                           "absolute_film_plane_calibration": "unknown",
                           "scene_reference_rgb": .184, "reference_record_exposure": control.tolist(),
                           "max_double_exposure_error": scaling_error,
                           "zero_policy": "zero_preserved_no_curve_asymptote_invented",
                           "out_of_support": "flagged_not_endpoint_held"},
              "e100": {"scene_EV": ev.tolist(), "record_exposure": exposure.values.tolist(),
                       "status": status.tolist(), "XYZ_restricted": xyz.tolist(),
                       "sensitivity_provenance": "processed_profile_0.2_over_min_vs_datasheet_END1_unresolved"},
              "printer": [], "reuse": optical.dependency.POLICY}
    rows = []
    display = np.full(scene.shape, [.8, 0., .8])
    display[valid] = encode_srgb((xyz[valid] @ np.linalg.inv(optical.baseline.SRGB_TO_PCS).T)[None])[0]
    rows.append(panel(np.repeat(np.repeat(display[None], 40, axis=0), 48, axis=1),
                      "E100 processed-profile mapping | -8..+8 EV | magenta = unavailable"))
    negative_state = negative.develop(np.repeat((ev*np.log10(2))[:, None], 3, axis=1))
    reference = negative.develop(np.zeros((1, 3)))
    for source, cc in (("D55", (0, 0, 0)), ("TH-KG3", (0, 0, 0)), ("TH-KG3", (0, 65, 55))):
        light = printer.spectrum(source, cc)
        _, ref_exposure = optical.paper_chain(negative, paper, reference, printer_light=light)
        gain = float(1/np.exp(np.mean(np.log(ref_exposure))))
        print_xyz, arriving = optical.paper_chain(negative, paper, negative_state, gain, printer_light=light)
        upper_extra = light[~negative.window] @ paper.sensitivity[~negative.window]*gain
        report["printer"].append({"source": source, "CMY_CC": list(cc), "scalar_gain": gain,
                                  "gain_rule": "fixed_geomean_at_processed_negative_logH0_not_image_fit",
                                  "known_reference_exposure": (ref_exposure[0]*gain).tolist(),
                                  "unknown_bin_exposure_upper": upper_extra.tolist(),
                                  "upper_to_known_reference_ratio": (upper_extra/(ref_exposure[0]*gain)).tolist(),
                                  "paper_exposure": arriving.tolist(), "XYZ_restricted": print_xyz.tolist(),
                                  "scope": "conditional_not_full_spectrum_colorimetric_print"})
        rgb = encode_srgb((print_xyz @ np.linalg.inv(optical.baseline.SRGB_TO_PCS).T)[None])[0]
        rows.append(panel(np.repeat(np.repeat(rgb[None], 40, axis=0), 48, axis=1),
                          f"Portra / paper | {source} CMY {cc} | fixed scalar gain"))
    if scaling_error > 1e-12:
        raise AssertionError("Exposure scaling failed")
    report["decision"] = "accept_separate_exposure_contract_hold_photographic_calibration_and_full_spectrum_print"
    output.mkdir(parents=True)
    if not cv2.imwrite(str(output / "controls.png"),
                       np.rint(np.concatenate(rows)*255).astype(np.uint8)[:, :, ::-1]):
        raise RuntimeError("Failed saving controls")
    save_json(output / "report.json", report)
    report["RAW_cases"] = evaluate_raws(output, cases, material)
    if (digest(Path(__file__)) != report["runner_sha256"]
            or optical.dependency.verify() != report["sources"]):
        raise ValueError("Optical producer sources changed during execution")
    report["seconds"] = time.perf_counter()-started
    save_json(output / "report.json", report)
    print(json.dumps({"decision": report["decision"], "seconds": report["seconds"],
                      "E100_status": dict(Counter(status))}))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cases", choices=("night", "reflective", "lighthouse", "portrait"), nargs="+", default=[])
    args = parser.parse_args()
    run(args.output, args.cases)
