"""Offline no-film RAW reference. Run through tools/research_storage.py."""

import argparse
import hashlib
import importlib
import json
import logging
import math
from pathlib import Path
import subprocess
import sys
import time

import cv2
import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import install_baseline_reference as dependency
from tools import research_storage
from tools.halation_reference import read_rgb, region, save_json, validate_regions


LOG = logging.getLogger("raw-baseline-reference")
SCHEMA = "dfee.raw-baseline-reference.v1"
CONFIG = "cg-config-v4.0.0_aces-v2.0_ocio-v2.5"
DISPLAY = "sRGB - Display"
VIEW = "ACES 2.0 - SDR 100 nits (Rec.709)"
ADAPTER = REPO / "cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_halation_reference_input.exe"
# Match the actual technical developer's PCS coefficients, not encoded ProPhoto.
PROPHOTO_TO_PCS = np.array([[.7977, .1352, .0313], [.2880, .7119, .0001], [0, 0, .8249]])
AP0_TO_XYZ = np.array([[.9525523959, 0, .0000936786],
                       [.3439664498, .7281660966, -.0721325464], [0, 0, 1.0088251844]])
BRADFORD = np.array([[.8951, .2664, -.1614], [-.7502, 1.7135, .0367], [.0389, -.0685, 1.0296]])
SRGB_TO_PCS = np.array([[.4360747, .3850649, .1430804],
                        [.2225045, .7168786, .0606169], [.0139322, .0971045, .7141733]])

CORPUS = {
    "night": ("4592278954.raf", {"lamp_surround": [.620, .015, .780, .240],
                                   "no_entry_sign": [.490, .260, .615, .490],
                                   "red_signal": [.550, .610, .620, .710]}),
    "portrait": ("Free Raw Files - Tag @signatureeditsco 0J5A9961.cr2",
                 {"forehead": [.40, .10, .60, .19], "cheek": [.50, .27, .60, .33]}),
    "reflective": ("0905196799.nef", {"windshield": [.12, .17, .45, .50],
                                         "chrome": [.25, .40, .65, .70]}),
    "lighthouse": ("0992086920.nef", {"centre": [.25, .20, .75, .80]}),
}


def validate_ev(value):
    if not math.isfinite(value) or not -16 <= value <= 16:
        raise ValueError("Exposure must be finite within [-16,16] EV")
    return value


def rgb_array(values):
    values = np.asarray(values)
    if values.ndim != 3 or values.shape[2] != 3 or not values.size or not np.isfinite(values).all():
        raise ValueError("Expected nonempty finite H x W x 3 RGB")
    return values


def matrix3(values):
    matrix = np.asarray(values, dtype=np.float64).reshape(3, 3)
    if not np.isfinite(matrix).all() or abs(np.linalg.det(matrix)) < 1e-10:
        raise ValueError("Expected finite nonsingular technical matrix")
    return matrix


def inverse_camera_characterization(context):
    """Existing native no-forward normalization plus DNG ColorMatrix/Bradford.

    Return the retained-technical-to-candidate matrix and camera-to-working matrix.
    An existing explicit scene gain is preserved, not undone or applied twice.
    """
    profile = context["profile"]
    weight = context["calibration_weight_first"]
    xy = np.asarray(context["inferred_white_xy"], dtype=np.float64)
    gain = context.get("explicit_exposure_gain", 1.)
    exposure = validate_ev(context.get("explicit_exposure_ev", 0.))
    if (isinstance(weight, bool) or not np.isfinite(weight) or not 0 <= weight <= 1
            or xy.shape != (2,) or not np.isfinite(xy).all() or xy[0] <= 0 or xy[1] <= 0 or xy.sum() >= 1
            or isinstance(gain, bool) or not np.isfinite(gain) or gain <= 0
            or not np.isclose(gain, 2.**exposure, rtol=1e-12, atol=0)):
        raise ValueError("Invalid camera white, profile weight or explicit scene gain")
    first = matrix3(profile["color1"])
    second = matrix3(profile["color2"]) if profile["has_color2"] else first
    color = matrix3(weight * first + (1-weight) * second)
    x, y = xy
    source_white = np.array([x/y, 1., (1-x-y)/y])
    d50 = np.array([.3457/.3585, 1., (1-.3457-.3585)/.3585])
    ratios = (BRADFORD @ source_white) / (BRADFORD @ d50)
    if not np.isfinite(ratios).all() or np.any(ratios <= 0):
        raise ValueError("Unusable Bradford cone responses")
    adaptation = np.linalg.solve(BRADFORD, np.diag(ratios) @ BRADFORD)
    pcs_to_camera = color @ adaptation
    scale = np.max(pcs_to_camera @ d50)
    if not np.isfinite(scale) or scale <= 0:
        raise ValueError("Invalid inverse camera normalization")
    alternative = np.linalg.solve(PROPHOTO_TO_PCS, np.linalg.inv(pcs_to_camera/scale)) * gain
    selected = matrix3(context["camera_to_working_matrix"])
    return alternative @ np.linalg.inv(selected), alternative


