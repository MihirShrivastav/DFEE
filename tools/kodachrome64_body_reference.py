"""Whole-response contrast and family diagnostics for an offline K64 tonal study."""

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
from tools import kodachrome64_shoulder_reference as shoulder
from tools import research_storage
from tools.halation_reference import save_json

color = shoulder.color
LOG = logging.getLogger("k64-body")
NAMES = ("original", "mild", "body", "body-mild")
RECIPES = (*shoulder.RECIPES[:2], "kodachrome64-body01", "kodachrome64-body-mild01")
REGIONS = (("deep", -8, -5), ("shadow", -5, -3), ("lower-middle", -3, -1),
           ("central", -1, 1), ("bright", 1, 3), ("upper", 3, 5), ("white", 5, 8))
FAMILIES = (("red", 30, .30), ("orange", 60, .30), ("yellow", 105, .30),
            ("green", 135, .30), ("cyan", 195, .30), ("blue", 255, .30),
            ("violet", 300, .30), ("magenta", 330, .30), ("brown-warm", 60, .16),
            ("skin-coordinate-control", 45, .08), ("neutral", 0, 0))
ROIS = {"flower":[2588,1732,128,128], "portrait":[2035,1420,128,128],
        "daylight":[5800,4100,128,128], "reflective":[4758,1687,128,128],
        "night":[3489,391,128,128], "boat":[2300,3300,128,128]}


def verify_profiles(profiles):
    if set(profiles) != set(NAMES):
        raise ValueError("Incomplete body controls")
    original = profiles["original"]
    target = json.loads(color.tone.TARGET.read_text())["proposal"]["knots"]
    mild = profiles["mild"]
    expected_mild = [[x, y-{2:.25, 3:.30, 5:.25}.get(x, 0)] for x, y in target]
    if (original["id"] != "authored:kodachrome64-character.v1" or original["enabled"] is not True
            or original["tone_ev_curve"] != target
            or mild["id"] != "authored:kodachrome64-shoulder-mild.v1" or mild["enabled"] is not True
            or mild["tone_ev_curve"] != expected_mild
            or mild["zones_shadow_mid_highlight"] != original["zones_shadow_mid_highlight"]):
        raise ValueError("Original or mild comparison changed")
    for name in ("body", "body-mild"):
        base = profiles["original" if name == "body" else "mild"]
        expected = [[x, y+{-2:-.05, -1:-.20, 1:.10}.get(x, 0)] for x, y in base["tone_ev_curve"]]
        if (profiles[name]["id"] != f"authored:kodachrome64-{name}.v1"
                or profiles[name]["enabled"] is not True
                or profiles[name]["tone_ev_curve"] != expected
                or profiles[name]["zones_shadow_mid_highlight"] != base["zones_shadow_mid_highlight"]):
            raise ValueError("Body comparison changed unrelated controls")


def native_samples(samples):
    rgb = np.asarray(samples, np.float32)
    if (rgb.ndim != 2 or rgb.shape[1] != 3 or not 1 <= len(rgb) <= 20000
            or not np.isfinite(rgb).all() or np.max(np.abs(rgb)) > 1e20):
        raise ValueError("Invalid body sample payload")
    result = subprocess.run([str(color.tone.EXE), "--body-samples"],
        input=json.dumps({"schema":"dfee.k64-body-samples.v1", "samples":rgb.tolist()}),
        capture_output=True, text=True, check=True)
    data = json.loads(result.stdout)
    if (data.get("schema") != "dfee.k64-body-controls.v1" or set(data["rows"]) != set(NAMES)
            or data["app_changed"] is not False or data["stock_calibrated"] is not False):
        raise ValueError("Unexpected body contract")
    verify_profiles(data["profiles"])
    for name in NAMES:
        if len(data["rows"][name]) != len(rgb):
            raise ValueError("Body sample count mismatch")
        for row, source in zip(data["rows"][name], rgb, strict=True):
            if not np.array_equal(row["input"], source) or not np.array_equal(row["exposed"], source):
                raise ValueError("Body changed input/exposure")
    return data


