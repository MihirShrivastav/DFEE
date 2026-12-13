"""Spot removal review: synthetic dust on real photos, healed by Auto spots.

For each subject the RAW is developed once with no film to a 16-bit sRGB TIFF at a
2400 px long edge (the "clean" frame). Synthetic sensor dust is multiplied onto it in
linear light: six soft attenuation discs (alpha 0.55-0.9, radius 0.4-1.2% of the long
edge) and one opaque blemish. Three inputs then go through the real engine on the TIFF
path, under each stock: dust, dust with Auto spots, and clean. Each writes a 1024 px
preview JPEG for the sheet and a 2048 px detail render for the measurements.

Per spot, on the detail renders:
- rms_healed: RMS (8-bit units, all channels) of healed - clean inside the dust disc.
- rms_dust: the same for the untreated dust, for scale.
- noise: RMS of the clean render's own high-pass (sigma 1.5 px) inside the disc, the
  texture and grain a heal has to reproduce.
- grain_ratio: high-pass variance of healed over clean inside the disc.
- floor: RMS of healed - clean away from every spot (render-to-render noise).

Usage: python tools/spot_removal_review.py OUTDIR
Run through tools/research_storage.py. Nothing here is a claim of accuracy.
"""
from __future__ import annotations

import json
import math
import os
import subprocess
import sys
from pathlib import Path

import cv2
import numpy as np

REPO = Path(__file__).resolve().parents[1]
BIN = REPO / "cpp_engine/out/build/windows-msvc-vcpkg/Release"
HARNESS = BIN / "dfee_bespoke_portra800.exe"
SUBJECTS = {"skyline_b": "E:/new_raws/6113122560.nef", "portrait_market": "E:/new_raws/5817471007.rw2"}
STOCKS = ["velvia_100", "portra_400"]
LONG_EDGE = 2400
DETAIL_EDGE = 2048
ENV = {"DFEE_PIPELINE": "filmic_v5", "DFEE_ANALYSIS": "2", "DFEE_SCAN_AUTO": "1"}


def run(args: list[str], extra: dict[str, str] | None = None) -> str:
    env = dict(os.environ, **ENV, **(extra or {}))
    out = subprocess.run([str(HARNESS), *args], cwd=BIN, env=env, capture_output=True, text=True)
    if out.returncode != 0:
        raise RuntimeError(f"harness failed {args}: {out.stdout} {out.stderr}")
    return out.stdout


def srgb_to_linear(v: np.ndarray) -> np.ndarray:
    return np.where(v <= 0.04045, v / 12.92, ((v + 0.055) / 1.055) ** 2.4)


def linear_to_srgb(v: np.ndarray) -> np.ndarray:
    v = np.clip(v, 0.0, 1.0)
    return np.where(v <= 0.0031308, v * 12.92, 1.055 * np.power(v, 1 / 2.4) - 0.055)


def make_dust(h: int, w: int, seed: int) -> list[dict]:
    """Six attenuation discs and one opaque blemish, kept off the frame edges."""
    rng = np.random.default_rng(seed)
    dust = []
    for i in range(7):
        opaque = i == 6
        dust.append({
            "x": float(rng.uniform(0.12, 0.88)), "y": float(rng.uniform(0.12, 0.88)),
            "r": 0.006 if opaque else float(rng.uniform(0.004, 0.012)),
            "alpha": 0.06 if opaque else float(rng.uniform(0.55, 0.9)),
            "kind": "blemish" if opaque else "dust",
        })
    return dust


def dust_alpha(h: int, w: int, dust: list[dict]) -> np.ndarray:
    """Transmission map: 1 outside, alpha in the core, a cosine edge over the outer 40%."""
    long_edge = max(h, w)
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    a = np.ones((h, w), np.float32)
    for d in dust:
        cx, cy, r = d["x"] * w - 0.5, d["y"] * h - 0.5, d["r"] * long_edge
        dist = np.sqrt((xx - cx) ** 2 + (yy - cy) ** 2) / r
        edge = np.clip((dist - 0.6) / 0.4, 0.0, 1.0)
        shade = 0.5 + 0.5 * np.cos(np.pi * edge)        # 1 in the core, 0 at the rim
        a *= 1.0 - (1.0 - d["alpha"]) * shade
    return a


def disc_mask(h: int, w: int, d: dict) -> np.ndarray:
    yy, xx = np.mgrid[0:h, 0:w]
    long_edge = max(h, w)
    return (xx - (d["x"] * w - 0.5)) ** 2 + (yy - (d["y"] * h - 0.5)) ** 2 <= (d["r"] * long_edge) ** 2


def highpass(img: np.ndarray) -> np.ndarray:
    return img - cv2.GaussianBlur(img, (0, 0), 1.5)


def crop4x(images: list[np.ndarray], d: dict) -> np.ndarray:
    h, w = images[0].shape[:2]
    half = max(12, int(round(d["r"] * max(h, w) * 2.2)))
    cx, cy = int(round(d["x"] * w)), int(round(d["y"] * h))
    x0, y0 = max(0, cx - half), max(0, cy - half)
    tiles = [cv2.resize(im[y0:cy + half, x0:cx + half], None, fx=4, fy=4, interpolation=cv2.INTER_NEAREST) for im in images]
    gap = np.full((tiles[0].shape[0], 8, 3), 24, np.uint8)
    return np.hstack([tiles[0], gap, tiles[1], gap, tiles[2]])