def prophoto_to_ap0():
    source_white = PROPHOTO_TO_PCS @ np.ones(3)
    destination_white = AP0_TO_XYZ @ np.ones(3)
    adaptation = np.linalg.solve(BRADFORD, np.diag((BRADFORD @ destination_white)
                                                   / (BRADFORD @ source_white)) @ BRADFORD)
    return np.linalg.solve(AP0_TO_XYZ, adaptation @ PROPHOTO_TO_PCS)


def scene_samples(camera, camera_to_prophoto, scene_ev=0):
    camera = rgb_array(camera)
    if (camera < 0).any():
        raise ValueError("Decoded camera samples must be nonnegative")
    return (camera.astype(np.float64) @ matrix3(camera_to_prophoto).T) * 2. ** validate_ev(scene_ev)


class AcesView:
    def __init__(self):
        dependency.verify_install()
        self.ocio = importlib.import_module("PyOpenColorIO")
        self.config = self.ocio.Config.CreateFromBuiltinConfig(CONFIG)
        self.config.validate()
        if DISPLAY not in self.config.getDisplays() or VIEW not in self.config.getViews(DISPLAY):
            raise ValueError("Pinned OCIO display/view unavailable")
        if self.config.getColorSpace("ACES2065-1") is None or self.config.getDisplayViewLooks(DISPLAY, VIEW):
            raise ValueError("Missing input space or unexpected creative look")
        transform = self.ocio.DisplayViewTransform(src="ACES2065-1", display=DISPLAY,
                                                  view=VIEW, looksBypass=True, dataBypass=False)
        processor = self.config.getProcessor(transform)
        self.cpu = processor.getDefaultCPUProcessor()
        self.to_ap0 = prophoto_to_ap0()
        self.provenance = {
            "ocio_version": self.ocio.__version__, "wheel_sha256": dependency.SHA256,
            "config": CONFIG, "display": DISPLAY, "view": VIEW, "input": "ACES2065-1",
            "config_cache_id": self.config.getCacheID(), "processor_cache_id": processor.getCacheID(),
            "config_serialization_sha256": hashlib.sha256(self.config.serialize().encode()).hexdigest(),
            "creative_looks": [], "display_encoding_already_applied": True,
            "prophoto_to_pcs_d50": PROPHOTO_TO_PCS.tolist(), "ap0_to_xyz": AP0_TO_XYZ.tolist(),
            "source_pcs_white_xyz": (PROPHOTO_TO_PCS @ np.ones(3)).tolist(),
            "destination_ap0_white_xyz": (AP0_TO_XYZ @ np.ones(3)).tolist(),
            "chromatic_adaptation": "Bradford_relative_not_measured_illuminant",
            "prophoto_to_ap0": self.to_ap0.tolist(), "cpu": "default_float32_processor"}

    def render(self, scene, view_ev=0):
        scene = rgb_array(scene)
        # OCIO modifies arrays in place: never hand it the retained scene buffer.
        ap0 = np.array((scene @ self.to_ap0.T) * 2. ** validate_ev(view_ev), dtype=np.float32, order="C")
        if not np.isfinite(ap0).all():
            raise ValueError("View input overflow")
        self.cpu.applyRGB(ap0)
        if not np.isfinite(ap0).all():
            raise ValueError("OCIO returned nonfinite display samples")
        return ap0


