"""Inspect native emitter diagnostics without changing the renderer or its images."""

import argparse
import json
import logging
from pathlib import Path

import cv2
import numpy as np


LOG = logging.getLogger("halation-maps")
MAP_SCALES = {
    "luminance": 2.0,
    "energy": 2.0,
    "before_gate": 6.0,
    "background": 6.0,
    "gate": 1.0,
    "after_gate": 6.0,
}


def read_image(path):
    image = cv2.imread(str(path), cv2.IMREAD_UNCHANGED)
    if image is None or not np.isfinite(image).all():
        raise ValueError(f"Invalid image: {path}")
    return image


def save_image(path, image):
    if not cv2.imwrite(str(path), image):
        raise OSError(f"Cannot write image: {path}")


def region_slice(bounds, shape):
    x0, y0, x1, y1 = bounds
    if not (0 <= x0 < x1 <= 1 and 0 <= y0 < y1 <= 1):
        raise ValueError(f"Invalid normalized region: {bounds}")
    height, width = shape[:2]
    return np.s_[int(y0 * height):max(int(y0 * height) + 1, int(y1 * height)),
                 int(x0 * width):max(int(x0 * width) + 1, int(x1 * width))]


def inspect(directory, output, regions, reference=None):
    output.mkdir()  # Refuse existing evidence directories.
    report = {"schema": "dfee.halation-map-inspection.v1", "status": "running",
              "source_directory": str(directory.resolve()), "regions": regions, "cases": {}}
    if reference:
        report["reference_directory"] = str(reference.resolve())
    report_path = output / "report.json"

    def save_report():
        report_path.write_text(json.dumps(report, indent=2, allow_nan=False) + "\n", encoding="utf-8")

    save_report()
    try:
        manifest = json.loads((directory / "report.json").read_text(encoding="utf-8"))
        if Path(manifest["raw"]).name != regions["source_filename"]:
            raise ValueError("Region specification belongs to a different source photo")
        if reference:
            exact = {}
            for name in sorted(directory.glob("*.png")):
                old = read_image(reference / name.name)
                new = read_image(name)
                exact[name.name] = old.shape == new.shape and np.array_equal(old, new)
            report["instrumentation_pixel_parity"] = exact
            if not exact or not all(exact.values()):
                raise ValueError("Diagnostic instrumentation changed render pixels")
        off = read_image(directory / "halation_zero.png")
        if off.ndim != 3 or off.shape[2] != 3 or off.dtype != np.uint8:
            raise ValueError("On/off renders must be three-channel RGB8 images")
        off = off.astype(np.float32)
        for name in ("stock_default", "red_extreme"):
            map_dir = directory / f"{name}_maps"
            maps = {key: read_image(map_dir / f"{key}.tif") for key in MAP_SCALES}
            maps["channel_balance"] = read_image(map_dir / "channel_balance.tif")
            shapes = {array.shape for array in maps.values()}
            if len(shapes) != 1 or len(next(iter(shapes))) != 2:
                raise ValueError("Emitter map dimensions do not agree")
            if any(array.dtype != np.float32 for array in maps.values()):
                raise ValueError("Emitter maps must be scalar float32 TIFFs")
            current = read_image(directory / f"{name}.png")
            if current.shape != off.shape or current.dtype != np.uint8:
                raise ValueError("On/off render dimensions or RGB8 type do not agree")
            delta = current.astype(np.float32) - off
            save_image(output / f"{name}_red_difference_x4.png",
                       np.clip(np.maximum(delta[:, :, 2], 0) * 4, 0, 255).astype(np.uint8))
            panels = []
            for key, ceiling in MAP_SCALES.items():
                gray = np.rint(np.clip(maps[key] / ceiling, 0, 1) * 255).astype(np.uint8)
                colored = cv2.applyColorMap(gray, cv2.COLORMAP_INFERNO)
                save_image(output / f"{name}_{key}.png", colored)
                panel = cv2.resize(colored, (512, 342), interpolation=cv2.INTER_AREA)
                panel = cv2.copyMakeBorder(panel, 30, 0, 0, 0, cv2.BORDER_CONSTANT)
                cv2.putText(panel, f"{key}: 0..{ceiling:g}", (10, 21),
                            cv2.FONT_HERSHEY_SIMPLEX, .5, (230, 230, 230), 1, cv2.LINE_AA)
                panels.append(panel)
            save_image(output / f"{name}_maps.png",
                       np.vstack((np.hstack(panels[:3]), np.hstack(panels[3:]))))
            observations = {}
            for label, bounds in regions["regions"].items():
                selection = region_slice(bounds, maps["before_gate"].shape)
                before = maps["before_gate"][selection]
                after = maps["after_gate"][selection]
                active = before > 0
                total = float(before.sum(dtype=np.float64))
                image_region = region_slice(bounds, delta.shape)
                observations[label] = {
                    "bounds_normalized": bounds,
                    "source_energy_max": float(maps["energy"][selection].max()),
                    "luminance_max": float(maps["luminance"][selection].max()),
                    "source_before_sum": total,
                    "source_after_sum": float(after.sum(dtype=np.float64)),
                    "retained_fraction": float(after.sum(dtype=np.float64) / total) if total else None,
                    "active_pixels": int(active.sum()),
                    "rejected_active_pixels": int((active & (maps["gate"][selection] == 0)).sum()),
                    "red_gain_mean_rgb8": float(np.maximum(delta[image_region][:, :, 2], 0).mean()),
                }
            report["cases"][name] = observations
            save_report()
            LOG.info("Inspected %s", name)
        report["status"] = "complete"
        save_report()
    except Exception as error:
        report["status"] = "failed"
        report["error"] = str(error)
        save_report()
        raise


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--regions", required=True, type=Path)
    parser.add_argument("--reference", type=Path)
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(levelname)s %(message)s")
    inspect(args.directory, args.output,
            json.loads(args.regions.read_text(encoding="utf-8")), args.reference)


if __name__ == "__main__":
    main()
