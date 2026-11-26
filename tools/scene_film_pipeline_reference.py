"""Assembled offline E100 pipeline with explicit exposure and gamut policies.

Run only through research_storage.py. This is not a shipping renderer or preset.
"""

import argparse
from collections import Counter
from dataclasses import dataclass
import json
import logging
from pathlib import Path
import sys
import time

import cv2
import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import optical_material_reference as material
from tools import optical_readout_reference as optical
from tools import float_raw_reference as raw
from tools import research_storage
from tools.clipped_highlight_reference import digest, load_crop, panel
from tools.film_exposure_reference import ExposureLedger, scale_rows
from tools.film_gamut_reference import GamutRuntime, rows
from tools.halation_reference import save_json
from tools.optical_curve_repair_reference import corrected_e100

LOG = logging.getLogger("scene-film-pipeline")
SCHEMA = "dfee.scene-film-pipeline-reference.v1"


@dataclass(frozen=True)
class PipelineResult:
    exposure: material.ProcessedExposure
    amounts: optical.OpticalAmounts
    material_xyz: np.ndarray
    display: np.ndarray
    valid: np.ndarray
    report: dict


class SceneFilmPipeline:
    def __init__(self, stock="e100", *, curve_policy="original", allow_incomplete_print=False):
        if stock not in ("e100", "portra800") or curve_policy not in ("original", "monotone"):
            raise ValueError("Unknown stock or curve policy")
        if type(allow_incomplete_print) is not bool:
            raise ValueError("Incomplete print permission must be boolean")
        if stock == "portra800" and (not allow_incomplete_print or curve_policy != "original"):
            raise ValueError("Portra800 needs explicit incomplete-print permission and its own original curves")
        self.runtime = optical.OpticalRuntime()
        self.mapper = material.MappingRuntime()
        self.stock = stock
        self.profile = optical.OpticalProfile("kodak_ektachrome_100" if stock == "e100" else "kodak_portra_800", self.runtime)
        if curve_policy == "monotone":
            self.profile = corrected_e100(self.profile)
        self.material = material.OpticalMaterial(self.profile, self.mapper)
        self.gamut = GamutRuntime(self.runtime)
        self.readout_metadata = {"type": "reversal_transmission_D50_restricted", "stock": stock,
                                 "curve_policy": curve_policy,
                                 "curve_repair": getattr(self.profile, "repair_metadata", None)}
        if stock == "portra800":
            self.paper = optical.OpticalProfile("kodak_portra_endura", self.runtime)
            filters = json.loads((optical.dependency.ROOT / "data/filters/neutral_print_filters.json").read_text())
            cc = filters[self.paper.name]["TH-KG3"][self.profile.name]
            self.printer_light = material.PrinterLight(self.runtime).spectrum("TH-KG3", cc)
            reference = self.profile.develop(np.zeros((1, 3)))
            _, paper_exposure = optical.paper_chain(self.profile, self.paper, reference, printer_light=self.printer_light)
            self.print_gain = float(1/np.exp(np.mean(np.log(paper_exposure))))
            known = paper_exposure[0]*self.print_gain
            extra = self.printer_light[~self.profile.window] @ self.paper.sensitivity[~self.profile.window]*self.print_gain
            self.readout_metadata.update(type="negative_to_paper_conditional_restricted_D50",
                paper_basis=self.paper.basis, printer_source="TH-KG3", CMY_CC=cc,
                filter_origin="pinned_upstream_per_stock_reference_not_measurement_or_image_fit",
                fixed_scalar_print_gain=self.print_gain,
                gain_reference="processed_negative_logH0_geometric_mean_not_per_image",
                reference_paper_exposure=known.tolist(), unknown_bin_exposure_upper=extra.tolist(),
                unknown_upper_to_known_reference_ratio=(extra/known).tolist(),
                full_spectral_print_qualified=False, paper_surface="upstream_density_approximation_not_measured_BRDF")

    def readout(self, state):
        if self.stock == "portra800":
            return optical.paper_chain(self.profile, self.paper, state, self.print_gain,
                                       printer_light=self.printer_light)[0]
        return self.profile.scan(state)

    def render(self, scene, ledger=ExposureLedger(), *, input_policy="strict", output_policy="clip",
               readout_rolloff=False):
        if not isinstance(ledger, ExposureLedger):
            raise ValueError("Expected an explicit ExposureLedger")
        scene = rows(scene)
        before = optical.baseline.array_sha256(scene)
        started = time.perf_counter()
        prepared = self.gamut.prepare(scale_rows(scene, ledger.scene_ev), self.mapper,
                                     policy=input_policy)
        exposure = self.material.expose(prepared.scene, ledger.film_ev)
        amounts, valid, status = self.material.develop(exposure)
        xyz = np.full(scene.shape, np.nan)
        display = np.full(scene.shape, [.8, 0., .8])
        output_stats = None
        if valid.any():
            xyz[valid] = self.readout(optical.OpticalAmounts(amounts.basis, amounts.values[valid]))
            readout_xyz = scale_rows(xyz[valid], ledger.readout_ev)
            mapped, output_stats = self.gamut.output_rgb(readout_xyz, output_policy, readout_rolloff)
            display[valid] = self.gamut.encode(mapped)
        else:
            # Validate output controls even when no sample can be developed.
            self.gamut.output_rgb(np.zeros((1, 3)), output_policy, readout_rolloff)
        if optical.baseline.array_sha256(scene) != before:
            raise ValueError("Pipeline mutated scene input")
        report = {"schema": SCHEMA, "exposure_ledger": ledger.report(),
                  "material_basis": self.profile.basis, "material_contract": exposure.convention,
                  "readout": self.readout_metadata,
                  "input_policy": input_policy, "output_policy": output_policy,
                  "original_mapping_status": dict(Counter(prepared.original_status)),
                  "prepared_mapping_status": dict(Counter(prepared.prepared_status)),
                  "input_remapped_samples": int(prepared.remapped.sum()),
                  "input_change_claim": "authored_gamut_policy_not_recovered_spectrum",
                  "material_status": dict(Counter(status)), "output": output_stats,
                  "valid_samples": int(valid.sum()), "total_samples": len(scene),
                  "unavailable_display": "magenta_diagnostic_marker_not_material_color",
                  "stage_sha256": {"scene": before,
                      "prepared_scene": optical.baseline.array_sha256(prepared.scene),
                      "linear_exposure": optical.baseline.array_sha256(exposure.values),
                      "optical_amounts": optical.baseline.array_sha256(amounts.values),
                      "material_XYZ_restricted": optical.baseline.array_sha256(xyz)},
                  "material_Y_percentiles": (np.percentile(xyz[valid, 1], [0, 1, 50, 99, 100]).tolist()
                                               if valid.any() else None),
                  "seconds": time.perf_counter()-started}
        return PipelineResult(exposure, amounts, xyz, display, valid, report)