def legacy_view(scene, view_ev=0):
    linear = rgb_array(scene) @ np.linalg.solve(SRGB_TO_PCS, PROPHOTO_TO_PCS).T
    light = np.clip(linear * 2. ** validate_ev(view_ev), 0, 1)
    return np.where(light <= .0031308, light * 12.92, 1.055 * light ** (1 / 2.4) - .055)


def array_sha256(field):
    return hashlib.sha256(np.ascontiguousarray(field).view(np.uint8)).hexdigest()


def stats(field):
    pixels = rgb_array(field).reshape(-1, 3)
    return {"shape": list(field.shape), "min_rgb": pixels.min(axis=0).tolist(),
            "max_rgb": pixels.max(axis=0).tolist(), "mean_rgb": pixels.mean(axis=0, dtype=np.float64).tolist(),
            "negative_channels": int((pixels < 0).sum()), "above_one_channels": int((pixels > 1).sum())}


def write_png(path, encoded):
    # Both views have already applied their transfer function. Only quantization remains.
    encoded = rgb_array(encoded)
    pixels = np.rint(np.clip(encoded[:, :, ::-1], 0, 1) * 255).astype(np.uint8)
    if not cv2.imwrite(str(path), pixels):
        raise OSError("Comparison write failed")
    restored = cv2.imread(str(path), cv2.IMREAD_UNCHANGED)
    if restored is None or not np.array_equal(restored, pixels):
        raise ValueError("PNG verification failed")
    return {"file": path.name, "width": pixels.shape[1], "height": pixels.shape[0],
            "sha256": hashlib.sha256(path.read_bytes()).hexdigest(), "encoded_space": "sRGB",
            "icc_embedded": False, "verified_exact": True}


def annotated_pair(left, right, ev, overview=False):
    if overview:
        h, w = left.shape[:2]
        scale = min(1, 768 / max(h, w))
        size = (max(1, round(w * scale)), max(1, round(h * scale)))
        left, right = [cv2.resize(image, size, interpolation=cv2.INTER_AREA) for image in (left, right)]
    pair = np.hstack((left, right))
    # OpenCV 5 text drawing requires uint8. Draw only the caption strip there;
    # keep the actual encoded image samples in float until final quantization.
    header = np.full((24, pair.shape[1], 3), 19, dtype=np.uint8)
    for x, label in ((5, "Clipped technical sRGB"), (left.shape[1] + 5, "ACES reference")):
        # Crop labels may not fit at narrow native scale; use a bounded font size.
        text = f"{label} {ev:+g} EV"
        width = cv2.getTextSize(text, cv2.FONT_HERSHEY_SIMPLEX, .4, 1)[0][0]
        font = min(.4, .4 * max(1, left.shape[1] - 10) / width)
        cv2.putText(header, text, (x, 16), cv2.FONT_HERSHEY_SIMPLEX, font, (217, 217, 217), 1, cv2.LINE_AA)
    return np.vstack((header.astype(pair.dtype) / 255., pair))


def read_input(directory):
    metadata = json.loads((directory / "input.json").read_text(encoding="utf-8"))
    if metadata.get("schema") != "dfee.halation-reference-input.v1" or metadata.get("status") != "complete":
        raise ValueError("Incomplete or unsupported technical adapter output")
    if metadata.get("camera_rgb") != "camera.pfm" or metadata.get("ceiling_fraction") != "ceiling_fraction.tif":
        raise ValueError("Unexpected adapter filenames")
    camera = read_rgb(directory / "camera.pfm")
    ceiling = read_rgb(directory / "ceiling_fraction.tif")
    if list(camera.shape[:2]) != [metadata["height"], metadata["width"]] or ceiling.shape != camera.shape:
        raise ValueError("Adapter dimensions disagree")
    if (ceiling > 1 + 1e-6).any() or not np.allclose(camera.mean(axis=(0, 1)),
            metadata["full_camera_mean_rgb"], rtol=0, atol=2e-6):
        raise ValueError("Invalid ceiling coverage or serialized exposure mean")
    matrix3(metadata["camera_to_prophoto_d50"])
    summary = metadata["technical_full_resolution"]
    if summary["working_space"] != "linear_prophoto_d50" or summary["exposure_ev"] != 0:
        raise ValueError("Unexpected technical domain/exposure")
    return camera, ceiling, metadata