def regional_contrast(ev, luminance):
    ev, y = np.asarray(ev, float), np.asarray(luminance, float)
    if (ev.shape != (129,) or y.shape != ev.shape or not np.isfinite([ev, y]).all()
            or not np.allclose(ev, np.linspace(-8, 8, 129), rtol=0, atol=1e-12)
            or np.any(y <= 0)):
        raise ValueError("Expected positive finite neutral Y on the fixed EV grid")
    f = np.log2(y)
    slopes = (f[2:]-f[:-2])/.25
    rows = []
    for name, low, high in REGIONS:
        indices = (ev[1:-1] >= low) & (ev[1:-1] <= high)
        a, b = round((low+8)*8), round((high+8)*8)
        rows.append({"region":name, "ev_interval":[low, high],
            "interval_logY_slope":float((f[b]-f[a])/(high-low)),
            "minimum_central_slope":float(slopes[indices].min()),
            "maximum_central_slope":float(slopes[indices].max())})
    return {"regions":rows, "minimum_quarter_stop_logY_step":float(np.diff(f[::2]).min()),
            "minimum_one_stop_logY_step":float(np.diff(f[::8]).min()),
            "strictly_increasing":bool(np.all(np.diff(y) > 0)),
            "grid_columns":["input_EV", "display_linear_Y", "log2_display_Y"],
            "grid":np.column_stack([ev, y, f]).tolist()}


def measured_arrays(rgb, meter, display=False):
    rgb = np.asarray(rgb, float)
    if rgb.ndim != 2 or rgb.shape[1] != 3 or not np.isfinite(rgb).all():
        raise ValueError("Invalid metrology buffer")
    if display:
        xyz = meter.colour.models.eotf_sRGB(rgb) @ meter.srgb_matrix.T
    else:
        xyz = rgb @ np.asarray(meter.provenance["scene_to_XYZ_D65"]).T
    lab = meter.colour.XYZ_to_Oklab(xyz)
    if not np.isfinite(lab).all():
        raise ValueError("Nonfinite color measurement")
    return xyz[:,1], lab


def family_diagnostics(coords, scene, shown, meter):
    sy, sl = measured_arrays(scene, meter)
    dy, dl = measured_arrays(shown, meter, display=True)
    lookup = {tuple(c):i for i, c in enumerate(coords)}
    result = []
    for name, hue, chroma in FAMILIES:
        rows, pairs = [], []
        for ev in (-4., -2., 0., 2., 4.):
            i = lookup[ev, chroma, float(hue)]
            metrics = []
            for y, lab in ((sy, sl), (dy, dl)):
                lightness = lab[i,0]
                c = float(np.hypot(*lab[i,1:]))
                metrics.extend([float(y[i]), float(lightness), c,
                                c/float(lightness) if lightness > 0 else None])
            rows.append([ev, *metrics])
            if chroma:
                j = lookup[ev, chroma, float((hue+15) % 360)]
                pairs.append({"ev":ev, "neighbor_hue":(hue+15) % 360,
                              "scene_Oklab_distance":float(np.linalg.norm(sl[i]-sl[j])),
                              "display_Oklab_distance":float(np.linalg.norm(dl[i]-dl[j]))})
        exposure_pairs = []
        for ev in np.arange(-4, 4, .25):
            a, b = [lookup[float(e), chroma, float(hue)] for e in (ev, ev+.25)] if chroma else (
                lookup.get((float(ev), 0., 0.)), lookup.get((float(ev+.25), 0., 0.)))
            if a is None or b is None:
                continue
            exposure_pairs.append({"ev":float(ev), "scene_delta_L":float(sl[b,0]-sl[a,0]),
                "display_delta_L":float(dl[b,0]-dl[a,0]),
                "scene_delta_C":float(np.hypot(*sl[b,1:])-np.hypot(*sl[a,1:])),
                "display_delta_C":float(np.hypot(*dl[b,1:])-np.hypot(*dl[a,1:]))})
        result.append({"family":name, "pointer_hue":hue, "pointer_C_over_L":chroma,
            "columns":["EV", "scene_Y", "scene_L", "scene_C", "scene_C_over_L",
                       "display_Y", "display_L", "display_C", "display_C_over_L"],
            "rows":rows, "neighbor_pairs":pairs, "quarter_stop_exposure_pairs":exposure_pairs,
            "appearance_qualified":False,
            "scope":"coordinate_controls_not_object_identification_or_historical_stock_measurements"})
    return result


