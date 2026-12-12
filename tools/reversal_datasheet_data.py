"""Digitise a colour reversal (slide) film data sheet for the reversal density stage.

Reads the vector paths of a data sheet's Characteristic Curves and Spectral-Dye-Density
figures (Kodak sheets of the 2000s are vector PDFs, so no pixel tracing is needed) and
prints a reversal_density YAML block for profiles/stocks/<stock>.yaml:

- reversal_density.log_h / red / green / blue: Status A density against log10 exposure
  (lux-seconds), read from the Characteristic Curves paths. Beyond the plotted ends the
  stage holds the end values (D-max in the shadows, clear film in the highlights).
- reversal_density.aim: each layer's clear film + 1.0 (the print model's LAD convention,
  balanced on clear film as a slide scanner is), so mid-grey and clear film both project
  neutral.
- reversal_density.crosstalk: 3x3, rows Status A channel (R, G, B), columns dye
  (C, M, Y), diagonal 1, from the Spectral-Dye-Density paths and the ISO 5-3 Status A
  products (the same method as tools/print_2383_data.py).

An overlay PNG (the figure with the sampled points drawn over it) is written next to the
output so the trace can be checked by eye.

Usage (python with PyMuPDF and numpy):
    python tools/reversal_datasheet_data.py STOCK PDF OVERLAY_PNG
STOCK is a key of SHEETS below.
"""
from __future__ import annotations

import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from print_2383_data import STATUS_A  # noqa: E402  ISO 5-3 Status A log spectral products

AIM_ABOVE_CLEAR = 1.0

# Per data sheet: page index, figure frames in PDF points (x0, y0, x1, y1) with the axis
# values at the frame edges, and how to tell the curves apart.
SHEETS = {
    "kodachrome_64": {
        "source": "Kodak E-55 (June 2009), KODACHROME 25, 64, and 200 Professional Film, page 4",
        "page": 3,
        # Characteristic Curves: frame x 72.1..256.6 = log E -3..1, y 302.0..117.5 = D 0..4.
        "curves_frame": (72.1, 117.5, 256.6, 302.0),
        "curves_axes": (-3.0, 1.0, 0.0, 4.0),
        # R, G, B are ordered by their density at the dense (left) end: R highest.
        "curve_order_by_dmax": ("red", "green", "blue"),
        # Spectral-Dye-Density: x 350.8..535.1 = 400..700 nm, y 304.0..176.9 = D 0..1.
        "dyes_frame": (350.8, 119.6, 535.1, 304.0),
        "dyes_axes": (400.0, 700.0, 0.0, 1.0),
        "log_h_step": 0.1,
    },
    "ektachrome_100": {
        "source": "Kodak Alaris E-4000 (August 2018), KODAK PROFESSIONAL EKTACHROME Film E100, pages 3-4",
        "page": 2,
        # Characteristic Curves (page 3): ticks give x 368.7..553.9 = log E -3..1, y 543.0..358.6 = D 0..4.
        "curves_frame": (368.7, 358.6, 553.9, 543.0),
        "curves_axes": (-3.0, 1.0, 0.0, 4.0),
        # B, G, R are ordered by their density at the dense end: B highest (labels on the figure).
        "curve_order_by_dmax": ("blue", "green", "red"),
        # Spectral-Dye-Density (page 4): x 70.6..271.1 = 400..700 nm, y 501.1..349.7 = D 0..1.4.
        "dyes_page": 3,
        "dyes_frame": (70.6, 349.7, 271.1, 501.1),
        "dyes_axes": (400.0, 700.0, 0.0, 1.4),
        "log_h_step": 0.1,
    },
    "velvia_100": {
        "source": "Fujifilm AF3-202E (2005), FUJICHROME Velvia 100 Professional [RVP100] Product Information Bulletin, page 8",
        "page": 7,
        # Characteristic Curves: frame x 86.04..281.87 = log H -3.5..1.0 (gridlines -3.0 at 107.57,
        # 1.0 at 281.80), y 347.49..174.22 = D 0..4. R solid, G dash-dot, B dashed, all width 1.0;
        # each is one path of four Beziers, so the 0.3-wide grid is excluded by stroke width.
        "curves_frame": (86.04, 174.22, 281.87, 347.49),
        "curves_axes": (-3.5, 1.0, 0.0, 4.0),
        "curve_min_items": 3,
        "curve_width": 1.0,
        # G, B, R are ordered by their density at the dense end: G highest (3.8, 3.7, 3.35 on the figure).
        "curve_order_by_dmax": ("green", "blue", "red"),
        # Spectral Dye Density: gridlines 400..700 nm at x 344.97..522.19 (59.07 per 100 nm), D 0 at
        # y 596.81 and 1.0 at 477.73. The frame is the plot box, 380.1..720.4 nm and D 0..1.238.
        # The three dyes are one path with three subpaths, split at each move.
        "dyes_frame": (333.23, 449.38, 534.26, 596.81),
        "dyes_axes": (380.13, 720.43, 0.0, 1.238),
        "dye_width": 1.0,
        "dye_split": True,
        "log_h_step": 0.1,
    },
}


