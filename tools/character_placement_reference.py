"""Compare exposure ownership, not stock settings; launch with research_storage.py."""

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

LOG = logging.getLogger("character-placement")


def variants(placement_ev):
    value = exposure.ev(placement_ev)
    return [(f"{label}-{stage}", recipe, value if stage == "early" else 0.,
             value if stage == "late" else 0.)
            for label, recipe in (("identity", "identity"), ("zones", "combined"),
                                  ("foundation", "foundation-combined"))
            for stage in ("early", "late")]


def variant_label(key, early, late):
    # Keep the complete annotation inside even the 256-pixel crop panels.
    short = key.replace("identity", "none").replace("foundation", "depth")
    return f"{short} | in{early:+g} out{late:+g}"


def run(output, cases, overrides=None):
    overrides = overrides or {}
    if not cases or len(set(cases)) != len(cases) or set(cases) - set(CASES) or set(overrides) - set(cases):
        raise ValueError("Select unique known cases and matching explicit placements")
    placements = {case: exposure.ev(overrides.get(case, REVIEW_EV[case])) for case in cases}
    output = research_storage.validate_output(REPO, output)
    view, metrology = baseline.AcesView(), ColorMetrology()
    readout = Readout(view)
    report = {"schema": "dfee.character-placement-reference.v1", "status": "running",
        "native_sha256": digest(raw.EXE), "runner_sha256": digest(Path(__file__)),
        "exposure_module_sha256": digest(Path(exposure.__file__)),
        "view": view.provenance, "metrology": metrology.provenance,
        "placements": placements, "placement_evidence": "explicit_authored_review_not_calibration",
        "app_changed": False, "stocks_changed": False, "automatic_placement": False,
        "visual_review": "pending", "cases": []}
    output.mkdir()
    started = time.perf_counter()
    save_json(output / "report.json", report)
    try:
        for case in cases:
            specs = variants(placements[case])
            LOG.info("%s: early/late placement %+.2f EV, one decode, fixed ACES", case, placements[case])
            root = output / case
            root.mkdir()
            _, transport = raw.run_case(Path("E:/new_raws") / CASES[case], root / "technical",
                "on", bounded=True, clip_policy="auto", character={"long_edge": 768,
                    "crop_edge": 256, "trace_samples": True,
                    "variants": [{"id": key, "recipe": recipe, "film_ev": early}
                                 for key, recipe, early, late in specs]})
            native = json.loads((root / "technical/report.json").read_text())
            scene = native["scene_input"]
            images, records = {}, {}
            for item in native["character"]:
                key, region = item["variant"], item["region"]
                spec = next((v for v in specs if v[0] == key), None)
                if spec is None or region not in ("overview", "crop0", "crop1"):
                    raise ValueError("Unexpected native variant/grid")
                filename = f"character-{key}-{region}.pfm"
                if item["filename"] != filename or item["recipe"] != spec[1] or item["film_ev"] != spec[2]:
                    raise ValueError("Native recipe/exposure mismatch")
                if (key, region) in images:
                    raise ValueError("Duplicate native variant")
                image = load_crop(root / "technical", filename)
                verify_character(item, scene, image)
                images[key, region], records[key, region] = image, item
            entry = {"case": case, "source": CASES[case], "seconds": transport["seconds"],
                "outputs": [], "comparisons": []}
            for region in ("overview", "crop0", "crop1"):
                panels, displays = [], {}
                for key, recipe, early, late in specs:
                    material, item = images[key, region], records[key, region]
                    ledger = exposure.context(scene, view, input_ev=early, readout_ev=late,
                        origin="manual" if case in overrides else "authored_review")
                    if exposure.validate_context(ledger, scene, view) != item["film_ev"]:
                        raise ValueError("Native exposure differs from context")
                    before = baseline.array_sha256(material)
                    shown = exposure.display(material, ledger, scene, view, readout)
                    record = {"variant": key, "region": region, "recipe": recipe,
                        "exposure_context": ledger, "display_range": display_statistics(shown),
                        "source_sha256": before, "sample_traces": []}
                    for sample in item.get("sample_traces", []):
                        x, y = sample["proxy_xy"]
                        if not np.array_equal(material[y, x], sample["output"]):
                            raise ValueError("Native trace/image mismatch")
                        measurements, pixel = measure_trace(sample, readout, late, view, metrology)
                        if not np.allclose(pixel, shown[y, x], atol=3e-6, rtol=0):
                            raise ValueError("Context and sample viewing mismatch")
                        record["sample_traces"].append({"proxy_xy": [x, y], "measurements": measurements})
                    if region == "overview" and len(record["sample_traces"]) != 9:
                        raise ValueError("Missing deterministic sample traces")
                    if baseline.array_sha256(material) != before:
                        raise ValueError("Context modified its material buffer")
                    entry["outputs"].append(record)
                    displays[key] = shown
                    panels.append(panel(shown, variant_label(key, early, late)))
                for label in ("identity", "zones", "foundation"):
                    difference = np.abs(displays[label + "-early"] - displays[label + "-late"])
                    entry["comparisons"].append({"region": region, "control": label,
                        "display_mae": float(difference.mean()), "display_max": float(difference.max())})
                    if label == "identity" and difference.max() > 3e-6:
                        raise ValueError("Identity exposure ownership unexpectedly changes viewing")
                write_png(root / f"{region}-placement.png", np.concatenate([
                    np.concatenate(panels[i:i+2], axis=1) for i in range(0, 6, 2)], axis=0))
            entry["pruned_regenerable_proxies"] = prune_proxies(root / "technical")
            save_json(root / "report.json", entry)
            report["cases"].append(entry)
            save_json(output / "report.json", report)
        if digest(raw.EXE) != report["native_sha256"]:
            raise ValueError("Native producer changed during evaluation")
        report["status"] = "complete"
    except Exception:
        report["status"] = "failed"
        LOG.exception("Placement ownership evaluation failed")
        raise
    finally:
        report["seconds"] = time.perf_counter() - started
        save_json(output / "report.json", report)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cases", nargs="+", choices=CASES, default=list(CASES))
    parser.add_argument("--placement", action="append", default=[], metavar="CASE=EV")
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    run(args.output, args.cases, parse_assignments(args.placement))
