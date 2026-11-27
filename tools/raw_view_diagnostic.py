"""Isolate technical RAW, explicit exposure and viewing; no film or fitted correction."""

import argparse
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
from tools import float_raw_reference as raw
from tools import raw_baseline_reference as baseline
from tools import research_storage
from tools.character_foundation_reference import ColorMetrology
from tools.clipped_highlight_reference import digest, load_crop, panel
from tools.halation_reference import save_json
from tools.tone_readout_reference import prune_proxies

LOG = logging.getLogger("raw-view-diagnostic")


def parse_probe(text):
    name, x, y = text.split(":")
    x, y = float(x), float(y)
    if not name or not np.isfinite([x, y]).all() or not 0 <= x <= 1 or not 0 <= y <= 1:
        raise ValueError("Probe must be NAME:X:Y with finite normalized coordinates")
    return name, x, y


def probe_rgb(image, x, y):
    """Average a fixed 5x5 proxy patch; this is a review coordinate, not a mask."""
    baseline.rgb_array(image)
    h, w = image.shape[:2]
    px, py = min(w-1, int(x*w)), min(h-1, int(y*h))
    patch = image[max(0, py-2):min(h, py+3), max(0, px-2):min(w, px+3)]
    return patch.mean(axis=(0, 1), dtype=np.float64)


def compare_fields(left, right):
    if left.shape != right.shape:
        raise ValueError("Comparison geometry changed")
    difference = np.abs(left.astype(np.float64) - right.astype(np.float64))
    return {"max_abs_difference": float(difference.max()),
            "mean_abs_difference": float(difference.mean()),
            "changed_channels": int(np.count_nonzero(difference))}


def color_matrix_comparison(context):
    """DNG's inverse ColorMatrix/Bradford alternative, not a replacement calibration.

    Match the existing native no-forward branch's normalization. The selected
    forward transform remains authoritative for the retained technical scene.
    """
    profile = context["profile"]
    weight = context["calibration_weight_first"]
    first = baseline.matrix3(profile["color1"])
    second = baseline.matrix3(profile["color2"]) if profile["has_color2"] else first
    color = weight * first + (1-weight) * second
    x, y = context["inferred_white_xy"]
    source = np.array([x/y, 1., (1-x-y)/y])
    d50 = np.array([.3457/.3585, 1., (1-.3457-.3585)/.3585])
    adaptation = np.linalg.solve(baseline.BRADFORD,
        np.diag((baseline.BRADFORD @ source) / (baseline.BRADFORD @ d50)) @ baseline.BRADFORD)
    pcs_to_camera = color @ adaptation
    scale = np.max(pcs_to_camera @ d50)
    alternative = np.linalg.solve(baseline.PROPHOTO_TO_PCS, np.linalg.inv(pcs_to_camera/scale))
    selected = baseline.matrix3(context["camera_to_working_matrix"])
    return alternative @ np.linalg.inv(selected), alternative


