"""Run the offline grain-structure assay with a deadline and independent checks.

Requires Pillow only for reading lossless image headers and producing review sheets.
This does not replace the fixed parity, timing or memory qualification runners.
"""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import subprocess
import time

from PIL import Image, ImageDraw


PROBES = ("base", "strength_015", "strength_060", "size_048", "size_150",
          "roughness_000", "roughness_100", "authored_default")
SEEDS = (918273, 184275, 722119)
REGIONS = ("forehead", "background", "cheek")
METRICS = ("mean", "stddev", "correlation_lag_1", "correlation_lag_2",
           "correlation_lag_4", "correlation_lag_8", "correlation_lag_16",
           "blur_sigma_4_variance_ratio", "blur_sigma_8_variance_ratio")


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def check_metrics(values):
    for key in METRICS:
        value = values[key]
        if type(value) not in (int, float) or not math.isfinite(value):
            raise ValueError(f"nonfinite or missing metric: {key}")
    if values["stddev"] < 0 or any(values[k] < 0 for k in METRICS if "variance_ratio" in k):
        raise ValueError("negative deviation or variance ratio")
    if any(abs(values[k]) > 1.00001 for k in METRICS if k.startswith("correlation")):
        raise ValueError("invalid correlation")


def validate_report(report, exports_only=False):
    if report["schema"] != "dfee.grain-structure.v1" or report["status"] != "complete":
        raise ValueError("native report is not complete")
    if report["input_kind"] not in ("raw", "developed_raw") or report["scene_analysis_version"] != 2:
        raise ValueError("wrong input/pipeline analysis boundary")
    if len(report["exports"]) != 4 or {r["name"] for r in report["exports"]} != {
            "off", "default", "size_100", "size_150"}:
        raise ValueError("incomplete RAW exports")
    if report.get("exports_only", False) != exports_only:
        raise ValueError("requested diagnostic scope changed")
    for row in report["exports"] + report["probes"]:
        seconds = row["seconds"]
        if type(seconds) not in (int, float) or not math.isfinite(seconds) or seconds < 0:
            raise ValueError("invalid elapsed time")
    if exports_only:
        if report["probes"]:
            raise ValueError("unexpected probes in export-only run")
        return
    expected = {(seed, name) for seed in SEEDS for name in PROBES}
    actual = {(r["seed"], r["name"]) for r in report["probes"]}
    if len(report["probes"]) != len(expected) or actual != expected:
        raise ValueError("incomplete or duplicated seed/probe matrix")
    for row in report["probes"]:
        check_metrics(row)
        check_metrics(row["flat_linear_luma_residual"])
        if row["field_storage_bytes"] != 86163456:
            raise ValueError("unexpected field-plane capacity")
    for seed in SEEDS:
        rows = {r["name"]: r for r in report["probes"] if r["seed"] == seed}
        for name in ("strength_015", "strength_060"):
            if any(rows[name][key] != rows["base"][key] for key in METRICS):
                raise ValueError("strength-only change altered field statistics")


def validate_images(output, exports_only=False):
    paths = []
    geometry = None
    for name in ("off", "default", "size_100", "size_150"):
        path = output / f"raw_{name}.tif"
        with Image.open(path) as image:
            if geometry is None:
                geometry = image.size
            expected = geometry if exports_only else (4320, 6480)
            if image.size != expected or tuple(image.tag_v2[258]) != (16, 16, 16):
                raise ValueError(f"wrong TIFF geometry/precision: {path}")
        paths.append(path)
    previews = []
    for name in ("off", "default", "size_100", "size_150"):
        path = output / f"preview_{name}.jpg"
        if exports_only or path.exists():
            with Image.open(path) as image:
                if image.format != "JPEG" or max(image.size) != 1024:
                    raise ValueError(f"unexpected preview format/geometry: {path}")
            previews.append(path)
    if exports_only:
        return {path.name: digest(path) for path in paths + previews}
    for region in REGIONS:
        paths.append(output / f"probe_off_{region}.png")
        paths.extend(output / f"probe_{name}_{region}.png" for name in PROBES)
    paths.extend(output / f"flat_{name}.png" for name in PROBES)
    for path in paths[4:]:
        with path.open("rb") as stream:
            header = stream.read(26)
        if header[:8] != b"\x89PNG\r\n\x1a\n" or header[24:26] != bytes((16, 2)):
            raise ValueError(f"expected 16-bit RGB PNG: {path}")
        with Image.open(path) as image:
            size = (512, 512) if path.name.startswith("flat_") else (600, 600)
            if image.size != size:
                raise ValueError(f"wrong crop geometry: {path}")
    return {path.name: digest(path) for path in paths + previews}


