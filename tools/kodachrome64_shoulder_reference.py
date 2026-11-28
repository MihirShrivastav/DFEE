"""Compare offline K64 upper-tone alternatives with a strictly frozen palette."""

import argparse
import gzip
import json
import logging
from pathlib import Path
import subprocess
import sys

import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import kodachrome64_color_reference as color
from tools import kodachrome64_highlight_audit as audit
from tools import research_storage
from tools.clipped_highlight_reference import digest, load_crop, panel
from tools.film_character_reference import verify_character, write_png
from tools.halation_reference import save_json
from tools.tone_readout_reference import prune_proxies

LOG = logging.getLogger("k64-shoulder")
NAMES = ("original", "mild", "firm")
RECIPES = ("kodachrome64-character01", "kodachrome64-shoulder-mild01",
           "kodachrome64-shoulder-firm01")


def archive_report(directory):
    """Retain exact native evidence without repeated uncompressed profile JSON."""
    source, archive = directory/"report.json", directory/"report.json.gz"
    if (research_storage.is_link(directory) or research_storage.is_link(source)
            or archive.exists() or research_storage.is_link(archive)
            or source.resolve().parent != directory.resolve()):
        raise ValueError("Unsafe native report archive")
    payload = source.read_bytes()
    archive.write_bytes(gzip.compress(payload, mtime=0))
    if gzip.decompress(archive.read_bytes()) != payload:
        raise ValueError("Native report archive failed exact verification")
    record = {"original_sha256":digest(source), "archive_sha256":digest(archive),
              "original_bytes":len(payload), "archive_bytes":archive.stat().st_size,
              "retained_file":"report.json.gz", "lossless_verified":True}
    source.unlink()
    return record


def native_samples(samples):
    values = np.asarray(samples, np.float32)
    if (values.ndim != 2 or values.shape[1] != 3 or not 1 <= len(values) <= 20000
            or not np.isfinite(values).all() or np.max(np.abs(values)) > 1e20):
        raise ValueError("Invalid shoulder sample payload")
    result = subprocess.run([str(color.tone.EXE), "--shoulder-samples"],
        input=json.dumps({"schema": "dfee.k64-shoulder-samples.v1", "samples": values.tolist()}),
        capture_output=True, text=True, check=True)
    data = json.loads(result.stdout)
    if (data.get("schema") != "dfee.k64-shoulder-controls.v1"
            or set(data["rows"]) != set(NAMES) or set(data["profiles"]) != set(NAMES)
            or data["app_changed"] is not False or data["stock_calibrated"] is not False):
        raise ValueError("Unexpected shoulder contract")
    for name in NAMES:
        if len(data["rows"][name]) != len(values):
            raise ValueError("Missing shoulder samples")
        for row, source in zip(data["rows"][name], values, strict=True):
            if not np.array_equal(row["input"], source) or not np.array_equal(row["exposed"], source):
                raise ValueError("Shoulder changed input or exposure")
    verify_profiles(data["profiles"])
    return data


def verify_profiles(profiles):
    original = profiles["original"]
    target = json.loads(color.tone.TARGET.read_text())["proposal"]["knots"]
    if original["tone_ev_curve"] != target:
        raise ValueError("Original K64 curve changed")
    for name in NAMES:
        profile = profiles[name]
        if (profile["enabled"] is not True or
                profile["zones_shadow_mid_highlight"] != original["zones_shadow_mid_highlight"]):
            raise ValueError("Shoulder comparison changed palette")
        expected = np.array(target, float)
        scale = {"original": 0, "mild": 1, "firm": 2}[name]
        for ev, reduction in ((2, .25), (3, .30), (5, .25)):
            expected[expected[:, 0] == ev, 1] -= scale * reduction
        expected_id = ("authored:kodachrome64-character.v1" if name == "original"
                       else f"authored:kodachrome64-shoulder-{name}.v1")
        if profile["id"] != expected_id or not np.array_equal(profile["tone_ev_curve"], expected):
            raise ValueError("Unexpected shoulder knots or identity")


