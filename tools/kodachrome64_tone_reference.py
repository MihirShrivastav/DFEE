"""Independent authored Kodachrome tone trial; offline, guarded, palette-neutral."""

import argparse
import json
import logging
from pathlib import Path
import subprocess
import sys

import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import float_raw_reference as raw
from tools import raw_baseline_reference as baseline
from tools import research_storage
from tools.character_foundation_reference import ColorMetrology
from tools.clipped_highlight_reference import digest, load_crop, panel
from tools.curve_reference import reference_curve
from tools.film_character_reference import verify_character, write_png
from tools.finished_tone_reference import neutral_curve
from tools.halation_reference import save_json
from tools.portra_character_reference import CASES, REVIEW_EV
from tools.tone_readout_reference import prune_proxies

BUILD = raw.EXE.parent.parent
EXE = raw.EXE.with_name("dfee_kodachrome64_tone_reference.exe")
TARGET = REPO / "docs/scene-to-film/kodachrome64-tone-target-v1.proposed.json"
SOURCE = BUILD / "research-vendor/kodachrome64/e88-2009_06.pdf"
LOG = logging.getLogger("kodachrome64-tone")


def validate_target(target):
    if (target.get("schema") != "dfee.kodachrome64-tone-target.v1"
            or target.get("status") != "offline_authored_tone_candidate_not_stock_calibration"
            or target.get("readout_ev") != 0 or target.get("view_ev") != 0
            or target.get("view") != {"config": baseline.CONFIG, "display": baseline.DISPLAY, "view": baseline.VIEW}):
        raise ValueError("Unsupported target, exposure or viewing reference")
    anchors = np.array([[a[k] for k in ("ev", "min_y", "max_y")] for a in target["anchors"]], float)
    if (anchors.shape != (11, 3) or not np.isfinite(anchors).all()
            or np.any(np.diff(anchors[:, 0]) <= 0) or np.any(anchors[:, 1] < 0)
            or np.any(anchors[:, 2] > 1) or np.any(anchors[:, 1] >= anchors[:, 2])):
        raise ValueError("Malformed absolute tone targets")
    proposal = target["proposal"]
    knots = np.array(proposal["knots"], float)
    if (knots.ndim != 2 or knots.shape[1] != 2 or not 2 <= len(knots) <= 16
            or not np.isfinite(knots).all() or np.any(np.diff(knots, axis=0) <= 0)
            or np.any(np.abs(knots[:, 0]) > 16) or np.any(np.abs(knots[:, 1]) > 20)
            or np.any(np.abs(knots[:, 1] - knots[:, 0]) > 4)
            or proposal["id"] != "authored:kodachrome64-tone.v1"
            or proposal["recipe"] != "kodachrome64-tone01"
            or proposal["physical_density_fit"] is not False
            or proposal["spatial_and_grain_enabled"] is not False):
        raise ValueError("Invalid tone-only proposal")
    slope = target["midtone_logY_slope"]
    if (not np.isfinite([slope[k] for k in ("at_ev", "difference_step_ev", "min", "max")]).all()
            or not -15 <= slope["at_ev"] <= 15 or not 0 < slope["difference_step_ev"] <= 1
            or not 0 < slope["min"] < slope["max"]):
        raise ValueError("Malformed slope target")


def verify_source(path, source):
    if path.stat().st_size != source["bytes"] or digest(path) != source["sha256"]:
        raise ValueError("Primary source cache differs from the pinned reviewed PDF")
    if source["digitized"] is not False:
        raise ValueError("No numeric Kodak density digitization has been qualified")


