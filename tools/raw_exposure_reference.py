"""Reports-only exposure/reliability audit; use the guarded research runner."""

import argparse
import hashlib
import json
import logging
import math
from pathlib import Path
import subprocess
import sys
import time

import numpy as np

REPO = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(REPO))
from tools import research_storage
from tools.halation_reference import save_json
from tools.raw_baseline_reference import ADAPTER, CORPUS, matrix3

LOG = logging.getLogger("raw-exposure-reference")
SCHEMA = "dfee.raw-exposure-reference.v1"


def finite_vector(value, size, name, positive=False):
    result = np.asarray(value, dtype=float)
    if result.shape != (size,) or not np.isfinite(result).all() or (positive and (result <= 0).any()):
        raise ValueError(f"Invalid {name}")
    return result


def summarize(metadata):
    if metadata.get("schema") != "dfee.raw-exposure-input.v1" or metadata.get("status") != "complete":
        raise ValueError("Incomplete or unsupported exposure input")
    if not metadata.get("reports_only") or metadata.get("image_artifacts_written") is not False:
        raise ValueError("Expected reports-only adapter")
    for key in ("full_width", "full_height"):
        if type(metadata[key]) is not int or metadata[key] <= 0:
            raise ValueError("Invalid full-resolution geometry")
    context = metadata["technical_context"]
    decode = context["decode"]
    audit = decode["normalization_audit"]
    if audit.get("schema") != "dfee.raw-normalization-observation.v1":
        raise ValueError("Missing normalization observation")
    if not decode["libraw_version"].startswith("0.22.1-"):
        raise ValueError("Re-audit scaling formula for this LibRaw version")
    settings = decode["settings"]
    expected = {"no_auto_bright": 1, "no_auto_scale": 0, "highlight": 0,
                "output_color": 0, "use_camera_wb": 0, "use_auto_wb": 0, "half_size": False}
    if any(settings.get(key) != value for key, value in expected.items()):
        raise ValueError("Unqualified decode settings")
    if (settings["gamma"] != [1, 1] or settings["user_multipliers"] != [1, 1, 1, 1]
            or settings["adjust_maximum_thr"] != .75):
        raise ValueError("Expected unity camera decode")
    if context["baseline_exposure_applied"] or context["explicit_exposure_ev"] != 0:
        raise ValueError("Expected technical zero-EV input without baseline compensation")
    stages = audit["stages"]
    for name in ("after_unpack", "before_scale_colors", "after_scale_colors", "after_process"):
        level = stages[name]
        for key in ("black", "maximum", "data_maximum"):
            if type(level[key]) is not int or level[key] < 0:
                raise ValueError("Invalid decoder level")
        # An unused fourth camera multiplier can be zero before scale_colors initializes it.
        finite_vector(level["pre_mul"], 4, "decoder multipliers")
        finite_vector(level["cblack_prefix"], 6, "black-level prefix")
    before, after = stages["before_scale_colors"], stages["after_scale_colors"]
    denominator = before["maximum"] - before["black"]
    if denominator <= 0 or after["maximum"] != denominator:
        raise ValueError("Observed scale denominator does not match pinned implementation")
    for key in ("maximum", "black", "pre_mul"):
        if stages["after_process"][key] != after[key]:
            raise ValueError("Post-scale levels changed; normalization requires another audit")
    # Derived from observed post-normalization multipliers, not a guessed exposure correction.
    normalized_gains = finite_vector(after["pre_mul"], 4, "effective multipliers", positive=True) / denominator
    matrix = matrix3(metadata["camera_to_prophoto_d50"])
    finite_vector(metadata["full_camera_mean_rgb"], 3, "camera means")
    white = finite_vector(context["camera_white_applied"], 3, "camera white", positive=True)
    counts = finite_vector(decode["decoded_maximum_codes"], 3, "processing ceiling counts")
    if ((counts < 0).any() or (counts != np.floor(counts)).any()
            or (counts > metadata["full_width"] * metadata["full_height"]).any()):
        raise ValueError("Invalid processing ceiling counts")
    baseline_ev = audit["dng_baseline_exposure_ev"]
    if audit["dng_baseline_exposure_present"]:
        if not isinstance(baseline_ev, (int, float)) or not math.isfinite(baseline_ev):
            raise ValueError("Invalid DNG baseline exposure")
    elif baseline_ev is not None:
        raise ValueError("Absent DNG baseline must be null, not a guessed value")
    capture = audit["capture"]
    capture_valid = all(isinstance(capture[key], (float, int)) and math.isfinite(capture[key])
                        and capture[key] > 0 for key in ("iso", "shutter_seconds", "aperture_fnumber"))
    warnings = ["Absolute scene exposure and camera middle-gray placement are not calibrated.",
                "Integer decode clips/quantizes before the signed technical matrix.",
                "White-level metadata and output-ceiling counts do not prove sensor saturation."]
    if settings["adjust_maximum_thr"] > 0:
        warnings.append("Frame-dependent maximum adjustment is enabled, even with automatic brightness off.")
    if counts.any():
        warnings.append("Some processed camera channels reach the integer ceiling; missing amplitude is unknown.")
    if audit["is_sraw"] or audit["filters"] == 0:
        warnings.append("Non-mosaic/sRAW input: decoded RGB is not a direct CFA measurement.")
    if decode["source_wb_already_applied"]:
        warnings.append("Source white balance was already applied; unity requested WB does not undo prior losses.")
    if context.get("white_balance_fallback") or context.get("camera_white_clamped"):
        warnings.append("Technical white-balance fallback/clamping occurred; camera characterization needs review.")
    if not capture_valid:
        warnings.append("Missing or invalid capture exposure metadata; no EXIF exposure quantity calculated.")
    return {
        "camera": context["camera"], "capture": capture,
        "capture_metadata_valid": capture_valid,
        "capture_ev100_from_settings_only": math.log2(capture["aperture_fnumber"] ** 2
            / capture["shutter_seconds"] * 100 / capture["iso"]) if capture_valid else None,
        "capture_ev100_is_scene_luminance_or_film_exposure": False,
        "observed_levels": stages, "scale_denominator_code_units": denominator,
        "derived_code_to_camera_unit_gains": normalized_gains.tolist(),
        "derived_16bit_code_gains": (normalized_gains * 65535).tolist(),
        "camera_white_applied": white.tolist(),
        "equal_decoded_camera_one_maps_to_prophoto": (matrix @ np.ones(3)).tolist(),
        "equal_decoded_camera_one_is_a_measured_neutral": False,
        "processed_ceiling_counts_rgb": counts.astype(int).tolist(),
        "dng_baseline_exposure_present": audit["dng_baseline_exposure_present"],
        "dng_baseline_exposure_ev": audit["dng_baseline_exposure_ev"],
        "dng_baseline_exposure_applied": context["baseline_exposure_applied"],
        "relative_reference": "existing_decoder_units_at_explicit_scene_0EV_not_calibrated_middle_gray",
        "automatic_brightness_fitting": False, "highlight_reconstruction": False,
        "warnings": warnings,
    }