def controls(pipeline):
    hues = np.array([[1., .05, .05], [.05, 1., .05], [.05, .05, 1.],
                     [1., 1., .05], [.05, 1., 1.], [1., .05, 1.]])
    scene = np.concatenate([np.full((1, 3), .184), hues*.18, hues*.018, hues*1.8,
                            np.zeros((1, 3)), np.full((1, 3), -1.)])
    before = scene.copy()
    a = pipeline.render(scene, input_policy="xy", output_policy="oklch")
    b = pipeline.render(scene, ExposureLedger(readout_ev=1), input_policy="xy", output_policy="oklch")
    for key in ("scene", "prepared_scene", "linear_exposure", "optical_amounts", "material_XYZ_restricted"):
        if a.report["stage_sha256"][key] != b.report["stage_sha256"][key]:
            raise AssertionError("Readout exposure changed material stage")
    np.testing.assert_array_equal(scene, before)
    if np.array_equal(a.display[a.valid], b.display[b.valid]):
        raise AssertionError("Readout exposure did not change display")
    first = pipeline.render(scene[:1], ExposureLedger(film_ev=1), input_policy="xy")
    second = pipeline.render(scene[:1], ExposureLedger(scene_ev=1), input_policy="xy")
    scaling_error = float(np.max(np.abs(first.exposure.values-second.exposure.values)))
    if scaling_error > 1e-12:
        raise AssertionError("Scene/film exposure homogeneity failed")
    return {"scene_unchanged": True, "readout_does_not_change_material": True,
            "scene_vs_film_exposure_max_abs": scaling_error,
            "color_controls": a.report, "scene_rows": scene.tolist()}


