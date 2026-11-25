"""Offline fixed-exposure headroom comparison; launch through research_storage.py."""

import argparse
import hashlib
import json
import logging
from pathlib import Path
import subprocess
import sys
import time

import cv2
import numpy as np

REPO = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(REPO))
from tools import raw_baseline_reference as baseline
from tools import research_storage
from tools.halation_reference import read_rgb, save_json, validate_regions

LOG = logging.getLogger("raw-headroom-reference")
NATIVE = REPO / "cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_raw_headroom_reference.exe"
MODES = ("existing", "fixed_scaled_v1", "deferred_normalization_v1")


def validate_native(report):
    if report.get("schema") != "dfee.raw-headroom-input.v1" or report.get("status") != "complete":
        raise ValueError("Incomplete or unsupported headroom report")
    if report.get("scene_ev") != 0 or report.get("view_ev") != 0:
        raise ValueError("Uncontrolled exposure placement")
    modes = report["modes"]
    for name in MODES:
        mode = modes[name]
        baseline.matrix3(mode["camera_to_prophoto_d50"])
        if mode["width"] != modes["existing"]["width"] or mode["height"] != modes["existing"]["height"]:
            raise ValueError("Geometry changed")
        if mode["camera_to_prophoto_d50"] != modes["existing"]["camera_to_prophoto_d50"]:
            raise ValueError("Technical matrix changed")
        decode = mode["decode_context"]
        settings = decode["settings"]
        if (settings["no_auto_bright"] != 1 or settings["highlight"] != 0 or settings["gamma"] != [1, 1]
                or settings["user_multipliers"] != [1, 1, 1, 1] or settings["half_size"]):
            raise ValueError("Uncontrolled decode setting")
        if name == "existing" and (settings["adjust_maximum_thr"] != .75 or settings["no_auto_scale"] != 0):
            raise ValueError("Existing control is not the audited decode convention")
        if name != "existing":
            ref = decode["reference_decode"]
            denominator = ref["normalization_denominator"]
            if (ref["mode"] != name or ref["schema"] != "dfee.raw-reference-decode.v1"
                    or not ref["output_lut_identity"] or settings["adjust_maximum_thr"] != 0
                    or settings["no_auto_scale"] != int(name == "deferred_normalization_v1")
                    or type(denominator) is not int or not 1 <= denominator <= 65535
                    or ref["above_one_is_storage_clipping"]):
                raise ValueError("Unqualified headroom mode")
    fixed = modes["fixed_scaled_v1"]["decode_context"]["reference_decode"]
    candidate = modes["deferred_normalization_v1"]["decode_context"]["reference_decode"]
    if fixed["normalization_denominator"] != candidate["normalization_denominator"]:
        raise ValueError("Normalization denominator changed")


def listed_files(report):
    items = list(report["files"])
    for name in MODES:
        items.extend(report["modes"][name]["files"])
    names = [item["file"] for item in items]
    if len(set(names)) != len(names):
        raise ValueError("Duplicate owned evidence filename")
    for item in items:
        name = item["file"]
        if (Path(name).name != name or "\\" in name or not name.endswith(".pfm")
                or not name.startswith(tuple(mode + "_" for mode in MODES))):
            raise ValueError("Invalid owned evidence filename")
    return items


def prune(native, root, report):
    if root.resolve() not in native.resolve().parents:
        raise ValueError("Evidence escapes research session")
    for ancestor in (native, *native.parents):
        if research_storage.is_link(ancestor):
            raise ValueError("Linked evidence or ancestor")
        if ancestor == root:
            break
    files = listed_files(report)
    records = []
    for item in files:
        path = native / item["file"]
        if research_storage.is_link(path) or not path.is_file() or path.stat().st_size != item["bytes"]:
            raise ValueError("Owned evidence changed")
        records.append({"file": path.name, "bytes": path.stat().st_size,
                        "sha256": hashlib.sha256(path.read_bytes()).hexdigest()})
    record = {"schema": "dfee.headroom-retention.v1", "status": "planned", "files": records,
              "reason": "regenerable float proxies/crops; reports and encoded comparisons retained"}
    save_json(native / "retention.json", record)
    for item in records:
        (native / item["file"]).unlink()
    record["status"] = "pruned"
    save_json(native / "retention.json", record)


def comparison(fields, names, view, overview=False):
    if not fields or len(fields) != len(names) or any(field.shape != fields[0].shape for field in fields):
        raise ValueError("Comparison labels or geometry disagree")
    rows = []
    for ev in (-2, 0, 2):
        columns = []
        for field, name in zip(fields, names):
            encoded = view.render(field, ev)
            if overview:
                h, w = encoded.shape[:2]
                scale = min(1, 640 / max(h, w))
                encoded = cv2.resize(encoded, (max(1, round(w * scale)), max(1, round(h * scale))), interpolation=cv2.INTER_AREA)
            header = np.full((24, encoded.shape[1], 3), 19, dtype=np.uint8)
            cv2.putText(header, f"{name} {ev:+d} EV", (5, 16), cv2.FONT_HERSHEY_SIMPLEX, .4,
                        (217, 217, 217), 1, cv2.LINE_AA)
            columns.append(np.vstack((header.astype(float) / 255, encoded)))
        rows.append(np.hstack(columns))
    return np.vstack(rows)


