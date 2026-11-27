"""Finished-tone target feasibility on neutral controls; no renderer/default changes."""

import argparse
import json
import logging
from pathlib import Path
import sys

import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import raw_baseline_reference as baseline
from tools import research_storage
from tools.character_foundation_reference import ColorMetrology
from tools.clipped_highlight_reference import digest
from tools.curve_reference import reference_curve
from tools.halation_reference import save_json

TARGET = REPO / "docs/scene-to-film/finished-tone-target-v1.proposed.json"
LOG = logging.getLogger("finished-tone-reference")


def validate_target(target):
    if (target.get("schema") != "dfee.finished-tone-target.v1"
            or target.get("status") != "proposed_not_a_rendering_default"
            or target.get("readout_ev") != 0 or target.get("view_ev") != 0):
        raise ValueError("Unsupported finished-tone target")
    if target.get("view") != {"config": baseline.CONFIG, "display": baseline.DISPLAY, "view": baseline.VIEW}:
        raise ValueError("Target belongs to a different display reference")
    anchors = target["anchors"]
    values = np.array([[r["ev"], r["min_y"], r["max_y"]] for r in anchors], dtype=float)
    if (values.shape != (8, 3) or not np.isfinite(values).all() or np.any(np.diff(values[:, 0]) <= 0)
            or np.any(values[:, 1] < 0) or np.any(values[:, 2] > 1)
            or np.any(values[:, 1] >= values[:, 2])):
        raise ValueError("Malformed target anchors")
    knots = np.array(target["proposal"]["knots"], dtype=float)
    if (knots.ndim != 2 or knots.shape[1] != 2 or not 2 <= len(knots) <= 16
            or not np.isfinite(knots).all() or np.any(np.diff(knots, axis=0) <= 0)
            or np.any(np.abs(knots[:, 0]) > 16) or np.any(np.abs(knots[:, 1]) > 20)
            or np.any(np.abs(knots[:, 1] - knots[:, 0]) > 4)):
        raise ValueError("Proposal outside existing native curve bounds")
    slope = target["midtone_logY_slope"]
    if (not np.isfinite([slope[k] for k in ("at_ev", "difference_step_ev", "min", "max")]).all()
            or not 0 < slope["difference_step_ev"] <= 1 or not 0 < slope["min"] < slope["max"]):
        raise ValueError("Malformed composite slope target")


def neutral_curve(knots, coordinates):
    coordinates = np.asarray(coordinates, dtype=float)
    if (coordinates.ndim != 1 or not coordinates.size or not np.isfinite(coordinates).all()
            or np.any(np.abs(coordinates) > 16)):
        raise ValueError("Neutral control EV outside finite [-16,16]")
    # Match the native float input and actual rounded PCS luminance convention.
    inputs = np.repeat((.18 * np.exp2(coordinates)).astype(np.float32)[:, None], 3, axis=1)
    actual_ev = np.log2((inputs.astype(float) @ baseline.PROPHOTO_TO_PCS[1]) / .18)
    output_ev, _ = reference_curve(knots, actual_ev)
    return (inputs * np.exp2(output_ev - actual_ev)[:, None]).astype(np.float32).reshape(-1, 1, 3)


def evaluate(knots, target, view, metrology):
    slope = target["midtone_logY_slope"]
    center, step = slope["at_ev"], slope["difference_step_ev"]
    evs = [r["ev"] for r in target["anchors"]] + [center - step, center + step]
    source = neutral_curve(knots, evs)
    before = baseline.array_sha256(source)
    shown = view.render(source)
    y = [metrology.measure(pixel[0], display=True)["Y_D65"] for pixel in shown]
    if baseline.array_sha256(source) != before or min(y[-2:]) <= 0:
        raise ValueError("Invalid or mutating tone/view evaluation")
    rows = [{**r, "actual_y": v, "passed": r["min_y"] <= v <= r["max_y"]}
            for r, v in zip(target["anchors"], y[:8], strict=True)]
    derivative = float(np.log2(y[-1] / y[-2]) / (2 * step))
    grid = np.linspace(-16, 16, 2049)
    values, derivatives = reference_curve(knots, grid)
    if not np.isfinite(values).all() or np.min(derivatives) <= 0 or np.any(np.diff(values) <= 0):
        raise ValueError("Nonmonotone sampled reference proposal")
    return {"anchors": rows, "composite_logY_slope": derivative,
        "slope_passed": slope["min"] <= derivative <= slope["max"],
        "target_passed": all(r["passed"] for r in rows) and slope["min"] <= derivative <= slope["max"],
        "sampled_scene_slope_min": float(min(derivatives)), "knots": knots,
        "scope": "neutral_tone_and_view_only_not_palette_or_photographic_qualification"}


