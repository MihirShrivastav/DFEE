"""Offline clipped-highlight diagnosis; never changes RAW rendering behavior.

python tools/research_storage.py run --output test-outputs/lamp-trace-NEW --limit-mib 64 -- \
  python tools/clipped_highlight_reference.py --output test-outputs/lamp-trace-NEW
"""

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
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import raw_baseline_reference as baseline
from tools import research_storage
from tools.halation_reference import save_json

LOG = logging.getLogger("clipped-highlight-reference")
AUDIT = REPO / "cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_exposure_audit.exe"


def digest(path):
    sha = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            sha.update(block)
    return sha.hexdigest()


def load_crop(directory, filename):
    path = directory / filename
    if path.parent.resolve() != directory.resolve() or path.suffix != ".pfm" or research_storage.is_link(path):
        raise ValueError("Invalid crop path")
    field = cv2.imread(str(path), cv2.IMREAD_UNCHANGED)
    if field is None or field.dtype != np.float32:
        raise ValueError("Invalid native float crop")
    return baseline.rgb_array(field[:, :, ::-1]).copy()


def encode_srgb(linear):
    light = np.clip(baseline.rgb_array(linear), 0, 1)
    return np.where(light <= .0031308, light * 12.92, 1.055 * light ** (1 / 2.4) - .055)


def panel(field, text):
    pixels = np.rint(np.clip(baseline.rgb_array(field), 0, 1) * 255).astype(np.uint8)
    result = np.full((pixels.shape[0] + 30, pixels.shape[1], 3), 24, dtype=np.uint8)
    result[30:] = pixels
    cv2.putText(result, text, (8, 19), cv2.FONT_HERSHEY_SIMPLEX, .43, (230, 230, 230), 1, cv2.LINE_AA)
    return result.astype(np.float32) / 255


def validate_audit(report):
    if report.get("schema") != "dfee.exposure-audit.v1" or report.get("status") != "complete":
        raise ValueError("Expected complete exposure audit")
    trace = report.get("clipped_highlight_trace", {})
    if trace.get("schema") != "dfee.clipped-highlight-trace.v1" or trace.get("status") != "complete":
        raise ValueError("Missing complete opt-in highlight trace")
    if trace.get("correction_applied") is not False:
        raise ValueError("Diagnosis cannot contain a correction")
    return trace


def verify_synthetic(samples, matrix):
    distorted = 0
    for row in samples:
        known = np.asarray(row["known_camera"], dtype=np.float64)
        clipped = np.asarray(row["clipped_camera"], dtype=np.float64)
        np.testing.assert_array_equal(clipped, np.minimum(known, 1))
        if row["clipped_channels"] != np.flatnonzero(known > 1).tolist():
            raise ValueError("Incorrect authored clipping classification")
        np.testing.assert_allclose(matrix @ known, row["known_prophoto"], atol=2e-6, rtol=3e-7)
        np.testing.assert_allclose(matrix @ clipped, row["clipped_prophoto"], atol=4e-7, rtol=3e-7)
        difference = float(np.abs(known / known.sum() - clipped / clipped.sum()).sum()) if known.sum() else 0
        np.testing.assert_allclose(difference, row["camera_chromaticity_l1_difference"], atol=2e-7)
        distorted += difference > 1e-7
    if not distorted:
        raise ValueError("No channel-ratio distortion demonstrated")
    return {"verified_pairs": len(samples), "ratio_distorted_pairs": distorted,
            "method": "independent NumPy matrix, clipping classification and unit-sum camera chromaticity"}