def numerical(view):
    coordinates = color.atlas_coordinates()
    data = native_samples(color.swatches(coordinates))
    replay_errors = {}
    for name in NAMES:
        expected = color.replay(data["rows"][name], data["profiles"][name])
        errors = {}
        for stage, reference in expected.items():
            actual = np.array([row[stage] for row in data["rows"][name]])
            error = float(np.max(np.abs(actual-reference)/np.maximum(1, np.abs(reference))))
            if not np.isfinite(actual).all() or error > 5e-6:
                raise ValueError(f"Shoulder replay failed: {name}/{stage}")
            errors[stage] = error
        replay_errors[name] = errors
    dense = np.linspace(-16, 16, 3201)
    original, _ = color.tone.reference_curve(data["profiles"]["original"]["tone_ev_curve"], dense)
    target = json.loads(color.tone.TARGET.read_text())
    meter = audit.ColorMetrology()
    results = {}
    for name in NAMES:
        knots = data["profiles"][name]["tone_ev_curve"]
        mapped, slope = color.tone.reference_curve(knots, dense)
        if not np.all(np.diff(mapped) > 0) or not np.all(slope > 0):
            raise ValueError("Shoulder is not strictly monotone")
        anchors = target["anchors"]
        scenes = color.tone.neutral_curve(knots, [a["ev"] for a in anchors] + [-.125, .125])
        before = color.baseline.array_sha256(scenes)
        shown = view.render(scenes)
        if before != color.baseline.array_sha256(scenes):
            raise ValueError("View mutated neutral samples")
        ys = [meter.measure(p[0], display=True)["Y_D65"] for p in shown]
        results[name] = {
            "minimum_curve_derivative": float(slope.min()),
            "maximum_difference_EV_below_zero": float(np.max(np.abs(mapped[dense <= 0]-original[dense <= 0]))),
            "maximum_difference_EV_zero_to_one": float(np.max(np.abs(mapped[(dense > 0) & (dense < 1)]-original[(dense > 0) & (dense < 1)]))),
            "midtone_display_logY_slope": float(np.log2(ys[-1]/ys[-2])/.25),
            "original_neutral_targets": [{**a, "actual_y": y, "passed": a["min_y"] <= y <= a["max_y"]}
                                         for a, y in zip(anchors, ys[:len(anchors)], strict=True)]}
    stress = native_samples([[0, 0, 0], [-1, -1, -1], [-.1, .2, 4], [8, .3, .2]])
    for name in NAMES:
        rows = stress["rows"][name]
        if rows[0]["output"] != [0, 0, 0] or rows[1]["output"] != [-1, -1, -1]:
            raise ValueError("Black/negative-Y bypass changed")
        if not np.isfinite([r["output"] for r in rows]).all():
            raise ValueError("Nonfinite signed/HDR output")
    return {"samples_per_variant": len(coordinates), "replay_errors": replay_errors,
            "curves": results, "profiles": data["profiles"], "stress": "pass"}