def compare_observation(control, observed):
    keys = ("source", "full_width", "full_height", "camera_float32_fnv1a64", "full_camera_mean_rgb",
            "camera_to_prophoto_d50", "technical_full_resolution")
    if any(control[key] != observed[key] for key in keys):
        raise ValueError("Observation changed camera pixels, geometry or technical transform")
    left, right = json.loads(json.dumps(control["technical_context"])), json.loads(json.dumps(observed["technical_context"]))
    if "normalization_audit" in left["decode"]:
        raise ValueError("Control unexpectedly installed observation")
    right["decode"].pop("normalization_audit")
    if left != right:
        raise ValueError("Observation changed existing technical context")
    return {"matching_full_camera_fnv1a64": observed["camera_float32_fnv1a64"],
            "matching_full_camera_means": True, "matching_technical_statistics_and_context": True,
            "scope": "paired full-buffer fingerprints and exact statistics; not a new sensor calibration"}


def run(args):
    output = research_storage.validate_output(REPO, args.output)
    cases = {"single": args.raw} if args.raw else {
        name: args.raw_root / filename for name, (filename, _) in CORPUS.items()}
    if not args.adapter.is_file() or any(not raw.is_file() for raw in cases.values()):
        raise ValueError("Missing active adapter or read-only RAW source")
    output.mkdir()
    report = {"schema": SCHEMA, "status": "running", "cases": {},
              "production_changed": False, "decision": "hold_calibrated_exposure_and_film_promotion",
              "adapter_sha256": hashlib.sha256(args.adapter.read_bytes()).hexdigest(),
              "commands": [], "images_produced": False}
    save_json(output / "report.json", report)
    try:
        for name, raw in cases.items():
            started = time.perf_counter()
            before = (raw.stat().st_size, raw.stat().st_mtime_ns)
            results = []
            for mode in ("control", "observed"):
                destination = output / f"{name}_{mode}"
                command = [str(args.adapter.resolve()), str(raw.resolve()), str(destination), "256", "--reports-only"]
                if mode == "observed":
                    command.append("--audit-levels")
                report["commands"].append(command)
                save_json(output / "report.json", report)
                LOG.info("%s: %s full-resolution decode", name, mode)
                with (output / f"{name}_{mode}.log").open("w", encoding="utf-8") as log:
                    subprocess.run(command, check=True, stdout=log, stderr=subprocess.STDOUT, cwd=REPO)
                results.append(json.loads((destination / "input.json").read_text(encoding="utf-8")))
            if before != (raw.stat().st_size, raw.stat().st_mtime_ns):
                raise ValueError("Read-only source metadata changed during audit")
            report["cases"][name] = {
                "status": "complete", "summary": summarize(results[1]),
                "observation_invariance": compare_observation(*results),
                "source": str(raw.resolve()), "source_bytes": before[0], "source_mtime_ns": before[1],
                "input_reports": [f"{name}_{mode}/input.json" for mode in ("control", "observed")],
                "elapsed_seconds": time.perf_counter() - started}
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
    parser.add_argument("--adapter", type=Path, default=ADAPTER)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(name)s:%(levelname)s:%(message)s")
    try:
        run(args)
    except Exception:
        LOG.exception("exposure audit failed")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