def prune_inputs(directory, root):
    """Only the two verified, generated adapter files; never recursive deletion."""
    root = root.absolute()
    directory = directory.absolute()
    if not directory.is_relative_to(root) or directory == root:
        raise ValueError("Input retention path escapes the research run")
    for path in (directory, *directory.parents):
        if path.is_symlink() or path.is_junction():
            raise ValueError("Refusing linked retention path")
        if path == root:
            break
    if not directory.resolve().is_relative_to(root.resolve()):
        raise ValueError("Resolved input retention path escapes the research run")
    metadata = json.loads((directory / "input.json").read_text(encoding="utf-8"))
    if metadata.get("schema") != "dfee.halation-reference-input.v1" or metadata.get("status") != "complete":
        raise ValueError("Cannot prune unverified adapter output")
    files = []
    for key, expected in (("camera_rgb", "camera.pfm"), ("ceiling_fraction", "ceiling_fraction.tif")):
        path = directory / expected
        if metadata[key] != expected or path.is_symlink() or path.is_junction() or not path.is_file():
            raise ValueError("Invalid owned proxy path")
        files.append({"file": expected, "bytes": path.stat().st_size,
                      "sha256": hashlib.sha256(path.read_bytes()).hexdigest()})
    record = {"schema": "dfee.baseline-retention.v1", "status": "planned", "files": files,
              "reason": "regenerable adapter proxies; input metadata, metrics and comparisons retained"}
    save_json(directory / "retention.json", record)
    for item in files:
        (directory / item["file"]).unlink()
    record["status"] = "pruned"
    save_json(directory / "retention.json", record)
    LOG.info("pruned verified proxy inputs: %s", directory)