def evaluate(output, source, probes, evs, compare_color_matrix=False):
    output = research_storage.validate_output(REPO, output)
    if not source.is_file() or not probes or len(probes) > 4 or len({p[0] for p in probes}) != len(probes):
        raise ValueError("Need an existing RAW and 1-4 uniquely named probes")
    if not evs or len(evs) > 5 or len(set(evs)) != len(evs):
        raise ValueError("Need 1-5 unique exposure values")
    evs = [baseline.validate_ev(ev) for ev in evs]
    view, metrology = baseline.AcesView(), ColorMetrology()
    output.mkdir()
    started = time.perf_counter()
    report = {"schema": "dfee.raw-view-diagnostic.v1", "status": "running",
        "source": str(source.resolve()), "source_sha256": digest(source),
        "runner_sha256": digest(Path(__file__)), "native_sha256": digest(raw.EXE),
        "film_applied": False, "app_changed": False, "automatic_exposure": False,
        "exposure_ev": evs, "exposure_scope": "uniform scene gain before viewing; not stock calibration",
        "probes": probes, "probe_scope": "5x5 technical overview patches, same coordinates at every stage",
        "view": view.provenance, "metrology": metrology.provenance,
        "diagnostic_srgb": "matrix, clip linear RGB to [0,1], encode once; not preferred baseline",
        "color_matrix_comparison": compare_color_matrix,
        "visual_review": "pending; numerical completion is not photographic acceptance", "modes": {}}
    save_json(output / "report.json", report)
    scenes, regions = {}, None
    try:
        for mode in ("off", "on"):
            LOG.info("%s: technical decode, repair %s, no character recipe", source.name, mode)
            technical = output / mode
            regions, trace = raw.run_case(source, technical, mode, regions, bounded=True, clip_policy="auto")
            names = ["overview", *[f"crop{i}" for i in range(len(regions))]]
            data = {name: load_crop(technical, name + ".pfm") for name in names}
            scenes[mode] = data
            entry = {"repair": trace["repair"], "technical_context": trace["capture"]["technical_context"],
                "source_cfa_sha256": trace["source_cfa_sha256"], "seconds": trace["seconds"],
                "scene": baseline.stats(data["overview"]), "views": []}
            report["modes"][mode] = entry
            if compare_color_matrix:
                conversion, alternative = color_matrix_comparison(entry["technical_context"])
                entry["alternative_camera_to_working"] = alternative.tolist()
                entry["alternative_scope"] = "DNG inverse ColorMatrix diagnostic; not ground truth or approved replacement"
                data["alternative-overview"] = data["overview"] @ conversion.T
            marked = np.rint(np.clip(baseline.legacy_view(data["overview"], 1)[:, :, ::-1], 0, 1)*255).astype(np.uint8)
            h, w = marked.shape[:2]
            for probe_name, x, y in probes:
                px, py = min(w-1, int(x*w)), min(h-1, int(y*h))
                cv2.circle(marked, (px, py), 7, (0, 0, 255), 1)
                cv2.putText(marked, probe_name, (max(0, px-25), max(12, py-12)),
                    cv2.FONT_HERSHEY_SIMPLEX, .4, (255, 255, 255), 1)
            baseline.write_png(output / f"{mode}-probe-locations.png", marked[:, :, ::-1]/255.)
            original_hash = baseline.array_sha256(data["overview"])
            for name, scene in data.items():
                rows = []
                for ev in evs:
                    exposed = scene.astype(np.float64) * 2.**ev
                    aces, diagnostic = view.render(exposed), baseline.legacy_view(exposed)
                    identity = f"{mode} alternative" if name == "alternative-overview" else mode
                    rows.append(np.concatenate([panel(aces, f"ACES | {identity} | {ev:+g} EV"),
                        panel(diagnostic, f"clipped sRGB | {identity} | {ev:+g} EV")], axis=1))
                    if name in ("overview", "alternative-overview"):
                        measurements = []
                        for probe_name, x, y in probes:
                            before = probe_rgb(scene, x, y)
                            placed = probe_rgb(exposed, x, y)
                            shown = probe_rgb(aces, x, y)
                            simple = probe_rgb(diagnostic, x, y)
                            measurements.append({"name": probe_name, "technical_rgb": before.tolist(),
                                "exposed_rgb": placed.tolist(), "aces_encoded_rgb": shown.tolist(),
                                "diagnostic_encoded_rgb": simple.tolist(),
                                "technical": metrology.measure(before), "exposed": metrology.measure(placed),
                                "aces_display": metrology.measure(shown, display=True),
                                "diagnostic_display": metrology.measure(simple, display=True)})
                        entry["views"].append({"scene": name, "ev": ev, "aces": baseline.stats(aces),
                            "diagnostic": baseline.stats(diagnostic), "probes": measurements})
                        prefix = mode if name == "overview" else f"{mode}-alternative"
                        baseline.write_png(output / f"{prefix}-aces-{ev:+g}.png", aces)
                        baseline.write_png(output / f"{prefix}-diagnostic-{ev:+g}.png", diagnostic)
                baseline.write_png(output / f"{mode}-{name}-comparison.png", np.concatenate(rows, axis=0))
            if original_hash != baseline.array_sha256(data["overview"]):
                raise ValueError("Viewing mutated technical samples")
            entry["pruned_regenerable_proxies"] = prune_proxies(technical)
            save_json(output / "report.json", report)
        if report["modes"]["off"]["source_cfa_sha256"] != report["modes"]["on"]["source_cfa_sha256"]:
            raise ValueError("Repair comparison received different captured observations")
        report["repair_difference"] = {name: compare_fields(scene, scenes["on"][name])
            for name, scene in scenes["off"].items()}
        if digest(source) != report["source_sha256"]:
            raise ValueError("Source changed during evaluation")
        report["status"] = "complete"
    except Exception as error:
        report.update(status="failed", error_type=type(error).__name__, error=str(error))
        raise
    finally:
        report["seconds"] = time.perf_counter() - started
        save_json(output / "report.json", report)
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--probe", type=parse_probe, action="append", required=True)
    parser.add_argument("--ev", type=float, nargs="+", default=[0., 1., 2.])
    parser.add_argument("--color-matrix-comparison", action="store_true")
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    evaluate(args.output, args.source, args.probe, args.ev, args.color_matrix_comparison)


if __name__ == "__main__":
    main()
