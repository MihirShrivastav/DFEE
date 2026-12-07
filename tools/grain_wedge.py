"""Measure the engine's grain on a neutral step wedge.

    python tools/grain_wedge.py <outdir> --stocks a,b --evs -2,0,2 [--correlated 1] [--pipeline filmic_v5]

Exports a synthetic 4000x2667 16-bit TIFF wedge (14 neutral bands, display OKLab L 0.08-0.96)
through the real engine (dfee_bespoke_portra800, full-resolution export) with grain on and off.
The difference is pure grain. Per band it records the grain std in OKLab L at 1:1, at screen fit
(1600 px) and at a thumbnail (500 px), and the colour-grain std (OKLab a/b) at 1:1.

Writes <outdir>/grain_wedge.json ({"<stock> EV<ev>": [band rows]}), grain_vs_tone.png and
grain_crops_1to1.jpg. Exports go to <outdir>/tmp and are deleted after measurement.
Run it through tools/research_storage.py so the output stays inside the artifact budget.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys

import cv2
import numpy as np

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = os.path.join(REPO, "cpp_engine", "out", "build", "windows-msvc-vcpkg", "Release", "dfee_bespoke_portra800.exe")
W, H, N = 4000, 2667, 14
TARGETS = np.linspace(0.08, 0.96, N)  # display OKLab L of each band (neutral)


def srgb_from_l(lum):
    """Neutral OKLab L -> linear Y = L^3 -> sRGB encoded."""
    y = lum ** 3
    return np.where(y <= 0.0031308, 12.92 * y, 1.055 * y ** (1 / 2.4) - 0.055)


def oklab(img16):
    x = img16[..., ::-1].astype(np.float64) / 65535
    x = np.where(x <= 0.04045, x / 12.92, ((x + .055) / 1.055) ** 2.4)
    m1 = np.array([[.4122214708, .5363325363, .0514459929], [.2119034982, .6806995451, .1073969566],
                   [.0883024619, .2817188376, .6299787005]])
    m2 = np.array([[.2104542553, .7936177850, -.0040720468], [1.9779984951, -2.4285922050, .4505937099],
                   [.0259040371, .7827717662, -.8086757660]])
    return np.cbrt(np.maximum(x @ m1.T, 0)) @ m2.T


def make_wedge(path):
    bw = W // N
    wedge = np.zeros((H, W, 3), np.uint16)
    for i, lum in enumerate(TARGETS):
        wedge[:, i * bw:(i + 1) * bw if i < N - 1 else W] = np.uint16(np.round(srgb_from_l(lum) * 65535))
    cv2.imwrite(path, wedge)


def export(src, tmp, stock, ev, grain, args):
    tif = os.path.join(tmp, f"{stock}_{ev}_{grain}.tif")
    env = dict(os.environ, DFEE_PIPELINE=args.pipeline, DFEE_ANALYSIS="2", DFEE_SCAN_AUTO=args.scan_auto,
               DFEE_EXPORT_OUT=tif, DFEE_RESEARCH_CORRELATED_GRAIN=args.correlated)
    if grain == "off":
        env["DFEE_EFFECTS_OFF"] = "grain"
    r = subprocess.run([EXE, src, os.path.join(tmp, "p.jpg"), stock, "auto_balanced", "100", "0", "0", "100", ev],
                       env=env, capture_output=True, text=True)
    if r.returncode or not os.path.exists(tif):
        sys.exit(f"{stock} EV{ev} grain {grain}: {r.stdout[-300:]} {r.stderr[-300:]}")
    img = cv2.imread(tif, cv2.IMREAD_UNCHANGED)
    os.remove(tif)
    return img


def band_rows(on, off):
    lab_off = oklab(off)
    d = oklab(on) - lab_off
    h, w = d.shape[:2]
    bwo = w // N
    rows = []
    for i in range(N):
        x0, x1 = i * bwo + bwo // 6, (i + 1) * bwo - bwo // 6
        y0, y1 = h // 6, h - h // 6
        band = d[y0:y1, x0:x1]

        def std_at(scale_w):
            f = scale_w / w
            small = cv2.resize(np.ascontiguousarray(band[..., 0]).astype(np.float32), None, fx=f, fy=f,
                               interpolation=cv2.INTER_AREA)
            return float(small.std())

        rows.append({"L_out": round(float(lab_off[y0:y1, x0:x1, 0].mean()), 3),
                     "grain_L_1to1": round(float(band[..., 0].std()), 4),
                     "grain_L_fit1600": round(std_at(1600), 4), "grain_L_thumb500": round(std_at(500), 4),
                     "grain_ab_1to1": round(float(np.hypot(band[..., 1], band[..., 2]).std()), 4)})
    return rows


def crop_strip(label, on, rows):
    h, w = on.shape[:2]
    bwo = w // N
    tiles = []
    for i in (1, 4, 7, 11):
        cx = i * bwo + bwo // 2
        c = on[h // 2 - 100:h // 2 + 100, cx - 100:cx + 100]
        c8 = cv2.resize((c / 257).astype(np.uint8), None, fx=2, fy=2, interpolation=cv2.INTER_NEAREST)
        cv2.putText(c8, f"L {rows[i]['L_out']:.2f}", (6, 20), cv2.FONT_HERSHEY_SIMPLEX, 0.55, (0, 255, 255), 1)
        tiles.append(c8)
    strip = np.hstack(tiles)
    bar = np.full((24, strip.shape[1], 3), 24, np.uint8)
    cv2.putText(bar, label + "  (1:1 crops, shown 2x)", (6, 17), cv2.FONT_HERSHEY_SIMPLEX, 0.5, (235, 235, 235), 1)
    return np.vstack([bar, strip])


def chart(results, path):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    fig, axes = plt.subplots(1, 3, figsize=(15, 4.4), sharey=True)
    for ax, key, title in zip(axes, ("grain_L_1to1", "grain_L_fit1600", "grain_L_thumb500"),
                              ("1:1 (100% zoom)", "fit to screen (1600 px)", "thumbnail (500 px)")):
        for label, rows in results.items():
            ax.plot([r["L_out"] for r in rows], [r[key] for r in rows], marker="o", ms=3, label=label)
        ax.set_title(title)
        ax.set_xlabel("output tone (OKLab L)")
        ax.grid(alpha=.3)
    axes[0].set_ylabel("grain std (OKLab L)")
    axes[0].legend(fontsize=7)
    fig.tight_layout()
    fig.savefig(path, dpi=110)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("outdir")
    ap.add_argument("--stocks", default="portra_400")
    ap.add_argument("--evs", default="0")
    ap.add_argument("--correlated", default="1", help="DFEE_RESEARCH_CORRELATED_GRAIN (1 correlated, 0 classic)")
    ap.add_argument("--pipeline", default="filmic_v5")
    ap.add_argument("--scan-auto", default="1", help="DFEE_SCAN_AUTO (1 Auto scan, 0 Fixed)")
    args = ap.parse_args()

    out = os.path.abspath(args.outdir)
    tmp = os.path.join(out, "tmp")
    os.makedirs(tmp, exist_ok=True)
    src = os.path.join(tmp, "wedge.tif")
    make_wedge(src)

    results, crops = {}, []
    for stock in [s for s in args.stocks.split(",") if s]:
        for ev in [e for e in args.evs.split(",") if e]:
            label = f"{stock} EV{ev}"
            on = export(src, tmp, stock, ev, "on", args)
            off = export(src, tmp, stock, ev, "off", args)
            rows = band_rows(on, off)
            results[label] = rows
            print(label, "peak fit1600", max(r["grain_L_fit1600"] for r in rows), flush=True)
            if float(ev) == 0:
                crops.append(crop_strip(label, on, rows))
    if crops:
        width = max(c.shape[1] for c in crops)
        crops = [np.pad(c, ((0, 0), (0, width - c.shape[1]), (0, 0))) for c in crops]
        cv2.imwrite(os.path.join(out, "grain_crops_1to1.jpg"), np.vstack(crops), [cv2.IMWRITE_JPEG_QUALITY, 92])
    with open(os.path.join(out, "grain_wedge.json"), "w") as fh:
        json.dump(results, fh, indent=1)
    chart(results, os.path.join(out, "grain_vs_tone.png"))
    shutil.rmtree(tmp)


if __name__ == "__main__":
    main()
