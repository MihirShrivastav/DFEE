"""Authored Portra 800 palette/ablation evaluation; use research_storage.py."""

import argparse
import json
import logging
from pathlib import Path
import subprocess
import sys
import time

import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import character_exposure as exposure
from tools import float_raw_reference as raw
from tools import raw_baseline_reference as baseline
from tools import research_storage
from tools.character_foundation_reference import ColorMetrology, measure_trace
from tools.clipped_highlight_reference import digest, load_crop, panel
from tools.film_character_reference import verify_character, write_png
from tools.halation_reference import save_json
from tools.portra_character_reference import CASES, REVIEW_EV, display_statistics, parse_assignments
from tools.tone_readout_reference import Readout, prune_proxies

LOG = logging.getLogger("portra-color-reference")
ATLAS_RECIPES = ("identity", "portra800-authored-v1", "portra800-v2-palette", "portra800-authored-v2")
V3_RECIPES = ("identity", "portra800-authored-v2", "portra800-v3-hue",
              "portra800-v3-chroma", "portra800-authored-v3")
CURVE_RECIPES = ("identity", "portra800-authored-v3", "curve01-off",
                 "curve01-gentle", "curve01-standard", "curve01-firm")


def variants(mode="v2"):
    if mode == "curve01":
        return tuple((key, recipe, 0.) for key, recipe in zip(
            ("identity", "v3", "tone-off", "gentle", "standard", "firm"), CURVE_RECIPES))
    if mode == "v3":
        return tuple((key, recipe, 0.) for key, recipe in zip(
            ("identity", "v2", "v3-hue", "v3-chroma", "v3"), V3_RECIPES))
    if mode == "v3-brackets":
        return tuple((key, "portra800-authored-v3", ev)
                     for key, ev in (("v3-under", -1.), ("v3", 0.), ("v3-over", 1.)))
    if mode != "v2":
        raise ValueError("Unknown evaluation mode")
    # Creative film brackets are countered only at readout, not hidden in placement.
    return (("identity", "identity", 0.), ("v1", "portra800-authored-v1", 0.),
            ("palette", "portra800-v2-palette", 0.), ("v2", "portra800-authored-v2", 0.),
            ("v2-under", "portra800-authored-v2", -1.), ("v2-over", "portra800-authored-v2", 1.))


def label(key, film_ev, input_ev=0.):
    readout_ev = -film_ev if film_ev else 0.
    return f"{key} | in{input_ev:+g} film{film_ev:+g} out{readout_ev:+g}"


def atlas_report(samples, view, readout, metrology, output, recipes=ATLAS_RECIPES):
    expected = len(recipes) * 5 * (1 + 4 * 24)
    if len(samples) != expected:
        raise ValueError("Incomplete native profile atlas")
    metrics, panels, seen = [], [], set()
    for recipe in recipes:
        grid = np.zeros((25 * 16, 24 * 16, 3), np.float32)
        for sample in samples:
            if sample["recipe"] != recipe:
                continue
            ev, chroma, hue = sample["input_y_ev"], sample["input_relative_chroma"], sample["hue_degrees"]
            key = recipe, ev, chroma, hue
            if key in seen or hue not in range(0,360,15) or chroma == 0 and hue != 0:
                raise ValueError("Duplicate/malformed atlas coordinate")
            seen.add(key)
            row = (-4.,-2.,0.,2.,4.).index(ev) * 5 + (0.,.05,.1,.25,.6).index(chroma)
            column = hue // 15
            measured, shown = measure_trace(sample, readout, 0., view, metrology)
            grid[row*16:(row+1)*16, column*16:(column+1)*16] = shown
            metrics.append({"recipe": recipe, "input_y_ev": ev, "input_relative_chroma": chroma,
                "hue_degrees": hue, "measurements": measured})
        panels.append(panel(grid, recipe.replace("portra800-authored-", "").replace("portra800-", "")))
    write_png(output / "color-atlas.png", np.concatenate(panels, axis=1))
    save_json(output / "color-atlas.json", {"schema": "dfee.portra-color-atlas.v1",
        "coordinates": "scene_Y_EV_and_Oklab_hue_C_over_L_not_physical_film_measurements",
        "native_sample_count": len(samples), "measurements": metrics})
    if len(seen) != expected:
        raise ValueError("Missing/unknown atlas recipes")
    return metrics