def photo(output, case, profiles, view, *, names=NAMES, recipes=RECIPES,
          long_edge=128, crop_edge=96, roi=None, columns=3, film_offsets=None):
    offsets = tuple(0. for _ in names) if film_offsets is None else tuple(film_offsets)
    if (len(names) != len(recipes) or len(set(names)) != len(names) or not names
            or len(offsets) != len(names)
            or any(type(v) not in (int, float) or not np.isfinite(v) or abs(v) > 16 for v in offsets)
            or type(columns) is not int or columns < 1 or len(names) % columns
            or type(long_edge) is not int or not 16 <= long_edge <= 1024
            or type(crop_edge) is not int or not 16 <= crop_edge <= 384):
        raise ValueError("Invalid photographic comparison grid")
    placement = color.PLACEMENTS[case]
    if any(not -16 <= placement+offset <= 16 for offset in offsets):
        raise ValueError("Combined input placement and film EV outside supported range")
    prior_path = REPO/"test-outputs"/f"k64-color-{case}-20261128"/"technical/report.json"
    prior = json.loads(prior_path.read_text())
    if roi is None:
        roi = (audit.crop_region(case, prior["scene_input"]["geometry"]) if case in ("flower", "portrait")
               else list(prior["regions"][0]))
        roi[2:] = [crop_edge, crop_edge]
    if (len(roi) != 4 or any(type(v) is not int for v in roi) or min(roi[:2]) < 0
            or roi[2:] != [crop_edge, crop_edge]
            or roi[0]+roi[2] > prior["scene_input"]["geometry"]["full_frame_width"]
            or roi[1]+roi[3] > prior["scene_input"]["geometry"]["full_frame_height"]):
        raise ValueError("Invalid photographic crop")
    technical = output/case
    LOG.info("%s: %s; fixed input %+.1f EV; creative offsets %s", case, "/".join(names), placement, offsets)
    _, transport = color.tone.raw.run_case(Path("E:/new_raws")/color.CASES[case], technical, "on",
        regions=[roi], bounded=True, clip_policy="auto", camera_color="inverse-color-matrix",
        technical_long_edge=32, character={"long_edge":long_edge, "crop_edge":crop_edge,
            "trace_samples":True, "trace_crop_samples":True,
            "variants":[{"id":name, "recipe":recipe, "film_ev":placement+offset}
                        for name, recipe, offset in zip(names, recipes, offsets, strict=True)]})
    native = json.loads((technical/"report.json").read_text())
    if any(native["scene_input"][k] != prior["scene_input"][k]
           for k in ("source_identity", "statistics", "geometry")):
        raise ValueError("Shoulder run changed camera baseline")
    images, summaries = {}, []
    for entry in native["character"]:
        name, region = entry["variant"], entry["region"]
        if name not in names or region not in ("overview", "crop0") or (name, region) in images:
            raise ValueError("Unexpected shoulder image grid")
        if (any(entry["profile"][k] != v for k, v in profiles[name].items())
                or entry["recipe"] != recipes[names.index(name)]
                or entry["film_ev"] != placement+offsets[names.index(name)]):
            raise ValueError("Photograph changed shoulder profile/exposure")
        pixels = load_crop(technical, entry["filename"])
        verify_character(entry, native["scene_input"], pixels)
        if len(entry.get("sample_traces", [])) != 9:
            raise ValueError("Missing shoulder image traces")
        for trace in entry["sample_traces"]:
            x, y = trace["proxy_xy"]
            if not np.array_equal(trace["output"], pixels[y, x]):
                raise ValueError("Shoulder trace/pixel mismatch")
            audit.validate_trace(trace, entry["profile"], placement+offsets[names.index(name)])
        images[name, region] = pixels
    if len(images) != len(names)*2:
        raise ValueError("Missing shoulder photograph arm")
    pruned = prune_proxies(technical)
    archived = archive_report(technical)
    for region in ("overview", "crop0"):
        panels = []
        for name in names:
            pixels = images[name, region]
            before = color.baseline.array_sha256(pixels)
            shown = view.render(pixels)
            if color.baseline.array_sha256(pixels) != before:
                raise ValueError("View mutated photograph")
            panels.append(panel(shown, name))
            summaries.append({"variant":name, "region":region, "scene_sha256":before,
                              "display_min":float(shown.min()), "display_max":float(shown.max())})
        rows = [np.concatenate(panels[i:i+columns], axis=1) for i in range(0, len(panels), columns)]
        write_png(output/f"{case}-{region}.png", np.concatenate(rows, axis=0))
    return {"case":case, "placement_ev":placement, "creative_film_ev":0 if not any(offsets) else None,
            "film_offsets_ev":dict(zip(names, offsets, strict=True)),
            "readout_ev":0, "view_ev":0, "roi":roi, "seconds":transport["seconds"],
            "camera_baseline_unchanged":True, "pruned_proxies":pruned,
            "native_report_archive":archived,
            "outputs":summaries, "visual_review":"pending"}


def run(output, cases):
    if not cases or len(set(cases)) != len(cases) or any(c not in color.CASES for c in cases):
        raise ValueError("Select unique known cases")
    output = research_storage.validate_output(REPO, output)
    view = color.baseline.AcesView()
    native_sha, raw_sha = digest(color.tone.EXE), digest(color.tone.raw.EXE)
    output.mkdir()
    report = {"schema":"dfee.k64-shoulder-reference.v1", "status":"running",
        "app_changed":False, "stock_calibrated":False, "palette_changed":False,
        "runner_sha256":digest(Path(__file__)), "native_sha256":native_sha,
        "raw_sha256":raw_sha, "view":view.provenance, "photographs":[],
        "decision":"hold_pending_visual_and_original_target_review"}
    try:
        report["numerical"] = numerical(view)
        for case in cases:
            report["photographs"].append(photo(output, case, report["numerical"]["profiles"], view))
            save_json(output/"report.json", report)
        if native_sha != digest(color.tone.EXE) or raw_sha != digest(color.tone.raw.EXE):
            raise ValueError("Native producer changed during run")
        report["status"] = "complete"
    except Exception:
        report["status"] = "failed"
        LOG.exception("K64 shoulder comparison failed")
        raise
    finally:
        save_json(output/"report.json", report)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cases", nargs="+", choices=tuple(color.CASES), default=list(color.CASES))
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    run(args.output, args.cases)