def verify_controls(control, target):
    proposal = target["proposal"]
    if (control.get("schema") != "dfee.kodachrome64-tone-controls.v1"
            or control.get("status") != "complete" or control["knots"] != proposal["knots"]
            or control["profile_id"] != proposal["id"] or control["recipe"] != proposal["recipe"]
            or control["palette_identity"] is not True
            or control["tail_policy"] != "unit_slope_linear_extrapolation"
            or control["black_exact"] is not True or control["disabled_exact"] is not True
            or control["app_changed"] is not False or control["stock_calibrated"] is not False):
        raise ValueError("Native control contract mismatch")
    rows = control["samples"]
    grid = np.array([r["input_ev"] for r in rows])
    if not np.array_equal(grid, np.linspace(-16, 16, 257)):
        raise ValueError("Missing complete exposure ramp")
    values, slopes = reference_curve(proposal["knots"], grid)
    native = np.array([[r["output_ev"], r["derivative"], r["finite_difference"]] for r in rows])
    expected = np.column_stack([values, slopes, slopes])
    errors = np.max(np.abs(native - expected), axis=0)
    rgb = np.array([r["output_rgb"] for r in rows])
    replay = neutral_curve(proposal["knots"], grid).reshape(-1, 3)
    rgb_relative = float(np.max(np.abs(rgb - replay) / np.maximum(np.abs(replay), 1e-12)))
    if (not np.isfinite(native).all() or not np.isfinite(rgb).all()
            or np.any(errors > [2e-12, 2e-12, 2e-5]) or rgb_relative > 5e-6):
        raise ValueError("Native tone differs from independent SciPy replay")
    if len(control["joins"]) != len(proposal["knots"]):
        raise ValueError("Missing joins")
    for knot, join in zip(proposal["knots"], control["joins"], strict=True):
        if (join["input_ev"] != knot[0] or join["value"] != knot[1]
                or not np.isfinite([join["left_derivative"], join["right_derivative"]]).all()
                or abs(join["left_derivative"] - join["right_derivative"]) > 1e-6):
            raise ValueError("Discontinuous join")
    if len(control["stress"]) != 18:
        raise ValueError("Missing signed/HDR/colored stress controls")
    for row in control["stress"]:
        exposed = np.array(row["exposed"])
        if not np.array_equal(exposed, np.array(row["input"]) * np.exp2(row["film_ev"])):
            raise ValueError("Exposure scaling changed")
        y = exposed @ baseline.PROPHOTO_TO_PCS[1]
        ev = np.log2(y / .18) if y > 0 else 0
        mapped, _ = reference_curve(proposal["knots"], np.array([ev]))
        expected = exposed * np.exp2(mapped[0] - ev) if y > 0 else exposed
        if not np.allclose(row["output"], expected, rtol=5e-6, atol=1e-9):
            raise ValueError("Tone altered colored ratios or nonpositive-Y bypass")
    return {"curve_absolute_errors": errors.tolist(), "rgb_max_relative_error": rgb_relative,
            "samples": len(rows), "joins": len(control["joins"]), "stress": len(control["stress"])}


def evaluate(target, view):
    spec = target["midtone_logY_slope"]
    center, step = spec["at_ev"], spec["difference_step_ev"]
    grid = [a["ev"] for a in target["anchors"]] + [center - step, center + step]
    source = neutral_curve(target["proposal"]["knots"], grid)
    before = baseline.array_sha256(source)
    shown = view.render(source)
    metrology = ColorMetrology()
    y = [metrology.measure(p[0], display=True)["Y_D65"] for p in shown]
    if baseline.array_sha256(source) != before or not np.isfinite(y).all() or min(y[-2:]) <= 0:
        raise ValueError("Invalid or mutating viewing transform")
    rows = [{**a, "actual_y": v, "passed": a["min_y"] <= v <= a["max_y"]}
            for a, v in zip(target["anchors"], y[:-2], strict=True)]
    slope = float(np.log2(y[-1] / y[-2]) / (2 * step))
    black = np.zeros((1, 1, 3), np.float32)
    if not np.array_equal(view.render(black), black):
        raise ValueError("Viewing does not preserve exact black")
    return {"anchors": rows, "composite_logY_slope": slope,
            "target_passed": all(r["passed"] for r in rows) and spec["min"] <= slope <= spec["max"],
            "source_unchanged": True, "black_exact": True}


def verify_photo_contract(native, prior, target):
    scene = native["scene_input"]
    if any(scene[key] != prior["scene_input"][key] for key in ("source_identity", "statistics", "geometry")):
        raise ValueError("Technical scene changed relative to the retained camera baseline")
    profiles = {entry["variant"]: entry["profile"] for entry in native["character"]}
    expected = json.loads(json.dumps(profiles["identity"]))
    expected.update(id=target["proposal"]["id"], tone_ev_curve=target["proposal"]["knots"])
    if profiles["tone"] != expected:
        raise ValueError("Tone candidate changed the identity palette")
    for entry in native["character"]:
        if entry["profile"] != profiles[entry["variant"]]:
            raise ValueError("Profile changed between photographic grids")