def verify_v3_proposal(profile):
    proposal = json.loads((REPO / "docs/scene-to-film/portra800-parameters-v3.proposed.json").read_text())["profile"]
    for key in ("enabled", "tone_ev_curve", "zones_shadow_mid_highlight"):
        def compare(actual, expected):
            if isinstance(expected, dict):
                return all(compare(actual[k], v) for k, v in expected.items())
            if isinstance(expected, list):
                return len(actual) == len(expected) and all(compare(a,b) for a,b in zip(actual,expected))
            return actual == expected if isinstance(expected, bool) else abs(actual-expected) < 1e-12
        if not compare(profile[key], proposal[key]):
            raise ValueError(f"Native v3 differs from proposal: {key}")
    if profile["id"] != "authored:portra800-character.v3":
        raise ValueError("Wrong v3 profile identity")
    if (profile.get("hue_nodes") != "12_uniform_radian_centres_from_zero"
            or profile.get("hue_kernel") != "normalized_periodic_exp_4_cos_minus_one"
            or proposal["hue_node_degrees"] != list(range(0,360,30))):
        raise ValueError("Unexpected hue interpolation contract")


def effective_targets(metrics):
    """Authored design windows, measured before readout; misses are not hidden."""
    points = {(m["input_y_ev"], m["input_relative_chroma"], m["hue_degrees"]): m["measurements"]
              for m in metrics if m["recipe"] == "portra800-authored-v3"}
    windows = (((45,60),(.1,),(.90,1.12),(-3,3)), ((45,),(.25,),(1.08,1.30),(-4,4)),
        ((15,30),(.25,),(1.10,1.40),(-5,5)), ((90,105),(.1,.25),(1.15,1.50),(-9,2)),
        ((135,150),(.1,.25),(1.15,1.50),(-9,2)), ((195,210),(.1,.25),(1.25,1.80),(-20,3)),
        ((225,240),(.1,.25),(1.30,1.90),(-25,-14)), ((255,),(.1,.25),(1.20,1.85),(-22,-10)),
        ((285,),(.1,.25),(.95,1.45),(-7,7)), ((315,345),(.1,.25),(1.,1.45),(-6,6)))
    results = []
    for hues, chromas, gain_range, shift_range in windows:
        for hue in hues:
            for chroma in chromas:
                measured = points[0.,chroma,hue]
                gain = measured["output"]["C_over_L"] / measured["input"]["C_over_L"]
                shift = (measured["output"]["hue_degrees"]-measured["input"]["hue_degrees"]+180)%360-180
                results.append({"hue": hue, "relative_chroma": chroma, "gain": gain, "shift": shift,
                    "gain_range": gain_range, "shift_range": shift_range,
                    "passed": gain_range[0] <= gain <= gain_range[1] and shift_range[0] <= shift <= shift_range[1]})
    for ev in (-4.,4.):
        for hue in range(0,360,15):
            m = points[ev,.25,hue]
            gain = m["output"]["C_over_L"] / m["input"]["C_over_L"]
            results.append({"input_y_ev": ev, "hue": hue, "gain": gain, "maximum": 1.8, "passed": gain <= 1.8})
    return {"schema": "dfee.portra-effective-targets.v1", "evidence": "authored_not_measured_film",
        "passed": all(r["passed"] for r in results), "checks": results,
        "failures": [r for r in results if not r["passed"]]}