def polylines(page, frame, min_items: int, margin: float = 1.0, width: float | None = None,
              split: bool = False) -> list[np.ndarray]:
    """Points of every stroked path inside frame (plus margin) with at least min_items segments.

    width keeps only paths of that stroke width; split breaks a path into its subpaths wherever an
    item does not start where the previous one ended (a move).
    """
    x0, y0, x1, y1 = frame
    out = []
    for d in page.get_drawings():
        r = d["rect"]
        if r.x0 < x0 - margin or r.x1 > x1 + margin or r.y0 < y0 - margin or r.y1 > y1 + margin:
            continue
        if len(d["items"]) < min_items or d.get("fill") is not None and d.get("color") is None:
            continue
        if width is not None and abs((d.get("width") or 0.0) - width) > 0.05:
            continue
        groups, last = [[]], None
        for item in d["items"]:
            if split and last is not None and abs(item[1].x - last.x) + abs(item[1].y - last.y) > 0.01:
                groups.append([])
            groups[-1].append(item)
            last = item[-1]
        for items in groups:
            out.append(_points(items))
    return out


def _points(items) -> np.ndarray:
    pts = []
    for item in items:
        if item[0] == "l":
            pts += [item[1], item[2]]
        elif item[0] == "c":   # cubic Bezier: sample along it, the long spans carry the shape
            p0, p1, p2, p3 = item[1:5]
            for t in np.linspace(0.0, 1.0, 24):
                u = 1.0 - t
                pts.append(p0 * (u ** 3) + p1 * (3 * u * u * t) + p2 * (3 * u * t * t) + p3 * (t ** 3))
    arr = np.array([(p.x, p.y) for p in pts])
    _, keep = np.unique(arr.round(3), axis=0, return_index=True)
    arr = arr[np.sort(keep)]
    return arr[np.argsort(arr[:, 0])]


def to_axes(points: np.ndarray, frame, axes) -> np.ndarray:
    x0, y0, x1, y1 = frame
    ax0, ax1, ay0, ay1 = axes
    x = ax0 + (ax1 - ax0) * (points[:, 0] - x0) / (x1 - x0)
    y = ay0 + (ay1 - ay0) * (y1 - points[:, 1]) / (y1 - y0)
    return np.stack([x, y], axis=1)


def band_density(wl: np.ndarray, dye: np.ndarray, band: dict[int, float]) -> float:
    w = np.array(sorted(band))
    weights = 10.0 ** (np.array([band[k] for k in w]) - 5.0)
    transmission = 10.0 ** (-np.interp(w, wl, dye))
    return float(-np.log10((weights * transmission).sum() / weights.sum()))