def evaluate(native, output, view):
    audit_path = native / "report.json"
    audit = json.loads(audit_path.read_text())
    trace = validate_audit(audit)
    profile_path = Path(trace["technical_context"]["profile"]["source_file"])
    white = np.asarray(trace["technical_context"]["camera_white_applied"], dtype=np.float64)
    matrix = baseline.matrix3(trace["technical_context"]["camera_to_working_matrix"])
    # Native stage computations are also checked against an independent NumPy multiplication.
    verification = []
    for point in trace["points"]:
        camera = np.asarray(point["camera_rgb"], dtype=np.float64)
        np.testing.assert_allclose(matrix @ camera, point["technical_prophoto"], atol=3e-7, rtol=2e-7)
        np.testing.assert_allclose(camera / white, point["wb_only_camera_rgb"], atol=1e-12)
        point_scene = np.asarray(point["technical_prophoto"], dtype=np.float64).reshape(1, 1, 3)
        verification.append({"label": point["label"], "output_xy": point["output_xy"],
                             "aces_encoded_by_view_ev": {str(ev): view.render(point_scene, ev)[0, 0].tolist()
                                                          for ev in (-2, 0, 2)}})
    comparisons, retained_inputs = {}, []
    for label, crop in trace["crops"].items():
        LOG.info("Review comparison: %s", label)
        fields = {key: load_crop(native, crop[key])
                  for key in ("camera", "technical", "cap_only", "adobe_production_linear_srgb")}
        np.testing.assert_allclose(fields["camera"].astype(np.float64) @ matrix.T, fields["technical"],
                                   rtol=2e-6, atol=4e-7)
        rows = []
        production = encode_srgb(fields["adobe_production_linear_srgb"])
        for ev in (-2, 0, 2):
            rows.append(np.concatenate([
                panel(view.render(fields["technical"], ev), f"Technical ACES {ev:+d} EV"),
                panel(view.render(fields["cap_only"], ev), f"Cap only + ACES {ev:+d} EV (diagnostic)"),
                panel(production, "Existing Adobe-compatible (fixed 0 EV)")], axis=1))
        comparisons[label] = baseline.write_png(output / f"{label}.png", np.concatenate(rows, axis=0))
        comparisons[label]["source_rect_xywh"] = crop["output_rect_xywh"]
        comparisons[label]["scale"] = "one source pixel per comparison image pixel; no resize"
        comparisons[label]["cap_changed_unclipped_channels"] = crop["cap_changed_channels_in_unclipped_pixels"]
        for key in fields:
            path = native / crop[key]
            retained_inputs.append({"file": str(path.relative_to(output)), "bytes": path.stat().st_size,
                                    "sha256": digest(path), "pruned": False})
    synthetic = trace["synthetic"]
    synthetic_checks = verify_synthetic(synthetic["samples"], matrix)
    ramp_images = []
    for color in range(4):
        samples = [row for row in synthetic["samples"] if row["color_index"] == color]
        for key in ("known_prophoto", "clipped_prophoto"):
            scene = np.array([row[key] for row in samples], dtype=np.float64)[None]
            tiles = np.repeat(np.repeat(view.render(scene), 56, axis=1), 42, axis=0)
            ramp_images.append(panel(tiles, f"Authored color {color}: {key}; E=0,.18,.5,.999,1,1.01,1.1,1.5,1.71,1.86,2,4,8"))
    comparisons["synthetic_ramps"] = baseline.write_png(output / "synthetic_ramps.png", np.concatenate(ramp_images))
    return {"schema": "dfee.clipped-highlight-reference.v1", "status": "complete",
            "native_report": "native/report.json", "native_report_sha256": digest(audit_path),
            "profile_sha256": digest(profile_path),
            "independent_synthetic_checks": synthetic_checks,
            "view": view.provenance, "point_view_trace": verification, "comparisons": comparisons,
            "retention": retained_inputs, "visual_review": "pending_manual_review",
            "app_behavior_changed": False, "correction_proposed_or_applied": False}


def prune_owned_crops(output, report):
    # Only remove the generated exact filenames in this run's retention manifest.
    native = output / "native"
    for item in report["retention"]:
        path = output / item["file"]
        if path.parent.resolve() != native.resolve() or path.suffix != ".pfm":
            raise ValueError("Refusing non-owned crop deletion")
        if any(research_storage.is_link(p) for p in (path, native, output)) or digest(path) != item["sha256"]:
            raise ValueError("Crop changed or linked; refusing deletion")
    save_json(output / "report.json", report)
    for item in report["retention"]:
        (output / item["file"]).unlink()
        item["pruned"] = True
    report["retention_note"] = "Native-scale PNGs and scalar/CFA traces retained; regenerable float crops pruned after verification."
    save_json(output / "report.json", report)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--raw", type=Path, default=Path("E:/new_raws/4592278954.raf"))
    parser.add_argument("--regions", type=Path, default=REPO / "docs/research/halation-night-regions.json")
    args = parser.parse_args()
    output = research_storage.validate_output(REPO, args.output)
    if not args.raw.is_file() or not args.regions.is_file() or not AUDIT.is_file():
        raise ValueError("Missing source RAW, regions or active exposure audit build")
    view = baseline.AcesView()
    source_hash = digest(args.raw)
    output.mkdir()
    command = [str(AUDIT), str(REPO), str(args.raw.resolve()), str(args.regions.resolve()),
               str(output / "native"), "--trace-clipped-highlight"]
    LOG.info("Starting unchanged-decoder exposure audit with highlight trace")
    start = time.perf_counter()
    subprocess.run(command, cwd=REPO, check=True)
    report = evaluate(output / "native", output, view)
    report.update(command=command, elapsed_seconds=time.perf_counter() - start,
                  executable_sha256=digest(AUDIT), source_sha256=source_hash,
                  regions_sha256=digest(args.regions))
    if digest(args.raw) != source_hash:
        raise ValueError("Source RAW changed during audit")
    prune_owned_crops(output, report)
    LOG.info("Diagnosis evidence complete; manual review and cause verdict remain required")


if __name__ == "__main__":
    logging.basicConfig(level=logging.INFO, format="%(name)s: %(message)s")
    main()