def numerical(view):
    coordinates = color.atlas_coordinates()
    # Include low-chroma warm/brown control trajectories and neutrals at every step.
    coordinates = sorted(set(coordinates) | {(float(e), r, float(h)) for e in np.arange(-4, 4.01, .25)
        for r, h in ((.16,60), (0.,0))})
    data = native_samples(color.swatches(coordinates))
    meter = shoulder.audit.ColorMetrology()
    results, errors = {}, {}
    target = json.loads(color.tone.TARGET.read_text())
    grid = np.linspace(-8, 8, 129)
    neutral_inputs = np.repeat((.18*np.exp2(grid)).astype(np.float32)[:,None], 3, axis=1)
    native_neutrals = native_samples(neutral_inputs)
    for name in NAMES:
        rows, profile = data["rows"][name], data["profiles"][name]
        expected = color.replay(rows, profile)
        errors[name] = {}
        for stage, reference in expected.items():
            actual = np.asarray([r[stage] for r in rows])
            error = float(np.max(np.abs(actual-reference)/np.maximum(1, np.abs(reference))))
            if not np.isfinite(actual).all() or error > 5e-6:
                raise ValueError(f"Body independent replay failed: {name}/{stage}")
            errors[name][stage] = error
        neutral = np.array([r["output"] for r in native_neutrals["rows"][name]], np.float32).reshape(-1,1,3)
        reference_neutral = color.tone.neutral_curve(profile["tone_ev_curve"], grid)
        if not np.allclose(neutral, reference_neutral, rtol=2e-6, atol=1e-12):
            raise ValueError("Native full-profile neutral differs from independent tone response")
        before = color.baseline.array_sha256(neutral)
        neutral_shown = view.render(neutral)
        if before != color.baseline.array_sha256(neutral):
            raise ValueError("View mutated neutral samples")
        ys, _ = measured_arrays(neutral_shown[:,0], meter, display=True)
        contrast = regional_contrast(grid, ys)
        if not contrast["strictly_increasing"]:
            raise ValueError("Composite neutral response is not monotone")
        scene = np.array([r["output"] for r in rows], np.float32)
        before = color.baseline.array_sha256(scene)
        shown = view.render(scene.reshape(-1,1,3))[:,0]
        if before != color.baseline.array_sha256(scene):
            raise ValueError("View mutated family samples")
        anchors = [{**a, "actual_y":float(ys[round((a["ev"]+8)*8)]),
                    "passed":bool(a["min_y"] <= ys[round((a["ev"]+8)*8)] <= a["max_y"])}
                   for a in target["anchors"]]
        slope = float(np.log2(ys[65]/ys[63])/.25)
        results[name] = {"contrast":contrast, "gray_display_Y":float(ys[64]),
            "gray_logY_slope":slope, "authored_body_slope_window":[1.40,1.65],
            "authored_body_slope_pass":bool(1.40 <= slope <= 1.65) if name.startswith("body") else None,
            "original_targets":anchors, "families":family_diagnostics(coordinates, scene, shown, meter)}
    dense = np.linspace(-16,16,3201)
    for name in NAMES:
        mapped, slopes = color.tone.reference_curve(data["profiles"][name]["tone_ev_curve"], dense)
        if np.any(np.diff(mapped) <= 0) or np.any(slopes <= 0):
            raise ValueError("Nonmonotone scene response")
    stress = native_samples([[0,0,0], [-1,-1,-1], [-.1,.2,4], [8,.3,.2]])
    for name in NAMES:
        rows = stress["rows"][name]
        if rows[0]["output"] != [0,0,0] or rows[1]["output"] != [-1,-1,-1]:
            raise ValueError("Black or negative-Y bypass changed")
        if not np.isfinite([r["output"] for r in rows]).all():
            raise ValueError("Nonfinite signed/HDR stress result")
    return {"profiles":data["profiles"], "samples_per_variant":len(coordinates),
            "replay_errors":errors, "metrology":meter.provenance, "results":results,
            "stock_calibrated":False, "black_and_signed_HDR":"pass"}


def run(output, cases):
    if len(set(cases)) != len(cases) or any(c not in color.CASES for c in cases):
        raise ValueError("Select unique known cases")
    output = research_storage.validate_output(REPO, output)
    output.mkdir()
    view = color.baseline.AcesView()
    binaries = {"native":shoulder.digest(color.tone.EXE), "raw":shoulder.digest(color.tone.raw.EXE)}
    report = {"schema":"dfee.k64-body-reference.v1", "status":"running", "app_changed":False,
        "palette_changed":False, "stock_calibrated":False, "producer_sha256":binaries,
        "runner_sha256":shoulder.digest(Path(__file__)), "view":view.provenance,
        "photographs":[], "decision":"hold_pending_tone_and_family_review"}
    try:
        LOG.info("Measure whole contrast response and eleven family coordinate controls")
        report["numerical"] = numerical(view)
        save_json(output/"report.json", report)
        for case in cases:
            report["photographs"].append(shoulder.photo(output, case, report["numerical"]["profiles"], view,
                names=NAMES, recipes=RECIPES, long_edge=384, crop_edge=128, roi=ROIS[case], columns=2))
            save_json(output/"report.json", report)
        if binaries != {"native":shoulder.digest(color.tone.EXE), "raw":shoulder.digest(color.tone.raw.EXE)}:
            raise ValueError("Native producer changed during comparison")
        report["status"] = "complete"
    except Exception:
        report["status"] = "failed"
        LOG.exception("K64 body study failed")
        raise
    finally:
        save_json(output/"report.json", report)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cases", nargs="*", choices=tuple(color.CASES), default=list(color.CASES))
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    run(args.output, args.cases)