def render_case(output, case, view):
    # Reuse only the source identity, crop geometry and explicit review placement,
    # not another material's coefficients or image-dependent look fitting.
    prior_root = "portra-native-night-20261127" if case == "night" else "portra-native-camera-20261127"
    prior = json.loads((REPO / "test-outputs" / prior_root / case / "technical/report.json").read_text())
    x, y, w, h = prior["regions"][0]
    regions = [[x + (w - 160) // 2, y + (h - 160) // 2, 160, 160]]
    ev = baseline.validate_ev(REVIEW_EV[case])
    variants = [{"id": "identity", "recipe": "identity", "film_ev": ev},
                {"id": "tone", "recipe": "kodachrome64-tone01", "film_ev": ev}]
    technical = output / "technical"
    LOG.info("%s: fixed placement %+.1f EV; no palette, readout adjustment or spatial effects", case, ev)
    _, transport = raw.run_case(Path("E:/new_raws") / CASES[case], technical, "on", regions=regions,
        bounded=True, clip_policy="auto", camera_color="inverse-color-matrix", technical_long_edge=320,
        character={"long_edge": 320, "crop_edge": 160, "trace_samples": True, "variants": variants})
    native = json.loads((technical / "report.json").read_text())
    verify_photo_contract(native, prior, json.loads(TARGET.read_text()))
    images = {}
    for entry in native["character"]:
        key = (entry["variant"], entry["region"])
        if key in images or key[0] not in ("identity", "tone") or key[1] not in ("overview", "crop0"):
            raise ValueError("Unexpected photographic variant/grid")
        if entry["film_ev"] != ev or entry["recipe"] != ("identity" if key[0] == "identity" else "kodachrome64-tone01"):
            raise ValueError("Photographic exposure/recipe changed")
        image = load_crop(technical, entry["filename"])
        verify_character(entry, native["scene_input"], image)
        images[key] = image
    if len(images) != 4:
        raise ValueError("Missing fixed photographic comparison")
    pruned = prune_proxies(technical)
    outputs = []
    for region in ("overview", "crop0"):
        panels = []
        for variant in ("identity", "tone"):
            source = images[variant, region]
            before = baseline.array_sha256(source)
            display = view.render(source)
            if baseline.array_sha256(source) != before:
                raise ValueError("Viewing mutated material samples")
            label = f"{variant} {ev:+g}EV" if region == "crop0" else f"{variant} | input{ev:+g} out+0"
            panels.append(panel(display, label))
            outputs.append({"region": region, "variant": variant, "source_sha256": before,
                            "display_min": float(display.min()), "display_max": float(display.max())})
        write_png(output / f"{region}.png", np.concatenate(panels, axis=1))
    return {"case": case, "source": CASES[case], "input_placement_ev": ev,
            "placement_origin": "explicit_fixed_prior_review_placement_not_stock_fitting",
            "readout_ev": 0, "view_ev": 0, "seconds": transport["seconds"],
            "source_identity": native["scene_input"]["source_identity"],
            "technical_scene_matches_prior": True,
            "outputs": outputs, "pruned_proxies": pruned, "visual_review": "pending"}


def run(output, case=None):
    if case is not None and case not in ("flower", "portrait", "night"):
        raise ValueError("Unknown photographic case")
    target = json.loads(TARGET.read_text())
    validate_target(target)
    verify_source(SOURCE, target["source"])
    output = research_storage.validate_output(REPO, output)
    native_sha = digest(EXE)
    controls = json.loads(subprocess.run([str(EXE)], capture_output=True, text=True, check=True).stdout)
    verification = verify_controls(controls, target)
    view = baseline.AcesView()
    results = evaluate(target, view)
    if not results["target_passed"]:
        raise ValueError(f"Authored tonal target failed: {results}")
    output.mkdir()
    report = {"schema": "dfee.kodachrome64-tone-reference.v1", "status": "running",
        "target": target, "target_sha256": digest(TARGET), "runner_sha256": digest(Path(__file__)),
        "native_controls_sha256": native_sha, "raw_executable_sha256": digest(raw.EXE),
        "view": view.provenance, "verification": verification, "results": results,
        "app_changed": False, "palette": "identity", "stock_calibrated": False,
        "decision": "pending_photographic_review", "limitations": [
            "authored_positive_appearance_not_digitized_Status_A_density",
            "no_K64_color_or_texture_yet", "no_recovered_illuminant_spectrum_or_highlight_brightness"]}
    save_json(output / "report.json", report)
    try:
        if case:
            report["photograph"] = render_case(output, case, view)
        if digest(EXE) != native_sha or digest(raw.EXE) != report["raw_executable_sha256"]:
            raise ValueError("Native producer changed during evaluation")
        report["status"] = "complete"
    except Exception:
        report["status"] = "failed"
        LOG.exception("Kodachrome tone evaluation failed")
        raise
    finally:
        save_json(output / "report.json", report)
    LOG.info("11/11 neutral anchors pass; composite slope %.4f", results["composite_logY_slope"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--case", choices=("flower", "portrait", "night"))
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    run(args.output, args.case)
