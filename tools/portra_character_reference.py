"""Placed Portra 800 authored candidate; run through research_storage.py."""

import argparse
import json
import logging
from pathlib import Path
import sys
import time

import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import exposure_placement as placement
from tools import float_raw_reference as raw
from tools import raw_baseline_reference as baseline
from tools import research_storage
from tools.clipped_highlight_reference import digest, load_crop, panel
from tools.film_character_reference import image_stats, verify_character, write_png
from tools.halation_reference import save_json
from tools.scene_analysis_reference import CASES as BASE_CASES
from tools.tone_readout_reference import Readout, prune_proxies

LOG = logging.getLogger("portra-character-reference")
CASES = {**BASE_CASES, "flower": "9503186366.rw2"}
DEFAULT_CASES = tuple(BASE_CASES)
REVIEW_EV = {"daylight": 2., "night": 1., "reflective": 2., "portrait": 1., "flower": 2.}
RECIPES = ("identity", "combined", "portra800-authored-v1")
PLACEMENT_SET_SCHEMA = "dfee.readout-placement-set.v1"


def parse_assignments(items, meter=False):
    result = {}
    for item in items:
        name, separator, text = item.partition("=")
        if not separator or name not in CASES or name in result:
            raise ValueError("Expected unique known CASE=value assignments")
        values = [float(v) for v in text.split(",")]
        if meter:
            if len(values) != 5 or not all(np.isfinite(v) for v in values):
                raise ValueError("Meter requires CASE=left,top,right,bottom,target_Y")
            left, top, right, bottom, target = values
            if not (0 <= left < right <= 1 and 0 <= top < bottom <= 1 and target > 0):
                raise ValueError("Invalid meter region/target")
            result[name] = values
        else:
            if len(values) != 1:
                raise ValueError("Readout requires CASE=EV")
            result[name] = baseline.validate_ev(values[0])
    return result


def variant_specs(ev):
    return (("identity zero", "identity", 0., "identity"),
            (f"identity {ev:+.2f} EV", "identity", ev, "identity"),
            (f"prior control {ev:+.2f} EV", "combined", ev, "identity"),
            (f"Portra color {ev:+.2f} EV", "portra800-authored-v1", ev, "identity"),
            (f"Portra color+tone {ev:+.2f} EV", "portra800-authored-v1", ev, "portra"),
            ("Portra color+tone zero", "portra800-authored-v1", 0., "portra"))


def display_statistics(display):
    values = baseline.rgb_array(display)
    low, high = float(values.min()), float(values.max())
    return {"minimum": low, "maximum": high,
            "below_zero_channels": int((values < 0).sum()),
            "above_one_channels": int((values > 1).sum()),
            "png_clamp_max_delta": max(0., -low, high - 1.)}


def resolve_placement(scene, technical, case, manual, meters, accept, reused):
    if case in reused:
        if case in manual or case in meters or case in accept:
            raise ValueError("Cannot combine saved placement with new metering/overrides for the same case")
        ledger = reused[case]
        placement.validate_placement(ledger, scene)
        return ledger
    proposal = None
    if case in meters:
        values = meters[case]
        proposal = placement.area_meter(technical, scene, values[:4], values[4])
    return placement.placement(scene, manual.get(case), proposal, case in accept, REVIEW_EV[case])


