"""Native authored character controls on real RAWs; use the guarded research runner."""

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
from tools.clipped_highlight_reference import digest, load_crop, panel
from tools.halation_reference import save_json
from tools.scene_analysis_reference import CASES

LOG = logging.getLogger("film-character-reference")
RECIPES = ("identity", "gain", "hue", "compression", "cast", "combined")


def character_filename(recipe, region):
    if recipe not in RECIPES or region not in ("overview", "crop0", "crop1"):
        raise ValueError("Invalid character recipe/region")
    return f"character-{recipe}-{region}.pfm"


def verify_character(entry, scene, image):
    if (entry["schema"] != "dfee.film-character-render.v1"
            or any(entry[k] != scene[k] for k in ("source_identity", "pixel_revision"))
            or entry["source_instance_id"] <= 0 or entry["working_space"] != "linear_prophoto_d50"
            or entry["clipping_applied"] is not False or entry["stock_calibrated"] is not False
            or entry["geometry"]["render_wh"] != [image.shape[1], image.shape[0]]
            or entry["pixels"] != image.shape[0] * image.shape[1]
            or not np.isfinite(image).all()):
        raise ValueError("Native character output does not match its scene/report")
    if entry["recipe"] == "identity":
        if not entry["identity_color_bypass"] or entry["color_changed_pixels"] or entry["consumed_capabilities"]:
            raise ValueError("Identity character unexpectedly altered color")
    elif not entry["consumed_capabilities"]:
        raise ValueError("Active character recipe did not report feature consumption")


def image_stats(image):
    y = image @ baseline.PROPHOTO_TO_PCS[1]
    return {"signed_Y_percentiles": np.percentile(y, [1, 50, 99]).tolist(),
            "negative_channels": int((image < 0).sum()), "above_one_channels": int((image > 1).sum())}


def write_png(path, image):
    encoded = np.rint(np.clip(image, 0, 1) * 255).astype(np.uint8)
    if not cv2.imwrite(str(path), encoded[:, :, ::-1]):
        raise RuntimeError(f"Failed writing {path.name}")


def run(output, cases):
    if not cases or len(set(cases)) != len(cases) or any(case not in CASES for case in cases):
        raise ValueError("Select unique known cases")
    output = research_storage.validate_output(REPO, output)
    view = baseline.AcesView()
    native_hash = digest(raw.EXE)
    output.mkdir()
    started = time.perf_counter()
    report = {"schema": "dfee.film-character-reference.v1", "status": "running", "cases": [],
        "native_sha256": native_hash, "view": view.provenance,
        "recipes": RECIPES, "evidence": "authored_controls_not_Portra_or_measured_film",
        "scene_ev": 0, "film_ev": 0, "view_ev": 0, "tone_shaping": "identity",
        "spatial_effects": "none_added", "app_changed": False, "visual_review": "pending"}
    save_json(output / "report.json", report)
    try:
        for case in cases:
            LOG.info("%s: native decode, analysis and character variants", case)
            root = output / case
            root.mkdir()
            request = dict(recipes=RECIPES, long_edge=768, crop_edge=256, film_ev=0)
            _, trace = raw.run_case(Path("E:/new_raws") / CASES[case], root / "technical",
                "on", bounded=True, clip_policy="auto", character=request)
            native = json.loads((root / "technical/report.json").read_text())
            entry = {"case": case, "source": CASES[case], "status": "running", "outputs": []}
            report["cases"].append(entry)
            images = {}
            for result in native["character"]:
                filename = result["filename"]
                if filename != character_filename(result["recipe"], result["region"]):
                    raise ValueError("Unexpected character artifact name")
                image = load_crop(root / "technical", filename)
                verify_character(result, native["scene_input"], image)
                before = baseline.array_sha256(image)
                display = view.render(image)
                if baseline.array_sha256(image) != before:
                    raise ValueError("Viewing changed retained native samples")
                images[result["recipe"], result["region"]] = display
                entry["outputs"].append({**result, "input_to_view_statistics": image_stats(image),
                    "scene_sha256": before, "view_encoded_statistics": {
                        "below_zero_channels": int((display < 0).sum()),
                        "above_one_channels": int((display > 1).sum())}})
            for region in ("overview", "crop0", "crop1"):
                if ("identity", region) not in images:
                    continue
                names = RECIPES if region == "overview" else ("identity", "combined")
                panels = [panel(images[name, region], f"{case} | {name} | authored control | 0 EV") for name in names]
                if region == "overview":
                    comparison = np.concatenate([np.concatenate(panels[i:i+2], axis=1) for i in range(0, 6, 2)])
                else:
                    comparison = np.concatenate(panels, axis=1)
                write_png(root / f"{region}-controls.png", comparison)
            # Preserve commands, hashes and compact reviewed comparisons, not bulk floats.
            pruned = []
            technical = root / "technical"
            for path in technical.glob("*.pfm"):
                if research_storage.is_link(path) or path.resolve().parent != technical.resolve():
                    raise ValueError("Unsafe character proxy cleanup")
                pruned.append({"name": path.name, "bytes": path.stat().st_size, "sha256": digest(path)})
                path.unlink()
            entry.update(status="complete", pruned_regenerable_proxies=pruned,
                         seconds=trace["seconds"], visual_review="pending")
            save_json(root / "report.json", entry)
            save_json(output / "report.json", report)
        if digest(raw.EXE) != native_hash:
            raise ValueError("Native character producer changed during evaluation")
        report["status"] = "complete"
    except Exception:
        report["status"] = "failed"
        LOG.exception("Character reference failed")
        raise
    finally:
        report["seconds"] = time.perf_counter() - started
        save_json(output / "report.json", report)
    print(json.dumps({"status": report["status"], "seconds": report["seconds"], "cases": cases}))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cases", nargs="+", choices=CASES, default=list(CASES))
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    run(args.output, args.cases)