def main(out: Path) -> None:
    out.mkdir(parents=True, exist_ok=True)
    report: dict = {"long_edge": LONG_EDGE, "detail_edge": DETAIL_EDGE, "subjects": {}}
    for si, (subject, raw) in enumerate(SUBJECTS.items()):
        work = out / f"_work_{subject}"
        work.mkdir(exist_ok=True)
        developed = work / "developed.tif"
        run([raw, str(work / "unused.jpg"), "none", "as_shot"], {
            "DFEE_EXPORT_OUT": str(developed), "DFEE_EXPORT_FORMAT": "tiff16",
            "DFEE_EXPORT_LONG_EDGE": str(LONG_EDGE)})
        src = cv2.imread(str(developed), cv2.IMREAD_UNCHANGED)
        h, w = src.shape[:2]
        lin = srgb_to_linear(src.astype(np.float32) / 65535.0)
        dust = make_dust(h, w, 20261213 + si)
        dusted = lin * dust_alpha(h, w, dust)[..., None]
        clean_tif, dust_tif = work / "clean.tif", work / "dust.tif"
        cv2.imwrite(str(clean_tif), np.round(linear_to_srgb(lin) * 65535).astype(np.uint16))
        cv2.imwrite(str(dust_tif), np.round(linear_to_srgb(dusted) * 65535).astype(np.uint16))
        spots = work / "spots.txt"
        # Auto spots as a user would place them: on the speck, a little larger than it.
        spots.write_text("".join(f"{d['x']:.6f} {d['y']:.6f} {d['r'] * 1.3:.6f} auto\n" for d in dust))

        subject_report: dict = {"dust": dust, "stocks": {}}
        for stock in STOCKS:
            detail: dict[str, np.ndarray] = {}
            modes: list[str] = []
            for state, tif, extra in (("dust", dust_tif, {}), ("healed", dust_tif, {"DFEE_SPOTS": str(spots)}),
                                      ("clean", clean_tif, {})):
                stdout = run([str(tif), str(out / f"{stock}_{subject}_{state}.jpg"), stock, "as_shot"], extra)
                for line in stdout.splitlines():
                    if line.startswith("spot_modes"):
                        modes = line.split()[1:]
                detail_path = work / f"{stock}_{state}_detail.jpg"
                run([str(tif), str(detail_path), stock, "as_shot"], {**extra, "DFEE_DETAIL_EDGE": str(DETAIL_EDGE)})
                detail[state] = cv2.imread(str(detail_path))
            dh, dw = detail["clean"].shape[:2]
            f = {k: v.astype(np.float32) for k, v in detail.items()}
            hp = {k: highpass(v) for k, v in f.items()}
            away = np.ones((dh, dw), bool)
            rows = []
            for i, d in enumerate(dust):
                grown = dict(d, r=d["r"] * 2.0)
                away &= ~disc_mask(dh, dw, grown)
                m = disc_mask(dh, dw, d)
                rms = lambda a, b: float(np.sqrt(np.mean((a[m] - b[m]) ** 2)))
                noise = float(np.sqrt(np.mean(hp["clean"][m] ** 2)))
                rows.append({
                    "spot": i, "kind": d["kind"], "alpha": round(d["alpha"], 3), "radius": round(d["r"], 4),
                    "mode": modes[i] if i < len(modes) else "",
                    "rms_dust": round(rms(f["dust"], f["clean"]), 2),
                    "rms_healed": round(rms(f["healed"], f["clean"]), 2),
                    "noise": round(noise, 2),
                    "healed_over_noise": round(rms(f["healed"], f["clean"]) / max(noise, 1e-6), 2),
                    "grain_ratio": round(float(np.var(hp["healed"][m]) / max(np.var(hp["clean"][m]), 1e-6)), 3),
                })
            floor = float(np.sqrt(np.mean((f["healed"][away] - f["clean"][away]) ** 2)))
            subject_report["stocks"][stock] = {"spots": rows, "floor": round(floor, 2), "modes": modes}
            # 4x crops: the first Repair spot (or spot 0) and the blemish.
            first = next((r["spot"] for r in rows if r["mode"] == "repair"), 0)
            for n, idx in enumerate((first, 6), start=1):
                cv2.imwrite(str(out / f"{stock}_{subject}_crop{n}.jpg"),
                            crop4x([detail["dust"], detail["healed"], detail["clean"]], dust[idx]),
                            [cv2.IMWRITE_JPEG_QUALITY, 92])
        report["subjects"][subject] = subject_report
        for p in work.iterdir():      # regenerable bulk: TIFFs and detail renders
            p.unlink()
        work.rmdir()
    (out / "spot_review.json").write_text(json.dumps(report, indent=2))
    print(json.dumps({s: {k: v["floor"] for k, v in r["stocks"].items()} for s, r in report["subjects"].items()}))


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
