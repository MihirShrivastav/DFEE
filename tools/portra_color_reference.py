"""Authored Portra 800 v2 palette evaluation; run through research_storage.py."""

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


def variants():
    # Creative film brackets are countered only at readout, not hidden in placement.
    return (("identity", "identity", 0.), ("v1", "portra800-authored-v1", 0.),
            ("palette", "portra800-v2-palette", 0.), ("v2", "portra800-authored-v2", 0.),
            ("v2-under", "portra800-authored-v2", -1.), ("v2-over", "portra800-authored-v2", 1.))


def label(key, film_ev):
    return f"{key} | film{film_ev:+g} out{-film_ev:+g}"


def atlas_report(samples, view, readout, metrology, output):
    expected = len(ATLAS_RECIPES) * 5 * (1 + 4 * 24)
    if len(samples) != expected:
        raise ValueError("Incomplete native profile atlas")
    metrics, panels, seen = [], [], set()
    for recipe in ATLAS_RECIPES:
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


def run(output, cases, overrides=None):
    overrides = overrides or {}
    if not cases or len(set(cases)) != len(cases) or set(cases) - set(CASES) or set(overrides) - set(cases):
        raise ValueError("Select unique known cases and matching placements")
    placements = {case: exposure.ev(overrides.get(case, REVIEW_EV[case])) for case in cases}
    output = research_storage.validate_output(REPO, output)
    view, metrology = baseline.AcesView(), ColorMetrology()
    readout = Readout(view)
    report = {"schema": "dfee.portra-color-reference.v2", "status": "running",
        "native_sha256": digest(raw.EXE), "runner_sha256": digest(Path(__file__)),
        "exposure_module_sha256": digest(Path(exposure.__file__)), "view": view.provenance,
        "metrology": metrology.provenance, "placements": placements,
        "evidence": "authored_scan_like_Portra_interpretation_not_measured_chemistry",
        "app_changed": False, "shipping_profiles_changed": False, "visual_review": "pending", "cases": []}
    output.mkdir()
    started = time.perf_counter()
    save_json(output / "report.json", report)
    try:
        subprocess.run([str(raw.EXE), "--self-test", str(output / "controls")], check=True, capture_output=True)
        samples = json.loads((output / "controls/report.json").read_text())["portra_color_atlas"]
        atlas_report(samples, view, readout, metrology, output)
        report["atlas_samples"] = len(samples)
        for case in cases:
            placement = placements[case]
            LOG.info("%s: input %+.2f EV, identity/v1/palette/v2 and compensated film brackets", case, placement)
            root = output / case
            root.mkdir()
            _, transport = raw.run_case(Path("E:/new_raws") / CASES[case], root / "technical", "on",
                bounded=True, clip_policy="auto", character={"long_edge": 768, "crop_edge": 256,
                    "trace_samples": True, "variants": [{"id": key, "recipe": recipe, "film_ev": placement+film_ev}
                        for key, recipe, film_ev in variants()]})
            native = json.loads((root / "technical/report.json").read_text())
            scene, images, records = native["scene_input"], {}, {}
            for item in native["character"]:
                key, region = item["variant"], item["region"]
                spec = next((v for v in variants() if v[0] == key), None)
                filename = f"character-{key}-{region}.pfm"
                if (spec is None or region not in ("overview","crop0","crop1") or item["filename"] != filename
                        or item["recipe"] != spec[1] or item["film_ev"] != placement+spec[2] or (key,region) in images):
                    raise ValueError("Unexpected native profile/grid/exposure")
                image = load_crop(root / "technical", filename)
                verify_character(item, scene, image)
                images[key,region], records[key,region] = image, item
            entry = {"case": case, "source": CASES[case], "native_seconds": transport["seconds"], "outputs": []}
            for region in ("overview","crop0","crop1"):
                panels = []
                for key, recipe, film_ev in variants():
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
                    panels.append(panel(shown, label(key, film_ev)))
                    if key == "v2" and region == "overview":
                        write_png(root / "portra800-v2.png", shown)
                write_png(root / f"{region}-portra-v2.png", np.concatenate([
                    np.concatenate(panels[i:i+2], axis=1) for i in range(0,6,2)], axis=0))
            entry["pruned_regenerable_proxies"] = prune_proxies(root / "technical")
            save_json(root / "report.json", entry)
            report["cases"].append(entry)
            save_json(output / "report.json", report)
        if digest(raw.EXE) != report["native_sha256"]:
            raise ValueError("Native producer changed during evaluation")
        report["status"] = "complete"
    except Exception:
        report["status"] = "failed"
        LOG.exception("Portra v2 evaluation failed")
        raise
    finally:
        report["seconds"] = time.perf_counter()-started
        save_json(output / "report.json", report)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cases", nargs="+", choices=CASES, default=list(CASES))
    parser.add_argument("--placement", action="append", default=[], metavar="CASE=EV")
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    run(args.output, args.cases, parse_assignments(args.placement))