def review_sheets(output):
    review = output / "review"
    review.mkdir(exist_ok=False)
    for region in REGIONS:
        for group, names in {
            "size": ("off", "size_048", "base", "size_150"),
            "strength": ("off", "strength_015", "base", "strength_060"),
            "roughness": ("off", "roughness_000", "base", "roughness_100"),
        }.items():
            sheet = Image.new("RGB", (1200, 1260), (25, 25, 25))
            draw = ImageDraw.Draw(sheet)
            for index, name in enumerate(names):
                x, y = (index % 2) * 600, (index // 2) * 630
                filename = f"probe_off_{region}.png" if name == "off" else f"probe_{name}_{region}.png"
                with Image.open(output / filename) as image:
                    sheet.paste(image.convert("RGB"), (x, y + 30))
                draw.text((x + 8, y + 8), f"FIXED SEED 918273 | {name} | {region}", fill="white")
            sheet.save(review / f"{region}_{group}.png")


def run(binary, root, raw, output, timeout, exports_only=False):
    manifest_path = output.with_name(output.name + ".run.json")
    stdout_path = output.with_name(output.name + ".stdout.log")
    stderr_path = output.with_name(output.name + ".stderr.log")
    if any(path.exists() for path in (output, manifest_path, stdout_path, stderr_path)):
        raise ValueError("output and sibling logs/manifest must not already exist")
    if not binary.is_file() or not raw.is_file():
        raise ValueError("binary and RAW must exist")
    command = [str(binary), str(root), str(raw), str(output)]
    if exports_only:
        command.append("--exports-only")
    manifest = {"status": "running", "command": command, "timeout_seconds": timeout,
                "binary_sha256": digest(binary), "raw_sha256": digest(raw),
                "native_threads": os.environ.get("DFEE_NATIVE_THREADS", "default"),
                "sources": {name: digest(root / name) for name in (
                    "cpp_engine/tools/dfee_grain_structure_assay.cpp",
                    "cpp_engine/tools/grain_structure.py", "profiles/stocks/portra_800.yaml",
                    "cpp_engine/src/raw_decode.cpp", "cpp_engine/include/dfee/raw_decode.hpp",
                    "cpp_engine/src/session.cpp", "cpp_engine/include/dfee/session.hpp",
                    "cpp_engine/src/renderer.cpp", "cpp_engine/include/dfee/renderer.hpp",
                    "cpp_engine/experiments/grain_field_candidate.inc",
                    "cpp_engine/experiments/grain_structure_candidate.inc", "cpp_engine/CMakeLists.txt")}}
    start = time.monotonic()
    with manifest_path.open("x", encoding="utf-8") as stream:
        stream.write(json.dumps(manifest, indent=2) + "\n")
    try:
        with stdout_path.open("xb") as stdout, stderr_path.open("xb") as stderr:
            completed = subprocess.run(command, stdout=stdout, stderr=stderr, timeout=timeout, check=False)
        manifest["native_exit_code"] = completed.returncode
        if completed.returncode:
            raise ValueError(f"native assay failed: exit {completed.returncode}; see {stderr_path}")
        report = json.loads((output / "report.json").read_text(encoding="utf-8"))
        validate_report(report, exports_only)
        manifest["images"] = validate_images(output, exports_only)
        manifest["report_sha256"] = digest(output / "report.json")
        if not exports_only:
            review_sheets(output)
        manifest["status"] = "complete"
    except (OSError, ValueError, KeyError, TypeError, subprocess.TimeoutExpired) as error:
        manifest["status"] = "failed"
        manifest["error"] = str(error)
        raise
    finally:
        manifest["seconds"] = time.monotonic() - start
        manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    return manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument("--raw", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--timeout-seconds", type=int, default=900)
    parser.add_argument("--exports-only", action="store_true", help="RAW exports/previews without portrait-specific ROIs")
    args = parser.parse_args()
    if not 1 <= args.timeout_seconds <= 86400:
        parser.error("timeout must be 1..86400 seconds")
    result = run(args.binary.resolve(), args.root.resolve(), args.raw.resolve(),
                 args.output.resolve(), args.timeout_seconds, args.exports_only)
    print(json.dumps({key: result[key] for key in ("status", "native_exit_code", "seconds")}))


if __name__ == "__main__":
    main()
