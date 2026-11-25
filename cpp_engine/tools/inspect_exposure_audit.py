"""Verify exposure-audit evidence and draw fixed-scale lamp comparisons."""

import argparse
import json
import logging
from pathlib import Path

import cv2
import numpy as np


LOG = logging.getLogger("exposure-audit")


def read_proxy(directory, stage):
    bgr = cv2.imread(str(directory / stage["proxy"]), cv2.IMREAD_UNCHANGED)
    counts = cv2.imread(str(directory / stage["proxy_counts"]), cv2.IMREAD_UNCHANGED)
    if bgr is None or counts is None:
        raise ValueError("Missing proxy or occupancy map")
    if bgr.dtype != np.float32 or bgr.ndim != 3 or bgr.shape[2] != 3:
        raise ValueError("Proxy must be three-channel float32")
    if counts.dtype != np.float32 or counts.shape != bgr.shape[:2]:
        raise ValueError("Invalid occupancy map shape/type")
    if not np.isfinite(bgr).all() or not np.isfinite(counts).all() or (counts <= 0).any():
        raise ValueError("Nonfinite evidence or empty bins")
    if not np.equal(counts, np.floor(counts)).all():
        raise ValueError("Occupancies must be whole pixel counts")
    rgb = bgr[:, :, ::-1]
    if float(counts.sum(dtype=np.float64)) != stage["width"] * stage["height"]:
        raise ValueError("Proxy lost source-pixel coverage")
    sums = (rgb.astype(np.float64) * counts[:, :, None]).sum(axis=(0, 1))
    expected = [channel["sum"] for channel in stage["overall"]["rgb"]]
    if not np.allclose(sums, expected, rtol=1e-6, atol=1e-3):
        raise ValueError("Saved float proxy failed occupancy-weighted energy check")
    return rgb


def display_rgb(rgb, exposure_ev):
    light = np.clip(rgb * 2.0 ** exposure_ev, 0, 1)
    encoded = np.where(light <= .0031308, 12.92 * light,
                       1.055 * np.power(light, 1 / 2.4) - .055)
    return np.rint(encoded[:, :, ::-1] * 255).astype(np.uint8)


def inspect(directory, output):
    output.mkdir()
    result = {"schema": "dfee.exposure-inspection.v1", "status": "running",
              "source_directory": str(directory.resolve()), "verified_stages": []}

    def save():
        temporary = output / "report.json.tmp"
        temporary.write_text(json.dumps(result, indent=2, allow_nan=False) + "\n", encoding="utf-8")
        temporary.replace(output / "report.json")

    save()
    try:
        report = json.loads((directory / "report.json").read_text(encoding="utf-8"))
        if report["schema"] != "dfee.exposure-audit.v1" or report["status"] != "complete":
            raise ValueError("Native audit did not complete with the supported schema")
        if report.get("evidence_dumped") is False:
            raise ValueError("Reports-only run: float inspection requires an explicit --dump-evidence audit")
        for name, stage in report["stages"].items():
            read_proxy(directory, stage)
            result["verified_stages"].append(name)
        bounds = report["regions"]["regions"].get("lamp_surround", [0, 0, 1, 1])
        if not (0 <= bounds[0] < bounds[2] <= 1 and 0 <= bounds[1] < bounds[3] <= 1):
            raise ValueError("Invalid comparison bounds")
        columns = []
        for name in ("full_technical_srgb", "full_adobe_production", "full_legacy_production"):
            stage = report["stages"][name]
            rgb = read_proxy(directory, stage)
            h, w = rgb.shape[:2]
            crop = rgb[int(bounds[1] * h):max(int(bounds[3] * h), int(bounds[1] * h) + 1),
                       int(bounds[0] * w):max(int(bounds[2] * w), int(bounds[0] * w) + 1)]
            panels = []
            for ev in (0, -2):
                panel = display_rgb(crop, ev)
                panel = cv2.resize(panel, (360, 340), interpolation=cv2.INTER_NEAREST)
                panel = cv2.copyMakeBorder(panel, 48, 0, 0, 0, cv2.BORDER_CONSTANT, value=(24, 24, 24))
                cv2.putText(panel, name.replace("full_", ""), (10, 18),
                            cv2.FONT_HERSHEY_SIMPLEX, .48, (230, 230, 230), 1, cv2.LINE_AA)
                cv2.putText(panel, f"Fixed display exposure {ev:+d} EV", (10, 38),
                            cv2.FONT_HERSHEY_SIMPLEX, .45, (180, 180, 180), 1, cv2.LINE_AA)
                panels.append(panel)
            columns.append(np.vstack(panels))
        comparison_name = "lamp_comparison.png" if "lamp_surround" in report["regions"]["regions"] else "control_comparison.png"
        if not cv2.imwrite(str(output / comparison_name), np.hstack(columns)):
            raise OSError("Cannot write comparison")
        result["comparison_image"] = comparison_name
        result["status"] = "complete"
        result["comparison_note"] = "Not exposure-matched renders; fixed display exposure shows retained sample structure, not film quality."
        save()
        LOG.info("Verified %d float stages", len(result["verified_stages"]))
    except Exception as error:
        result["status"] = "failed"
        result["error"] = str(error)
        save()
        raise


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(levelname)s %(message)s")
    inspect(args.directory, args.output)


if __name__ == "__main__":
    main()
