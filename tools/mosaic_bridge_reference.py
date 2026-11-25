"""Qualify full-mosaic transport precision, without highlight reconstruction."""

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
from tools import raw_baseline_reference as baseline
from tools import research_storage
from tools.clipped_highlight_reference import digest, load_crop
from tools.halation_reference import save_json
from tools.raw_highlight_method_evaluation import comparison

EXE = REPO / "cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_mosaic_bridge_reference.exe"
LOG = logging.getLogger("mosaic-bridge")


def validate(metadata):
    if (metadata.get("schema") != "dfee.mosaic-bridge-audit.v1" or metadata.get("status") != "complete"
            or metadata.get("reconstruction_applied") is not False or metadata.get("app_changed") is not False
            or len(metadata.get("cases", [])) != 2):
        raise ValueError("Unexpected mosaic bridge contract")
    common = None
    for case, scale in zip(metadata["cases"], (4096, 16384)):
        context = case["decode_context"]
        bridge = context["mosaic_reference"]
        if (case["scale"] != scale or bridge["codes_per_balanced_unit"] != scale
                or bridge["schema"] != "dfee.raw-mosaic-bridge.v1"
                or not bridge["source_unchanged"] or not bridge["output_lut_identity"]
                or not bridge["returned_camera_wb_undone"] or bridge["changed_estimated_sites"] != 0
                or bridge["ceiling_is_verified_sensor_saturation"]
                or bridge["estimate_is_measured_exposure"]
                or bridge["output_integer_ceiling_rgb"] != [0, 0, 0]
                or not np.isfinite(bridge["maximum_packing_error_balanced"])
                or not 0 <= bridge["maximum_packing_error_balanced"] <= .5 / scale + 1e-12
                or context["settings"]["no_auto_scale"] != 1
                or context["settings"]["highlight"] != 1):
            raise ValueError("Unqualified mosaic precision result")
        factual = {key: bridge[key] for key in (
            "width", "height", "filters", "cfa_tile_rgb", "raw_margins", "raw_extent", "cropbox",
            "output_flip", "normalization_denominator", "corrected_channel_maxima", "wb_gains")}
        if common is not None and common != factual:
            raise ValueError("Matched controls have different geometry/levels/WB")
        common = factual


def evaluate(raw, output, view):
    output.mkdir()
    started = time.perf_counter()
    source_hash = digest(raw)
    native = output / "native"
    command = [str(EXE), str(raw.resolve()), str(native), "--dump-evidence"]
    subprocess.run(command, cwd=REPO, check=True)
    metadata = json.loads((native / "report.json").read_text())
    validate(metadata)
    retention, comparisons = [], []
    for role in ("overview", "worst_precision", "bright_control"):
        names = [f"{scale}_{role}.pfm" for scale in ("q4096", "q16384")]
        fields = [load_crop(native, name) for name in names]
        comparisons.append(baseline.write_png(output / f"{role}.png", comparison(
            fields, view, ("Identity Q4096", "Identity Q16384"))))
        for name in names:
            path = native / name
            retention.append({"file": f"native/{name}", "bytes": path.stat().st_size,
                              "sha256": digest(path), "pruned": False})
    if source_hash != digest(raw):
        raise ValueError("Source photo changed")
    report = {"schema": "dfee.mosaic-bridge-review.v1", "status": "complete", "native": metadata,
              "source_sha256": source_hash, "profile_sha256": digest(Path(metadata["profile_path"])),
              "native_executable_sha256": digest(EXE), "runner_sha256": digest(Path(__file__)),
              "command": command, "view": view.provenance, "comparisons": comparisons,
              "retention": retention, "review_status": "requires_manual_review",
              "elapsed_seconds": time.perf_counter() - started,
              "limits": ["No reconstruction applied; not a purple-highlight correction",
                         "Scale can change nonlinear demosaicing decisions; output differences are measured",
                         "As-shot neutral used for this bridge test, not a replacement DCP/WB model",
                         "RGGB only; X-Trans/sRAW intentionally unsupported"], "app_changed": False}
    save_json(output / "report.json", report)
    for item in retention:
        path = output / item["file"]
        if path.parent != native or research_storage.is_link(path) or digest(path) != item["sha256"]:
            raise ValueError("Unsafe or changed proxy path")
    for item in retention:
        (output / item["file"]).unlink()
        item["pruned"] = True
    save_json(output / "report.json", report)
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--raw", type=Path, nargs="+", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    output = research_storage.validate_output(REPO, args.output)
    if not EXE.is_file() or any(not raw.is_file() for raw in args.raw):
        raise ValueError("Missing executable or RAW")
    view = baseline.AcesView()
    output.mkdir()
    report = {"schema": "dfee.mosaic-bridge-session.v1", "status": "running", "cases": []}
    try:
        subprocess.run([str(EXE), "--self-test", str(output / "synthetic")], check=True, cwd=REPO)
        for index, raw in enumerate(args.raw, 1):
            LOG.info("Identity transport: %s", raw.name)
            name = f"case_{index:02d}"
            evaluate(raw, output / name, view)
            report["cases"].append({"source": str(raw.resolve()), "report": f"{name}/report.json"})
            save_json(output / "report.json", report)
        report["status"] = "complete"
    except Exception as error:
        report.update(status="failed", error=str(error))
        raise
    finally:
        save_json(output / "report.json", report)


if __name__ == "__main__":
    logging.basicConfig(level=logging.INFO, format="%(name)s: %(message)s")
    main()