def evaluate(name, raw, regions, output, args, view):
    output.mkdir()
    save_json(output / "regions.json", regions)
    native = output / "native"
    command = [str(args.native.resolve()), str(raw.resolve()), str((output / "regions.json").resolve()),
               str(native.resolve()), str(args.long_edge)]
    LOG.info("full-size three-mode decode: %s", name)
    started = time.perf_counter()
    source_stat = (raw.stat().st_size, raw.stat().st_mtime_ns)
    with (output / "native.log").open("w", encoding="utf-8") as log:
        subprocess.run(command, check=True, stdout=log, stderr=subprocess.STDOUT, cwd=REPO)
    report = json.loads((native / "report.json").read_text(encoding="utf-8"))
    validate_native(report)
    result = {"schema": "dfee.raw-headroom-case.v1", "status": "running", "command": command,
              "native_report": "native/report.json", "viewing": view.provenance, "comparisons": [],
              "review_status": "requires_actual_image_review", "absolute_camera_exposure_calibrated": False,
              "sensor_highlight_reconstruction": False}
    evidence = args.control_evidence
    if evidence and evidence.is_file():
        previous = json.loads(evidence.read_text(encoding="utf-8"))["cases"].get(name)
        if previous and Path(previous["source"]).resolve() == raw.resolve():
            if previous["observation_invariance"]["matching_full_camera_fnv1a64"] != report["modes"]["existing"]["float32_fnv1a64"]:
                raise ValueError("Existing control changed from audited camera pixels")
            result["previous_control_fingerprint_matches"] = True
    for label in ("overview", *regions, "maximum_difference"):
        names = MODES if label != "maximum_difference" else MODES[1:]
        scenes = []
        for mode in names:
            camera = read_rgb(native / f"{mode}_{label}.pfm")
            scenes.append(baseline.scene_samples(camera, report["modes"][mode]["camera_to_prophoto_d50"]))
        hashes = [baseline.array_sha256(scene) for scene in scenes]
        encoded = comparison(scenes, names, view, overview=label == "overview")
        if hashes != [baseline.array_sha256(scene) for scene in scenes]:
            raise ValueError("Viewing mutated scene samples")
        result["comparisons"].append(baseline.write_png(output / f"{label}.png", encoded))
    if source_stat != (raw.stat().st_size, raw.stat().st_mtime_ns):
        raise ValueError("Read-only source changed")
    result.update(status="complete", elapsed_seconds=time.perf_counter() - started,
                  fixed_vs_candidate=report["fixed_vs_candidate"], existing_vs_fixed=report["existing_vs_fixed"],
                  modes={mode: {key: report["modes"][mode][key] for key in
                                ("above_reference_white_rgb", "maximum_rgb", "mean_rgb")} for mode in MODES})
    save_json(output / "report.json", result)
    prune(native, args.output.resolve(), report)
    return result


def run(args):
    output = research_storage.validate_output(REPO, args.output)
    if not args.native.is_file():
        raise ValueError("Build the offline native headroom reference first")
    cases = {"single": (args.raw, {"centre": [.25, .25, .75, .75]})} if args.raw else {
        name: (args.raw_root / filename, regions) for name, (filename, regions) in baseline.CORPUS.items()}
    for raw, regions in cases.values():
        if not raw.is_file():
            raise ValueError(f"Missing read-only source: {raw}")
        validate_regions(regions)
    view = baseline.AcesView()
    output.mkdir()
    report = {"schema": "dfee.raw-headroom-reference.v1", "status": "running", "cases": {},
              "decision": "hold_pending_actual_image_review", "production_changed": False,
              "native_sha256": hashlib.sha256(args.native.read_bytes()).hexdigest()}
    save_json(output / "report.json", report)
    try:
        subprocess.run([str(args.native.resolve()), "--self-test", str(output / "synthetic")], check=True, cwd=REPO)
        for name, (raw, regions) in cases.items():
            result = evaluate(name, raw, regions, output / name, args, view)
            report["cases"][name] = {"report": f"{name}/report.json", "status": result["status"]}
            save_json(output / "report.json", report)
        report["status"] = "complete"
        save_json(output / "report.json", report)
    except Exception as error:
        report.update(status="failed", error=str(error))
        save_json(output / "report.json", report)
        raise


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--raw", type=Path)
    source.add_argument("--corpus", choices=("baseline_smoke_v1",))
    parser.add_argument("--raw-root", type=Path, default=Path("E:/new_raws"))
    parser.add_argument("--native", type=Path, default=NATIVE)
    parser.add_argument("--control-evidence", type=Path, default=REPO / "test-outputs/base01-exposure-final/report.json")
    parser.add_argument("--long-edge", type=int, choices=(1024, 1536), default=1536)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(name)s:%(levelname)s:%(message)s")
    try:
        run(args)
    except Exception:
        LOG.exception("headroom comparison failed")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