def evaluate_case(raw, output, regions, args, view):
    output.mkdir()
    report = {"schema": SCHEMA, "status": "running", "review_status": "requires_visual_review",
              "decision": "offline_reference_only_no_app_promotion", "input_raw": str(raw.resolve())}
    save_json(output / "report.json", report)
    started = time.perf_counter()
    try:
        LOG.info("decode: %s", raw.name)
        subprocess.run([str(args.adapter.resolve()), str(raw.resolve()),
                        str((output / "input").resolve()), str(args.long_edge)], check=True)
        decode_seconds = time.perf_counter() - started
        camera, ceiling, metadata = read_input(output / "input")
        scene = scene_samples(camera, metadata["camera_to_prophoto_d50"], args.scene_ev)
        original_hash = array_sha256(scene)
        full_mean = np.asarray(metadata["technical_full_resolution"]["mean_rgb"]) * 2. ** args.scene_ev
        if not np.allclose(scene.mean(axis=(0, 1)), full_mean, rtol=0, atol=1e-5 * 2. ** args.scene_ev):
            raise ValueError("Technical AREA proxy changed integrated scene exposure")
        report.update({"input": metadata, "source_file_bytes": raw.stat().st_size,
                       "source_mtime_ns": raw.stat().st_mtime_ns,
                       "scene_ev": args.scene_ev, "view_ev": args.view_ev,
                       "viewing": view.provenance, "scene": stats(scene), "scene_sha256": original_hash,
                       "ap0_before_view": stats(scene @ view.to_ap0.T),
                       "ceiling_mean_rgb": ceiling.mean(axis=(0, 1)).tolist(),
                       "uncertainty": {"sensor_headroom_known": False, "highlight_reconstruction": False,
                           "processing_ceiling_is_sensor_saturation": False,
                           "unflagged_samples_are_proven_reliable": False,
                           "absolute_camera_exposure_calibrated": False,
                           "night_plateau_evidence": "prior CFA audit; 4094 plateau is not reconstructed"},
                       "regions": {}, "view_offsets": [], "omitted_view_offsets": [], "comparisons": []})
        rows = []
        view_seconds = 0.
        crop_rows = {name: [] for name in validate_regions(regions)}
        for offset in (-2, 0, 2):
            ev = args.view_ev + offset
            if not -16 <= ev <= 16:
                report["omitted_view_offsets"].append({"offset": offset, "reason": "outside_supported_EV_range"})
                continue
            view_started = time.perf_counter()
            encoded = view.render(scene, ev)
            legacy = legacy_view(scene, ev)
            view_seconds += time.perf_counter() - view_started
            rows.append(annotated_pair(legacy, encoded, ev, overview=True))
            report["view_offsets"].append({"ev": ev, "aces_encoded": stats(encoded),
                                            "clipped_technical_encoded": stats(legacy)})
            for name, bounds in regions.items():
                crop_rows[name].append(annotated_pair(region(legacy, bounds), region(encoded, bounds), ev))
            if offset == 0:
                low_scene = cv2.resize(scene, (scene.shape[1] // 2, scene.shape[0] // 2), interpolation=cv2.INTER_AREA)
                display_then_reduce = cv2.resize(encoded, (low_scene.shape[1], low_scene.shape[0]), interpolation=cv2.INTER_AREA)
                reduce_then_display = view.render(low_scene, ev)
                report["sampling"] = {
                    "area_mean_absolute_error_rgb": np.abs(low_scene.mean(axis=(0, 1)) - scene.mean(axis=(0, 1))).tolist(),
                    "display_order_mean_absolute_error": float(np.abs(display_then_reduce - reduce_then_display).mean()),
                    "display_order_p99_absolute_error": float(np.percentile(np.abs(display_then_reduce - reduce_then_display), 99)),
                    "scope": "encoded-display differences, NOT linear energy error or proof of parity"}
                for name, bounds in regions.items():
                    report["regions"][name] = {"scene": stats(region(scene, bounds)),
                                               "aces_encoded": stats(region(encoded, bounds)),
                                               "ceiling_mean_rgb": region(ceiling, bounds).mean(axis=(0, 1)).tolist()}
        report["comparisons"].append(write_png(output / "overview.png", np.vstack(rows)))
        for name, images in crop_rows.items():
            report["comparisons"].append(write_png(output / f"{name}.png", np.vstack(images)))
        if array_sha256(scene) != original_hash:
            raise ValueError("Viewing altered retained scene samples")
        report.update(status="complete", scene_unchanged_by_view=True, elapsed_seconds=time.perf_counter() - started,
                      timings={"native_adapter_seconds": decode_seconds,
                               "comparison_views_seconds": view_seconds})
        save_json(output / "report.json", report)
        LOG.info("case complete: %s (%.2fs)", raw.name, report["elapsed_seconds"])
        return report
    except Exception as error:
        report.update(status="failed", error=str(error), decision="hold_failed_evaluation")
        save_json(output / "report.json", report)
        raise


def compare_resolutions(lower, higher, args, view):
    low_camera, _, low_meta = read_input(lower / "input")
    high_camera, _, high_meta = read_input(higher / "input")
    for key in ("source", "full_width", "full_height", "camera_to_prophoto_d50"):
        if low_meta[key] != high_meta[key]:
            raise ValueError("Resolution comparison source or transform disagrees")
    if high_camera.shape[0] <= low_camera.shape[0] or high_camera.shape[1] <= low_camera.shape[1]:
        raise ValueError("Convergence input must be higher resolution")
    low_scene = scene_samples(low_camera, low_meta["camera_to_prophoto_d50"], args.scene_ev)
    high_scene = scene_samples(high_camera, high_meta["camera_to_prophoto_d50"], args.scene_ev)
    size = (low_scene.shape[1], low_scene.shape[0])
    reduced = cv2.resize(high_scene, size, interpolation=cv2.INTER_AREA)
    display_fine = cv2.resize(view.render(high_scene, args.view_ev), size, interpolation=cv2.INTER_AREA)
    display_coarse = view.render(low_scene, args.view_ev)
    return {"lower_shape": list(low_scene.shape), "higher_shape": list(high_scene.shape),
            "scene_integral_absolute_error_rgb": np.abs(low_scene.mean(axis=(0, 1)) - high_scene.mean(axis=(0, 1))).tolist(),
            "scene_field_relative_l1": float(np.abs(low_scene - reduced).sum() / max(np.abs(reduced).sum(), 1e-30)),
            "display_mean_absolute_error": float(np.abs(display_fine - display_coarse).mean()),
            "display_p99_absolute_error": float(np.percentile(np.abs(display_fine - display_coarse), 99)),
            "scope": "proxy convergence; neither full-resolution display parity nor sensor recovery"}


def run(args):
    validate_ev(args.scene_ev)
    validate_ev(args.view_ev)
    output = research_storage.validate_output(REPO, args.output)
    if args.raw:
        cases = {"single": (args.raw, {"centre": [.25, .2, .75, .8]})}
    else:
        cases = {name: (args.raw_root / filename, regions) for name, (filename, regions) in CORPUS.items()}
    for raw, regions in cases.values():
        if not raw.is_file():
            raise ValueError(f"Missing read-only RAW source: {raw}")
        validate_regions(regions)
    if not args.adapter.is_file():
        raise ValueError("Build the offline input adapter first")
    view = AcesView()
    output.mkdir()
    report = {"schema": SCHEMA, "status": "running", "corpus": args.corpus,
              "decision": "offline_reference_only_no_app_promotion", "cases": {},
              "production_changed": False, "timings_are_acceptance_gate": False}
    reference_levels = np.array([0, .18, 1, 4])
    anchors = np.repeat(reference_levels[None, :, None], 3, axis=2)
    report["reference_neutral_anchors"] = {
        "linear_equal_RGB_levels": reference_levels.tolist(),
        "aces_encoded_RGB": view.render(anchors)[0].tolist(),
        "scope": "pinned display reference, not measured camera middle-gray placement"}
    save_json(output / "report.json", report)
    try:
        for name, (raw, regions) in cases.items():
            result = evaluate_case(raw, output / name, regions, args, view)
            report["cases"][name] = {"report": f"{name}/report.json", "status": result["status"]}
            if name != "night":
                prune_inputs(output / name / "input", output)
            save_json(output / "report.json", report)
        if args.corpus:
            high_args = argparse.Namespace(**vars(args))
            high_args.long_edge = 2048
            raw, regions = cases["night"]
            evaluate_case(raw, output / "night_2048", regions, high_args, view)
            report["cases"]["night_2048"] = {"report": "night_2048/report.json", "status": "complete"}
            report["resolution_convergence"] = compare_resolutions(output / "night", output / "night_2048", args, view)
            # Persist all convergence metrics BEFORE removing reproducible proxy inputs.
            save_json(output / "report.json", report)
            prune_inputs(output / "night/input", output)
            prune_inputs(output / "night_2048/input", output)
        report["status"] = "complete"
        report["review_status"] = "consult_separate_visual_findings_not_numerical_pass_alone"
        save_json(output / "report.json", report)
    except Exception as error:
        report.update(status="failed", error=str(error), decision="hold_failed_evaluation")
        save_json(output / "report.json", report)
        raise


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--raw", type=Path)
    source.add_argument("--corpus", choices=("baseline_smoke_v1",))
    parser.add_argument("--raw-root", type=Path, default=Path("E:/new_raws"))
    parser.add_argument("--adapter", type=Path, default=ADAPTER)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--scene-ev", type=float, default=0.)
    parser.add_argument("--view-ev", type=float, default=0.)
    parser.add_argument("--long-edge", type=int, choices=(1024, 1536), default=1536)
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(name)s:%(levelname)s:%(message)s")
    try:
        run(args)
    except Exception:
        LOG.exception("evaluation failed")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