def run(output, cases, overrides=None, mode="v2", controls_only=False, long_edge=768,
        camera_color="inverse-color-matrix"):
    specs = variants(mode)
    if camera_color not in raw.CAMERA_COLORS:
        raise ValueError("Unknown camera-color route")
    if isinstance(long_edge, bool) or not isinstance(long_edge, int) or not 256 <= long_edge <= 1024:
        raise ValueError("Long edge must be an integer within [256,1024]")
    overrides = overrides or {}
    if not cases or len(set(cases)) != len(cases) or set(cases) - set(CASES) or set(overrides) - set(cases):
        raise ValueError("Select unique known cases and matching placements")
    placements = {case: exposure.ev(overrides.get(case, REVIEW_EV[case])) for case in cases}
    output = research_storage.validate_output(REPO, output)
    view, metrology = baseline.AcesView(), ColorMetrology()
    readout = Readout(view)
    report = {"schema": "dfee.portra-color-reference.v2", "mode": mode, "long_edge": long_edge, "status": "running",
        "native_sha256": digest(raw.EXE), "runner_sha256": digest(Path(__file__)),
        "exposure_module_sha256": digest(Path(exposure.__file__)), "view": view.provenance,
        "metrology": metrology.provenance, "placements": placements, "camera_color": camera_color,
        "analysis_order": "native camera characterization -> new scene revision -> fresh analysis -> unchanged character",
        "evidence": "authored_scan_like_Portra_interpretation_not_measured_chemistry",
        "app_changed": False, "shipping_profiles_changed": False, "visual_review": "pending", "cases": []}
    output.mkdir()
    started = time.perf_counter()
    save_json(output / "report.json", report)
    try:
        subprocess.run([str(raw.EXE), "--self-test", str(output / "controls")], check=True, capture_output=True)
        controls = json.loads((output / "controls/report.json").read_text())
        samples = controls["portra_color_atlas"]
        recipes = ATLAS_RECIPES
        if mode != "v2":
            verify_v3_proposal(controls["portra_v3_profiles"]["portra800-authored-v3"])
            if mode == "curve01":
                from tools.curve_reference import curve_report
                recipes = CURVE_RECIPES
                samples = [s for s in samples + controls["portra_v3_atlas"] if s["recipe"] in recipes] + controls["curve01_atlas"]
                report["curve_diagnostics"] = curve_report(controls["curve01_controls"], view, readout, metrology, output)
            else:
                recipes = V3_RECIPES
                samples = [s for s in samples if s["recipe"] in recipes] + controls["portra_v3_atlas"]
        metrics = atlas_report(samples, view, readout, metrology, output, recipes)
        if mode not in ("v2", "curve01"):
            targets = effective_targets(metrics)
            save_json(output / "effective-targets.json", targets)
            report["effective_targets_passed"] = targets["passed"]
            LOG.info("Effective targets: %s (%d misses)", targets["passed"], len(targets["failures"]))
        report["atlas_samples"] = len(samples)
        for case in (() if controls_only else cases):
            placement = placements[case]
            LOG.info("%s: input %+.2f EV, mode %s, %d variants", case, placement, mode, len(specs))
            root = output / case
            root.mkdir()
            _, transport = raw.run_case(Path("E:/new_raws") / CASES[case], root / "technical", "on",
                bounded=True, clip_policy="auto", character={"long_edge": long_edge, "crop_edge": 256,
                    "trace_samples": True, "variants": [{"id": key, "recipe": recipe, "film_ev": placement+film_ev}
                        for key, recipe, film_ev in specs]}, camera_color=camera_color)
            native = json.loads((root / "technical/report.json").read_text())
            scene, images, records = native["scene_input"], {}, {}
            for item in native["character"]:
                key, region = item["variant"], item["region"]
                spec = next((v for v in specs if v[0] == key), None)
                filename = f"character-{key}-{region}.pfm"
                if (spec is None or region not in ("overview","crop0","crop1") or item["filename"] != filename
                        or item["recipe"] != spec[1] or item["film_ev"] != placement+spec[2] or (key,region) in images):
                    raise ValueError("Unexpected native profile/grid/exposure")
                image = load_crop(root / "technical", filename)
                verify_character(item, scene, image)
                images[key,region], records[key,region] = image, item
            entry = {"case": case, "source": CASES[case], "native_seconds": transport["seconds"],
                "camera_color": native["scene_context"]["camera_color"],
                "pixel_revision": scene["pixel_revision"],
                "analysis_pixel_revision": native["film_analysis"]["pixel_revision"], "outputs": []}
            for region in ("overview","crop0","crop1"):
                panels = []
                for key, recipe, film_ev in specs:
                    material, item = images[key,region], records[key,region]
                    ledger = exposure.context(scene, view, input_ev=placement, film_ev=film_ev,
                        readout_ev=-film_ev, origin="manual" if case in overrides else "authored_review")
                    if exposure.validate_context(ledger, scene, view) != item["film_ev"]:
                        raise ValueError("Native exposure/context mismatch")
                    before = baseline.array_sha256(material)
                    shown = exposure.display(material, ledger, scene, view, readout)
                    record = {"variant": key, "recipe": recipe, "region": region, "exposure_context": ledger,
                        "native_profile": item["profile"], "active_modules": item["active_modules"],
                        "display_range": display_statistics(shown), "sample_traces": []}
                    if mode == "curve01" and long_edge > 768 and key == "standard" and region == "overview":
                        from tools.curve_reference import sampling_diagnostic
                        sampling, comparison = sampling_diagnostic(material,shown,
                            lambda image: exposure.display(image,ledger,scene,view,readout))
                        record["view_sampling_diagnostic"] = sampling
                        write_png(root / "sampling-standard-before-after-difference8.png",comparison)
                    for sample in item.get("sample_traces", []):
                        x,y = sample["proxy_xy"]
                        if not np.array_equal(material[y,x], sample["output"]):
                            raise ValueError("Native trace/image mismatch")
                        measured, pixel = measure_trace(sample, readout, -film_ev, view, metrology)
                        if not np.allclose(pixel, shown[y,x], atol=3e-6, rtol=0):
                            raise ValueError("Point/context viewing mismatch")
                        record["sample_traces"].append({"proxy_xy": [x,y], "measurements": measured})
                    if region == "overview" and len(record["sample_traces"]) != 9:
                        raise ValueError("Missing sample traces")
                    if baseline.array_sha256(material) != before:
                        raise ValueError("Readout/view mutated scene samples")
                    entry["outputs"].append(record)
                    panels.append(panel(shown, label(key, film_ev, placement)))
                    if mode == "curve01" and region == "overview" and key in ("gentle", "standard", "firm"):
                        write_png(root / f"curve01-{key}.png", shown)
                    if key == ("v2" if mode == "v2" else "v3") and region == "overview":
                        write_png(root / f"portra800-{'v2' if mode == 'v2' else 'v3'}.png", shown)
                if len(panels) % 2:
                    panels.append(np.zeros_like(panels[-1]))
                write_png(root / f"{region}-portra-{mode}.png", np.concatenate([
                    np.concatenate(panels[i:i+2], axis=1) for i in range(0,len(panels),2)], axis=0))
            entry["pruned_regenerable_proxies"] = prune_proxies(root / "technical")
            save_json(root / "report.json", entry)
            report["cases"].append(entry)
            save_json(output / "report.json", report)
        if digest(raw.EXE) != report["native_sha256"]:
            raise ValueError("Native producer changed during evaluation")
        report["status"] = "complete"
    except Exception as error:
        report["status"] = "failed"
        report["failure"] = {"type": type(error).__name__, "message": str(error)}
        LOG.exception("Portra %s evaluation failed", mode)
        raise
    finally:
        report["seconds"] = time.perf_counter()-started
        save_json(output / "report.json", report)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cases", nargs="+", choices=CASES, default=list(CASES))
    parser.add_argument("--placement", action="append", default=[], metavar="CASE=EV")
    parser.add_argument("--mode", choices=("v2", "v3", "v3-brackets", "curve01"), default="v2")
    parser.add_argument("--controls-only", action="store_true")
    parser.add_argument("--long-edge", type=int, default=768)
    parser.add_argument("--camera-color", choices=raw.CAMERA_COLORS, default="inverse-color-matrix")
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    run(args.output, args.cases, parse_assignments(args.placement), args.mode, args.controls_only, args.long_edge,
        args.camera_color)