def run(output, cases, manual=None, meters=None, accept=(), reused=None):
    manual, meters, reused = manual or {}, meters or {}, reused or {}
    if not cases or len(set(cases)) != len(cases) or any(c not in CASES for c in cases):
        raise ValueError("Select unique known cases")
    if (set(manual) | set(meters) | set(accept)) - set(cases) or len(set(accept)) != len(accept):
        raise ValueError("Placement controls must refer to unique selected cases")
    if set(accept) - set(meters):
        raise ValueError("Meter acceptance requires an explicitly selected region")
    if (set(manual) | set(meters) | set(accept)) & set(reused):
        raise ValueError("Saved placement conflicts with new controls")
    output = research_storage.validate_output(REPO, output)
    view = baseline.AcesView()
    treatments = {"identity": Readout(view),
                  "portra": Readout(view, contrast=1.035, shadows=1.04, highlights=.95)}
    native_sha = digest(raw.EXE)
    report = {"schema": "dfee.portra-character-reference.v1", "status": "running",
        "native_sha256": native_sha, "runner_sha256": digest(Path(__file__)),
        "placement_module_sha256": digest(Path(placement.__file__)),
        "view": view.provenance, "treatments": {k: v.provenance for k, v in treatments.items()},
        "scene_ev": 0., "film_ev": 0., "view_ev": 0., "app_changed": False,
        "profile_status": "authored_candidate_not_measured_stock_calibration",
        "illumination": "technical_as_shot_WB_already_applied_no_recovered_illuminant_spectrum",
        "automatic_placement": False, "visual_review": "pending", "cases": []}
    placements = {"schema": PLACEMENT_SET_SCHEMA, "cases": {}}
    output.mkdir()
    started = time.perf_counter()
    save_json(output / "report.json", report)
    try:
        for case in cases:
            LOG.info("%s: decode once, identity/control/Portra native color", case)
            root = output / case
            root.mkdir()
            _, trace = raw.run_case(Path("E:/new_raws") / CASES[case], root / "technical",
                "on", bounded=True, clip_policy="auto", character={"recipes": list(RECIPES),
                    "long_edge": 768, "crop_edge": 256, "film_ev": 0})
            technical = root / "technical"
            native = json.loads((technical / "report.json").read_text())
            images, entries = {}, {}
            for item in native["character"]:
                recipe, region = item["recipe"], item["region"]
                if recipe not in RECIPES or region not in ("overview", "crop0", "crop1") or item["film_ev"] != 0:
                    raise ValueError("Unexpected character recipe/grid/exposure")
                filename = f"character-{recipe}-{region}.pfm"
                if item["filename"] != filename or (recipe, region) in images:
                    raise ValueError("Unexpected/duplicate native artifact")
                image = load_crop(technical, filename)
                verify_character(item, native["scene_input"], image)
                images[recipe, region], entries[recipe, region] = image, item
            ledger = resolve_placement(native["scene_input"], images["identity", "overview"],
                                       case, manual, meters, accept, reused)
            ev = placement.validate_placement(ledger, native["scene_input"])
            placements["cases"][case] = ledger
            save_json(output / "placements.json", placements)
            LOG.info("%s: readout %+.4f EV (%s); film EV stays zero", case, ev, ledger["origin"])
            entry = {"case": case, "source": CASES[case], "placement": ledger,
                "native_seconds": trace["seconds"], "outputs": [], "visual_review": "pending"}
            for region in ("overview", "crop0", "crop1"):
                if ("identity", region) not in images:
                    raise ValueError("Missing expected comparison region")
                panels = []
                for label, recipe, readout_ev, treatment in variant_specs(ev):
                    source = images[recipe, region]
                    before = baseline.array_sha256(source)
                    graded = treatments[treatment].apply(source, readout_ev)
                    display = view.render(graded)
                    if baseline.array_sha256(source) != before:
                        raise ValueError("Readout/view changed native material samples")
                    panels.append(panel(display, label))
                    entry["outputs"].append({"label": label, "region": region,
                        "readout_ev": readout_ev, "film_ev": 0., "treatment": treatment,
                        "native_character": entries[recipe, region], "source_sha256": before,
                        "before_readout": image_stats(source), "after_readout": image_stats(graded),
                        "display_percentiles": np.percentile(display, [1, 50, 99]).tolist(),
                        "display_range": display_statistics(display),
                        "display_below_zero_channels": int((display < 0).sum()),
                        "display_above_one_channels": int((display > 1).sum())})
                comparison = np.concatenate([np.concatenate(panels[i:i+2], axis=1)
                                             for i in range(0, len(panels), 2)], axis=0)
                write_png(root / f"{region}-portra.png", comparison)
            entry["pruned_regenerable_proxies"] = prune_proxies(technical)
            save_json(root / "report.json", entry)
            report["cases"].append(entry)
            save_json(output / "report.json", report)
        if digest(raw.EXE) != native_sha:
            raise ValueError("Native producer changed during evaluation")
        report["status"] = "complete"
    except Exception:
        report["status"] = "failed"
        LOG.exception("Portra placement experiment failed")
        raise
    finally:
        report["seconds"] = time.perf_counter() - started
        save_json(output / "report.json", report)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cases", nargs="+", choices=CASES, default=list(DEFAULT_CASES))
    parser.add_argument("--readout", action="append", default=[], metavar="CASE=EV")
    parser.add_argument("--meter", action="append", default=[], metavar="CASE=L,T,R,B,Y")
    parser.add_argument("--accept-meter", action="append", default=[], choices=CASES)
    parser.add_argument("--reuse-placement", type=Path)
    args = parser.parse_args()
    reused = {}
    if args.reuse_placement:
        saved = json.loads(args.reuse_placement.read_text())
        if saved.get("schema") != PLACEMENT_SET_SCHEMA or not isinstance(saved.get("cases"), dict):
            raise ValueError("Invalid saved placement set")
        if set(saved["cases"]) - set(CASES) or set(args.cases) - set(saved["cases"]):
            raise ValueError("Saved placement set must cover all selected cases")
        reused = saved["cases"]
    run(args.output, args.cases, parse_assignments(args.readout),
        parse_assignments(args.meter, meter=True), args.accept_meter, reused)


if __name__ == "__main__":
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    main()