def run(output, controls):
    target = json.loads(TARGET.read_text())
    validate_target(target)
    retained = json.loads(controls.read_text())
    if retained.get("schema") != "dfee.float-raw-controls.v1" or retained.get("status") != "complete":
        raise ValueError("Expected completed native synthetic controls")
    output = research_storage.validate_output(REPO, output)
    view, metrology = baseline.AcesView(), ColorMetrology()
    results, replay_errors = {}, {}
    for name in ("identity", "curve01-gentle", "curve01-standard", "curve01-firm"):
        control = retained["curve01_controls"][name]
        knots, samples = control["profile"]["tone_ev_curve"], control["samples"]
        if control["tail_policy"] != "unit_slope_linear_extrapolation":
            raise ValueError("Unexpected retained curve tail policy")
        expected = np.array([s["tone_only_output"] for s in samples], np.float32).reshape(-1, 1, 3)
        replay = neutral_curve(knots, [s["input_ev"] for s in samples])
        error = float(np.max(np.abs(replay - expected)))
        relative = float(np.max(np.abs(replay - expected) / np.maximum(np.abs(expected), 1e-10)))
        if relative > 3e-6:
            raise ValueError("Reference tone replay disagrees with retained native samples")
        replay_errors[name] = {"maximum_absolute_error": error, "maximum_relative_error": relative}
        results[name] = evaluate(knots, target, view, metrology)
        LOG.info("%s: %d/8 anchors, composite slope %.4f", name,
                 sum(r["passed"] for r in results[name]["anchors"]), results[name]["composite_logY_slope"])
    results["proposal"] = evaluate(target["proposal"]["knots"], target, view, metrology)
    candidate = retained.get("finished_tone_controls", {}).get("finished-tone01")
    verification = verify_native_candidate(candidate, retained["curve01_controls"]["curve01-standard"], target) if candidate else None
    LOG.info("proposal: %d/8 anchors, composite slope %.4f; native/photo review still required",
             sum(r["passed"] for r in results["proposal"]["anchors"]), results["proposal"]["composite_logY_slope"])
    if not np.array_equal(view.render(np.zeros((1, 1, 3), np.float32)), np.zeros((1, 1, 3), np.float32)):
        raise ValueError("Exact viewed black failed")
    output.mkdir()
    save_json(output / "report.json", {"schema": "dfee.finished-tone-reference.v1", "status": "complete",
        "target": target, "target_sha256": digest(TARGET), "runner_sha256": digest(Path(__file__)),
        "native_controls": str(controls), "native_controls_sha256": digest(controls),
        "view": view.provenance, "metrology": metrology.provenance, "native_replay_errors": replay_errors,
        "results": results, "app_changed": False, "photographic_review": "not_performed",
        "proposal_native_verification": verification or "required_before_photographic_batch"})


def verify_native_candidate(control, standard, target):
    expected = json.loads(json.dumps(standard["profile"]))
    expected.update(id=target["proposal"]["id"], tone_ev_curve=target["proposal"]["knots"])
    if control["profile"] != expected or control["tail_policy"] != "unit_slope_linear_extrapolation":
        raise ValueError("Native candidate changed the declared curve/palette contract")
    samples = control["samples"]
    numeric = np.array([[s["input_ev"], s["output_ev"], s["derivative"],
        s["finite_difference"], *s["tone_only_output"]] for s in samples], dtype=float)
    if numeric.shape != (257, 7) or not np.isfinite(numeric).all():
        raise ValueError("Malformed or nonfinite native candidate samples")
    grid = np.array([s["input_ev"] for s in samples])
    if not np.array_equal(grid, np.linspace(-16,16,257)):
        raise ValueError("Missing native candidate response grid")
    values, slopes = reference_curve(expected["tone_ev_curve"],grid)
    errors = {"value": float(np.max(np.abs(values-[s["output_ev"] for s in samples]))),
        "derivative": float(np.max(np.abs(slopes-[s["derivative"] for s in samples]))),
        "finite_difference": float(np.max(np.abs(slopes-[s["finite_difference"] for s in samples]))),
        "tone_rgb": float(np.max(np.abs(neutral_curve(expected["tone_ev_curve"],grid).reshape(-1,3)
            - np.array([s["tone_only_output"] for s in samples]))))}
    if errors["value"] > 2e-12 or errors["derivative"] > 2e-12 or errors["finite_difference"] > 2e-5 or errors["tone_rgb"] > 1e-6:
        raise ValueError("Native finished tone disagrees with the independent reference")
    if len(control["joins"]) != len(expected["tone_ev_curve"]):
        raise ValueError("Missing native candidate join checks")
    for knot, join in zip(expected["tone_ev_curve"], control["joins"], strict=True):
        if (not np.isfinite([join[k] for k in ("input_ev", "value", "left_derivative", "right_derivative")]).all()
                or join["input_ev"] != knot[0] or abs(join["value"]-knot[1]) > 1e-12
                or abs(join["left_derivative"]-join["right_derivative"]) > 1e-6):
            raise ValueError("Native finished-tone join mismatch")
    return {"passed": True, "errors": errors, "profile": control["profile"]}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--controls", type=Path, required=True)
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    run(args.output, args.controls)