def write_image(path, image):
    if not cv2.imwrite(str(path), np.rint(image*255).astype(np.uint8)[:, :, ::-1]):
        raise RuntimeError(f"Failed writing {path.name}")


def evaluate_case(pipeline, output, case, ledger, original=None):
    LOG.info("%s: decoding technical source", case)
    root = output / case
    root.mkdir()
    entry = {"case": case, "status": "running", "regions": []}
    try:
        regions, trace = raw.run_case(Path("E:/new_raws") / raw.CORPUS[case], root / "technical",
                                      "on", bounded=True, clip_policy="auto")
    except raw.UnsupportedCase as error:
        entry.update(status="unsupported_input", reason=str(error))
        save_json(root / "report.json", entry)
        LOG.warning("%s: %s", case, error)
        return entry
    entry.update(scene_descriptor=trace["scene_input_descriptor"], clipping_policy=trace["clipping_policy"])
    for name in ["overview", *[f"crop{i}" for i in range(min(2, len(regions)))]]:
        LOG.info("%s/%s: comparing strict, input remap and output gamut stages", case, name)
        scene = load_crop(root / "technical", name+".pfm")
        flat = scene.reshape(-1, 3)
        comparisons, records = [], []
        for input_policy, output_policy in (("strict", "clip"), ("xy", "clip"), ("xy", "oklch")):
            result = pipeline.render(flat, ledger, input_policy=input_policy, output_policy=output_policy)
            records.append(result.report)
            comparisons.append(panel(result.display.reshape(scene.shape),
                                      f"{case}/{name} | input {input_policy} | output {output_policy}"))
        write_image(root / (name+"-policies.png"), np.concatenate(comparisons, axis=1))
        entry["regions"].append({"name": name, "geometry": list(scene.shape), "policies": records})
        if original is not None:
            baseline = original.render(flat, ledger, input_policy="xy", output_policy="oklch")
            np.testing.assert_array_equal(baseline.valid, result.valid)
            entry["regions"][-1]["curve_comparison"] = {
                "original": baseline.report,
                "max_abs_readout_XYZ_change": float(np.nanmax(np.abs(result.material_xyz-baseline.material_xyz))),
                "max_abs_encoded_change": float(np.max(np.abs(result.display-baseline.display))),
                "support_unchanged": True}
            write_image(root / (name+"-curve-comparison.png"), np.concatenate([
                panel(baseline.display.reshape(scene.shape), "E100 original processed curves"),
                panel(result.display.reshape(scene.shape), "E100 bounded monotone candidate")], axis=1))
        if name == "overview":
            brackets, bracket_records = [], []
            for step in (-2, 0, 2):
                ev = ledger.film_ev+step
                candidate = pipeline.render(flat, ExposureLedger(ledger.scene_ev, ev, ledger.readout_ev),
                                            input_policy="xy", output_policy="oklch")
                brackets.append(panel(candidate.display.reshape(scene.shape),
                                       f"{case} | xy/oklch | film {ev:+g} EV | readout {ledger.readout_ev:+g} EV"))
                bracket_records.append(candidate.report)
            write_image(root / "overview-film-brackets.png", np.concatenate(brackets))
            entry["film_brackets"] = bracket_records
    technical = root / "technical"
    removed = []
    for path in technical.glob("*.pfm"):
        if research_storage.is_link(path) or path.resolve().parent != technical.resolve():
            raise ValueError("Unsafe technical proxy cleanup path")
        removed.append({"name": path.name, "bytes": path.stat().st_size, "sha256": digest(path)})
        path.unlink()
    entry.update(status="complete", pruned_regenerable_proxies=removed,
                 visual_review="pending_separate_review_record")
    save_json(root / "report.json", entry)
    LOG.info("%s: done, %d regenerable proxies pruned", case, len(removed))
    return entry


