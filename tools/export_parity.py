"""Compare a reduced-render export with a full-render export of the same photo and size.

Reports mean CIEDE2000 (scikit-image, CIELAB D65) over the whole frame and the grain RMS
ratio on the flattest crop of the full-render export. Used by the export settings parity
check (docs/film-look-development/export-measurements.md).

    python tools/export_parity.py FULL.png REDUCED.png [--json OUT.json]
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path

import cv2
import numpy as np
from skimage.color import deltaE_ciede2000, rgb2lab

CROP = 128  # flat-crop size in output pixels


def read_rgb(path: Path) -> np.ndarray:
    """sRGB-encoded float RGB in [0, 1] from an 8- or 16-bit file."""
    image = cv2.imread(str(path), cv2.IMREAD_UNCHANGED)
    if image is None:
        raise SystemExit(f"cannot read {path}")
    scale = 65535.0 if image.dtype == np.uint16 else 255.0
    return cv2.cvtColor(image, cv2.COLOR_BGR2RGB).astype(np.float64) / scale


def luminance(rgb: np.ndarray) -> np.ndarray:
    return 0.2126 * rgb[..., 0] + 0.7152 * rgb[..., 1] + 0.0722 * rgb[..., 2]


def high_pass(lum: np.ndarray) -> np.ndarray:
    return lum - cv2.GaussianBlur(lum, (0, 0), 2.0)


def flattest_crop(lum: np.ndarray) -> tuple[int, int]:
    """Top-left of the CROP x CROP block with the least low-frequency structure (where grain
    dominates), avoiding clipped black and white."""
    smooth = cv2.GaussianBlur(lum, (0, 0), 6.0)
    gx = cv2.Sobel(smooth, cv2.CV_64F, 1, 0)
    gy = cv2.Sobel(smooth, cv2.CV_64F, 0, 1)
    structure = np.hypot(gx, gy)
    best, best_score = (0, 0), float("inf")
    height, width = lum.shape
    for y in range(0, height - CROP, CROP // 2):
        for x in range(0, width - CROP, CROP // 2):
            block = smooth[y : y + CROP, x : x + CROP]
            mean = float(block.mean())
            if mean < 0.15 or mean > 0.85:
                continue
            score = float(structure[y : y + CROP, x : x + CROP].mean())
            if score < best_score:
                best, best_score = (y, x), score
    return best


def compare(full_path: Path, reduced_path: Path) -> dict:
    full = read_rgb(full_path)
    reduced = read_rgb(reduced_path)
    if full.shape != reduced.shape:
        raise SystemExit(f"size differs: {full.shape} vs {reduced.shape}")
    delta = deltaE_ciede2000(rgb2lab(full), rgb2lab(reduced))
    full_lum, reduced_lum = luminance(full), luminance(reduced)
    y, x = flattest_crop(full_lum)
    window = (slice(y, y + CROP), slice(x, x + CROP))
    full_rms = float(np.sqrt(np.mean(high_pass(full_lum)[window] ** 2)))
    reduced_rms = float(np.sqrt(np.mean(high_pass(reduced_lum)[window] ** 2)))
    return {
        "full": str(full_path),
        "reduced": str(reduced_path),
        "size": [int(full.shape[1]), int(full.shape[0])],
        "mean_delta_e00": float(delta.mean()),
        "p99_delta_e00": float(np.percentile(delta, 99)),
        "flat_crop_xy": [int(x), int(y)],
        "grain_rms_full": full_rms,
        "grain_rms_reduced": reduced_rms,
        "grain_rms_ratio": reduced_rms / full_rms if full_rms > 0 else float("nan"),
    }


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("full", type=Path)
    parser.add_argument("reduced", type=Path)
    parser.add_argument("--json", type=Path)
    args = parser.parse_args()
    result = compare(args.full, args.reduced)
    text = json.dumps(result, indent=2)
    print(text)
    if args.json:
        args.json.write_text(text)


if __name__ == "__main__":
    main()