def main() -> None:
    import fitz  # PyMuPDF

    stock, pdf, overlay = sys.argv[1], sys.argv[2], sys.argv[3]
    sheet = SHEETS[stock]
    page = fitz.open(pdf)[sheet["page"]]

    curves = [to_axes(p, sheet["curves_frame"], sheet["curves_axes"]) for p in polylines(page, sheet["curves_frame"], sheet.get("curve_min_items", 8),
                                                                                   width=sheet.get("curve_width"))]
    if len(curves) != 3:
        raise RuntimeError(f"expected three characteristic curves, found {len(curves)}")
    curves.sort(key=lambda c: -c[0, 1])
    named = dict(zip(sheet["curve_order_by_dmax"], curves))
    lo = max(c[0, 0] for c in curves)
    hi = min(c[-1, 0] for c in curves)
    step = sheet["log_h_step"]
    grid = np.round(np.arange(np.ceil(lo / step) * step, hi + 1e-6, step), 3)
    tables = {}
    for name in ("red", "green", "blue"):
        c = named[name]
        tables[name] = np.minimum.accumulate(np.interp(grid, c[:, 0], c[:, 1]))  # density falls with exposure

    # Each layer's aim is its own clear film + 1.0, as a scanner balances on clear film: grey and
    # clear film both project neutral, and the stock's colour comes from curve shape and crosstalk.
    aim = [float(tables[n][-1] + AIM_ABOVE_CLEAR) for n in ("red", "green", "blue")]
    aim_log_h = {n: float(np.interp(-aim[i], -named[n][:, 1], named[n][:, 0])) for i, n in enumerate(("red", "green", "blue"))}

    dye_page = fitz.open(pdf)[sheet.get("dyes_page", sheet["page"])]
    dye_paths = [to_axes(p, sheet["dyes_frame"], sheet["dyes_axes"]) for p in polylines(dye_page, sheet["dyes_frame"], sheet.get("dye_min_items", 15),
                                                                                       width=sheet.get("dye_width"), split=sheet.get("dye_split", False))]
    # The visual neutral never drops below 0.3; of the dyes, yellow peaks blue, magenta green, cyan red.
    dye_paths = [p for p in dye_paths if p[:, 1].min() < 0.3]
    if len(dye_paths) != 3:
        raise RuntimeError(f"expected three dye paths (C, M, Y), found {len(dye_paths)}")
    peak = {i: p[np.argmax(p[:, 1]), 0] for i, p in enumerate(dye_paths)}
    order = sorted(peak, key=peak.get)
    dyes = {name: dye_paths[i] for name, i in zip(("yellow", "magenta", "cyan"), order)}
    own = {"cyan": "red", "magenta": "green", "yellow": "blue"}
    matrix = []
    for channel in ("red", "green", "blue"):
        for dye in ("cyan", "magenta", "yellow"):
            p = dyes[dye]
            matrix.append(band_density(p[:, 0], p[:, 1], STATUS_A[channel]) /
                          band_density(p[:, 0], p[:, 1], STATUS_A[own[dye]]))

    # Overlay for checking the trace by eye.
    shape = page.new_shape()
    for name, colour in (("red", (1, 0, 0)), ("green", (0, 0.6, 0)), ("blue", (0, 0, 1))):
        x0, y0, x1, y1 = sheet["curves_frame"]
        ax0, ax1, ay0, ay1 = sheet["curves_axes"]
        for e, d in zip(grid, tables[name]):
            shape.draw_circle(fitz.Point(x0 + (e - ax0) / (ax1 - ax0) * (x1 - x0), y1 - (d - ay0) / (ay1 - ay0) * (y1 - y0)), 1.4)
            shape.finish(color=colour, width=0.5)
    shape.commit()
    if "dyes_page" in sheet:
        clip = fitz.Rect(sheet["curves_frame"][0] - 40, sheet["curves_frame"][1] - 10,
                         sheet["curves_frame"][2] + 10, sheet["curves_frame"][3] + 30)
    else:
        clip = fitz.Rect(sheet["curves_frame"][0] - 40, sheet["curves_frame"][1] - 10,
                         sheet["dyes_frame"][2] + 10, sheet["curves_frame"][3] + 30)
    page.get_pixmap(dpi=150, clip=clip).save(overlay)

    def fmt(values) -> str:
        return "[" + ", ".join(f"{v:.3f}" for v in values) + "]"

    print("reversal_density:")
    print(f"  # {sheet['source']}: Characteristic Curves (Status A), read from the PDF's vector paths")
    print("  # by tools/reversal_datasheet_data.py. log_h is log10 lux-seconds.")
    print(f"  log_h: {fmt(grid)}")
    for name in ("red", "green", "blue"):
        print(f"  {name}: {fmt(tables[name])}")
    print(f"  # Derived: each layer {AIM_ABOVE_CLEAR:.1f} above its own clear film (log H R/G/B "
          f"{aim_log_h['red']:+.3f}/{aim_log_h['green']:+.3f}/{aim_log_h['blue']:+.3f}).")
    print(f"  aim: {fmt(aim)}")
    print("  # Derived: Status A rows (R, G, B) x dye columns (C, M, Y) from the Spectral-Dye-Density paths.")
    print(f"  crosstalk: {fmt(matrix)}")
    print(f"# D-max R/G/B {tables['red'][0]:.2f}/{tables['green'][0]:.2f}/{tables['blue'][0]:.2f}, "
          f"clear {tables['red'][-1]:.2f}/{tables['green'][-1]:.2f}/{tables['blue'][-1]:.2f}; "
          f"dye peaks nm: " + ", ".join(f"{n} {dyes[n][np.argmax(dyes[n][:, 1]), 0]:.0f}" for n in dyes))


if __name__ == "__main__":
    main()