def run(output, cases=(), ledger=ExposureLedger(), *, curve_policy="original"):
    if not isinstance(ledger, ExposureLedger):
        raise ValueError("Expected an ExposureLedger")
    if abs(ledger.film_ev) > 14:
        raise ValueError("Film EV bracket requires a center within [-14,14]")
    if len(set(cases)) != len(cases) or any(c not in raw.CORPUS for c in cases):
        raise ValueError("Unknown or duplicate corpus case")
    output = research_storage.validate_output(REPO, output)
    started = time.perf_counter()
    pipeline = SceneFilmPipeline(curve_policy=curve_policy)
    original = SceneFilmPipeline() if curve_policy == "monotone" else None
    producers = {p.name: digest(p) for p in (
        Path(__file__), REPO / "tools/film_exposure_reference.py", REPO / "tools/film_gamut_reference.py",
        REPO / "tools/optical_material_reference.py", REPO / "tools/optical_readout_reference.py",
        REPO / "tools/forward_mapping_reference.py", REPO / "tools/film_material_reference.py",
        REPO / "tools/optical_curve_repair_reference.py")}
    report = {"schema": SCHEMA, "status": "running", "app_changed": False,
              "pin": optical.mapping.PIN, "sources": pipeline.runtime.sources,
              "producers_sha256": producers, "exposure_ledger": ledger.report(),
              "reuse": optical.dependency.POLICY, "controls": controls(pipeline), "cases": [],
              "scope": "restricted_band_processed_E100_with_authored_technical_gamut_policies",
              "curve_policy": curve_policy,
              "limits": ["absolute_film_scale_unknown", "E100_sensitivity_provenance_unresolved",
                         "negative_paper_missing_spectra_parked", "no_spatial_or_grain_integration",
                         "no_material_tail_extrapolation_or_automatic_whitening"]}
    output.mkdir()
    save_json(output / "report.json", report)
    try:
        for case in cases:
            report["cases"].append(evaluate_case(pipeline, output, case, ledger, original))
            save_json(output / "report.json", report)
        if any(digest(REPO / "tools" / name) != sha for name, sha in producers.items()):
            raise ValueError("Pipeline producer changed during execution")
        if optical.dependency.verify() != report["sources"]:
            raise ValueError("Pinned optical sources changed during execution")
        report["status"] = "complete"
        report["decision"] = "assembled_offline_pipeline_review_photography_before_promotion"
    except Exception:
        report["status"] = "failed"
        LOG.exception("Pipeline batch failed")
        raise
    finally:
        report["seconds"] = time.perf_counter()-started
        save_json(output / "report.json", report)
    print(json.dumps({"status": report["status"], "seconds": report["seconds"],
                      "cases": [{"case": c["case"], "status": c["status"]} for c in report["cases"]]}))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cases", nargs="+", choices=raw.CORPUS, default=[])
    parser.add_argument("--scene-ev", type=float, default=0.)
    parser.add_argument("--film-ev", type=float, default=0.)
    parser.add_argument("--readout-ev", type=float, default=0.)
    parser.add_argument("--curve-policy", choices=("original", "monotone"), default="original")
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    run(args.output, args.cases, ExposureLedger(args.scene_ev, args.film_ev, args.readout_ev), curve_policy=args.curve_policy)
