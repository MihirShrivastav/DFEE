"""Measure FilmLab's developed-sRGB stock response on a synthetic patch chart."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import math
import re
import subprocess
from pathlib import Path

import cv2
import numpy as np


ROOT = Path(__file__).resolve().parents[1]
ASSAY = ROOT / "cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_grain_structure_assay.exe"
HUES = range(0, 360, 30)
CHROMAS = (0.02, 0.05, 0.08)
EXPOSURES = (-4, -2, 0, 1, 2)
CELL = 36
COLS = 12


def srgb_encode(x: np.ndarray) -> np.ndarray:
    return np.where(x <= 0.0031308, 12.92 * x, 1.055 * np.power(np.maximum(x, 0), 1 / 2.4) - 0.055)


def srgb_decode(x: np.ndarray) -> np.ndarray:
    return np.where(x <= 0.04045, x / 12.92, np.power((x + 0.055) / 1.055, 2.4))


# Published Oklab matrices, https://bottosson.github.io/posts/oklab/.
def linear_to_oklab(rgb: np.ndarray) -> np.ndarray:
    m1 = np.array([[0.4122214708, 0.5363325363, 0.0514459929],
                   [0.2119034982, 0.6806995451, 0.1073969566],
                   [0.0883024619, 0.2817188376, 0.6299787005]])
    m2 = np.array([[0.2104542553, 0.7936177850, -0.0040720468],
                   [1.9779984951, -2.4285922050, 0.4505937099],
                   [0.0259040371, 0.7827717662, -0.8086757660]])
    return np.cbrt(rgb @ m1.T) @ m2.T


def oklab_to_linear(lab: np.ndarray) -> np.ndarray:
    l, a, b = lab
    lms = np.array([l + 0.3963377774 * a + 0.2158037573 * b,
                    l - 0.1055613458 * a - 0.0638541728 * b,
                    l - 0.0894841775 * a - 1.2914855480 * b]) ** 3
    return np.array([[4.0767416621, -3.3077115913, 0.2309699292],
                     [-1.2684380046, 2.6097574011, -0.3413193965],
                     [-0.0041960863, -0.7034186147, 1.7076147010]]) @ lms


def build_chart(reverse: bool = False) -> tuple[np.ndarray, list[dict]]:
    # Normalization to Y=0.18 makes chromatic patches comparable at each EV.
    weights = np.array([0.2126, 0.7152, 0.0722])
    patches = []
    for ev in EXPOSURES:
        patches.append({"ev": ev, "hue": None, "chroma": 0.0,
                        "linear": np.full(3, 0.18 * 2 ** ev)})
        for chroma in CHROMAS:
            for hue in HUES:
                radians = math.radians(hue)
                rgb = oklab_to_linear(np.array([0.18 ** (1 / 3), chroma * math.cos(radians), chroma * math.sin(radians)]))
                rgb = rgb * (0.18 / np.dot(weights, rgb)) * 2 ** ev
                patches.append({"ev": ev, "hue": hue, "chroma": chroma, "linear": rgb})
    if reverse:
        patches.reverse()
    rows = math.ceil(len(patches) / COLS)
    chart = np.zeros((rows * CELL, COLS * CELL, 3), dtype=np.uint16)
    for i, patch in enumerate(patches):
        rgb = patch.pop("linear")
        patch["valid"] = bool(np.isfinite(rgb).all() and np.all(rgb >= 0) and np.all(rgb <= 1))
        patch["input_linear_rgb"] = rgb.tolist()
        patch["row"], patch["col"] = divmod(i, COLS)
        if patch["valid"]:
            encoded = np.round(np.clip(srgb_encode(rgb), 0, 1) * 65535).astype(np.uint16)
            y, x = patch["row"] * CELL, patch["col"] * CELL
            chart[y:y + CELL, x:x + CELL] = encoded[::-1]
    return chart, patches


def measure(image: np.ndarray, patch: dict, chart_shape: tuple[int, ...]) -> dict:
    height, width = image.shape[:2]
    if (height, width) != chart_shape[:2]:
        raise RuntimeError(f"unexpected preview dimensions {width}x{height}, expected {chart_shape[1]}x{chart_shape[0]}")
    y, x = patch["row"] * CELL + CELL // 2, patch["col"] * CELL + CELL // 2
    rgb = image[y - 5:y + 5, x - 5:x + 5, ::-1].astype(np.float64).mean(axis=(0, 1)) / 255.0
    linear = srgb_decode(rgb)
    lab = linear_to_oklab(linear)
    chroma = float(np.hypot(lab[1], lab[2]))
    return {"rgb_encoded": rgb.tolist(), "luminance_linear": float(np.dot(linear, [0.2126, 0.7152, 0.0722])),
            "oklab": lab.tolist(), "chroma": chroma,
            "hue_degrees": float(math.degrees(math.atan2(lab[2], lab[1])) % 360) if chroma >= 0.01 else None,
            "channel_near_limit": bool(np.any((rgb <= 1 / 255) | (rgb >= 254 / 255)))}


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="New output directory, managed by research_storage.py")
    parser.add_argument("--reverse", action="store_true", help="Reverse patch order to check spatial/context stability")
    parser.add_argument("--stocks", nargs="+", default=["superia_400", "kodachrome_64"],
                        help="Stock IDs to compare against the no-film control")
    parser.add_argument("--profile-root", type=Path, default=ROOT,
                        help="Profile root for an isolated research candidate")
    parser.add_argument("--print-stock", default="none",
                        help="Print every film stock through this print stock (the no-film control is never printed)")
    parser.add_argument("--print-auto-off", action="store_true", help="Turn print auto timing off")
    args = parser.parse_args()
    if args.print_stock != "none" and not (
        re.fullmatch(r"[a-zA-Z0-9_-]+", args.print_stock) and
        (args.profile_root.resolve() / "profiles/print_stocks" / (args.print_stock + ".yaml")).is_file()
    ):
        parser.error("print stock must be an existing print profile ID")
    profile_root = args.profile_root.resolve()
    if len(set(args.stocks)) != len(args.stocks) or any(
        not re.fullmatch(r"[a-zA-Z0-9_-]+", stock) or
        not (profile_root / "profiles/stocks" / (stock + ".yaml")).is_file() for stock in args.stocks
    ):
        parser.error("stocks must be unique existing profile IDs")
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    chart, patches = build_chart(args.reverse)
    chart_path = output / "patches-srgb16.tif"
    if not cv2.imwrite(str(chart_path), chart):
        raise RuntimeError("could not write chart")
    images = {}
    for stock in ["none", *args.stocks]:
        destination = output / (stock + ".jpg")
        command = [str(ASSAY), "--character-probe-preview", str(profile_root), str(chart_path), str(destination), stock]
        if args.print_stock != "none":
            command += [args.print_stock, "noauto" if args.print_auto_off else "auto"]
        subprocess.run(command, cwd=ROOT, check=True)
        image = cv2.imread(str(destination), cv2.IMREAD_COLOR)
        if image is None:
            raise RuntimeError(f"missing final preview for {stock}")
        images[stock] = image
    results = []
    for patch in patches:
        if not patch["valid"]:
            results.append(patch)
            continue
        samples = {stock: measure(image, patch, chart.shape) for stock, image in images.items()}
        baseline = samples["none"]
        comparisons = {}
        for stock in args.stocks:
            value = samples[stock]
            hue = None if value["hue_degrees"] is None or baseline["hue_degrees"] is None else (
                (value["hue_degrees"] - baseline["hue_degrees"] + 180) % 360 - 180)
            comparisons[stock] = {"delta_lightness": value["oklab"][0] - baseline["oklab"][0],
                                  "delta_a": value["oklab"][1] - baseline["oklab"][1],
                                  "delta_b": value["oklab"][2] - baseline["oklab"][2],
                                  "delta_hue_degrees": hue,
                                  "chroma_ratio": value["chroma"] / baseline["chroma"] if baseline["chroma"] >= 0.01 else None}
        results.append({**patch, "outputs": samples, "relative_to_none": comparisons})
    profile_hashes = {stock: hashlib.sha256((profile_root / "profiles/stocks" / (stock + ".yaml")).read_bytes()).hexdigest()
                      for stock in args.stocks}
    revision = subprocess.run(["git", "rev-parse", "HEAD"], cwd=ROOT, check=True,
                              capture_output=True, text=True).stdout.strip()
    report = {"schema": "dfee.stock-character-probe.v1", "domain": "16-bit encoded sRGB TIFF, linear-light relative exposure; developed-input path",
              "warning": "JPEG stage previews are 8-bit. Chart context, clipping, quantization and common viewing stages influence results. Not a scene-referred RAW or film measurement.",
              "provenance": {"git_head": revision, "worktree": "may contain uncommitted changes",
                             "assay_sha256": hashlib.sha256(ASSAY.read_bytes()).hexdigest(),
                             "chart_sha256": hashlib.sha256(chart_path.read_bytes()).hexdigest()},
              "configuration": {"scene_analysis_version": 2, "pipeline": os.environ.get("DFEE_PROBE_PIPELINE", "filmic_v4"), "grain": "off", "halation": "off", "bloom": 0,
                                "adaptive": False, "exposure_placement": "as_shot", "film_exposure_ev": 0,
                                "rendered_input": 80, "patch_order": "reverse" if args.reverse else "forward",
                                "stocks": list(images), "profile_sha256": profile_hashes, "hue_epsilon": 0.01,
                                "print_stock": args.print_stock,
                                "print_auto_timing": None if args.print_stock == "none" else not args.print_auto_off},
              "patches": results}
    (output / "report.json").write_text(json.dumps(report, indent=2, allow_nan=False) + "\n", encoding="utf-8")
    print(f"Measured {sum(p['valid'] for p in patches)}/{len(patches)} valid chart patches: {output / 'report.json'}")


if __name__ == "__main__":
    main()
