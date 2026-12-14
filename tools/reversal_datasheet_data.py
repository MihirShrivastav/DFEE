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

Sheets whose figures are raster images (Fujifilm's 2017 bulletins) are traced from the
pixels instead ("raster": True): the axes are calibrated from the detected gridlines,
gridlines and labels are masked out, and every ink pixel is assigned to the nearest of
three guide curves read by eye from the figure (to every curve within half a line width
of the nearest, where lines overlap). Each curve is then the per-bin median of its
pixels, refined over a few passes. This is WebPlotDigitizer's manual-guide approach;
its automatic mode separates curves by colour, and these figures are black only.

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
    "kodachrome_25": {
        "source": "Kodak E-55 (June 2009), KODACHROME 25, 64, and 200 Professional Film, page 3",
        "page": 2,
        # Characteristic Curves: frame x 86.6..271.1 = log E -2..2 (tick labels -2.0 at 86.5, 2.0 at
        # 270.8), y 319.9..135.4 = D 0..4.
        "curves_frame": (86.6, 135.4, 271.1, 319.9),
        "curves_axes": (-2.0, 2.0, 0.0, 4.0),
        # R, G, B are ordered by their density at the dense (left) end: R highest (labels on the figure).
        "curve_order_by_dmax": ("red", "green", "blue"),
        # Spectral-Dye-Density: x 368.4..552.7 = 400..700 nm; D 0 at y 318.0 and 1.0 at 190.5 (tick
        # labels), so the frame top 133.7 is D 1.445.
        "dyes_frame": (368.4, 133.7, 552.7, 318.0),
        "dyes_axes": (400.0, 700.0, 0.0, 1.445),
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
    "astia_100": {
        "source": "Fujifilm AF3-149E (2003), FUJICHROME ASTIA 100F Professional [RAP100F] Product Information Bulletin, page 8",
        "page": 7,
        # 20. Characteristic Curves: gridlines -3.0 at x 105.78 and 1.0 at 280.01 (43.56 per log H), so
        # the frame's left edge 84.00 is -3.5; D 0.5 at y 349.73 and 3.5 at 219.07 (43.55 per D), so D 0
        # is 371.51 and D 4 is 197.29. R solid, G dash-dot, B dashed, width 1.0, four Beziers each.
        "curves_frame": (84.00, 197.29, 280.01, 371.51),
        "curves_axes": (-3.5, 1.0, 0.0, 4.0),
        "curve_min_items": 3,
        "curve_width": 1.0,
        # B, G, R are ordered by their density at the dense end (path tops D 3.51, 3.45, 3.30).
        "curve_order_by_dmax": ("blue", "green", "red"),
        # 23. Spectral Dye Density: gridlines 400..700 nm at x 348.57..525.76 (59.06 per 100 nm), D 1.0
        # at y 500.35 and 0.5 at 559.88, D 0 at 619.40. The frame is the plot box, 380.1..720.6 nm and
        # D 0..1.238. The three dyes are separate paths of 5-7 Beziers.
        "dyes_frame": (336.84, 472.00, 537.95, 619.40),
        "dyes_axes": (380.14, 720.64, 0.0, 1.238),
        "dye_width": 1.0,
        "dye_min_items": 3,
        "log_h_step": 0.1,
    },
    "velvia_50": {
        "source": "Fujifilm datasheet_velvia50_01 (Japanese), FUJICHROME Velvia 50 Professional [RVP 50] Product Information Bulletin, page 6",
        "page": 5,
        "raster": True,
        # 18. Characteristic Curves (Daylight, CR-56, Fuji FAD-30S ~ Status A): a 1874x1488 image, the
        # same scanned figure as the English AF3-0221E2 (page 8). Gridlines every 0.5 log H from -3.0
        # to 1.5 (both frame edges) and every 0.5 D from 0 (frame).
        "curves_image": (1874, 1488),
        "curves_grid": {"x": (-3.0, 0.5, 10), "y": (0.0, 0.5, 8)},   # x: -3.0 (frame) to 1.5 (frame)
        "curves_range": (-2.8, 1.05),
        # The exposure/process box (top right) and the legend (bottom left); (x0, x1, y0, y1) in axis units.
        "curves_exclude": [(-0.9, 1.2, 3.05, 4.1), (-3.0, -2.2, 0.45, 1.0)],
        # Guides read by eye. R solid (lowest D-max), G long dash (highest), B short dash; all three
        # coincide below about D 3.0.
        "curves_guides": {
            "red": [(-2.82, 3.35), (-1.96, 3.30), (-1.82, 3.23), (-1.69, 3.12), (-1.64, 3.02), (-1.47, 2.66),
                    (-1.28, 2.25), (-1.01, 1.56), (-0.74, 1.07), (-0.47, 0.66), (-0.20, 0.39), (0.07, 0.21),
                    (0.34, 0.14), (0.61, 0.148), (1.07, 0.156)],
            "green": [(-2.82, 3.81), (-2.36, 3.76), (-2.09, 3.68), (-1.96, 3.61), (-1.82, 3.48), (-1.69, 3.20),
                      (-1.64, 3.04), (-1.47, 2.66), (-1.28, 2.25), (-1.01, 1.56), (-0.74, 1.07), (-0.47, 0.66),
                      (-0.20, 0.39), (0.07, 0.21), (0.34, 0.14), (0.61, 0.148), (1.07, 0.156)],
            "blue": [(-2.82, 3.70), (-2.36, 3.67), (-2.09, 3.58), (-1.96, 3.50), (-1.82, 3.37), (-1.69, 3.15),
                     (-1.64, 3.03), (-1.47, 2.66), (-1.28, 2.25), (-1.01, 1.56), (-0.74, 1.07), (-0.47, 0.66),
                     (-0.20, 0.39), (0.07, 0.21), (0.34, 0.14), (0.61, 0.148), (1.07, 0.156)],
        },
        # 21. Spectral dye density (separated exposure, CR-56), each dye normalised to peak 1.0: a
        # 1835x1209 image, gridlines at 400..700 nm and D 0.5, 1.0 (D 0 is the frame).
        "dyes_image": (1835, 1209),
        "dyes_grid": {"x": (400.0, 100.0, 4), "y": (0.0, 0.5, 3), "y_fill": 0.6},
        "dyes_range": (382.0, 716.0),
        # The process box and the three dye names.
        "dyes_exclude": [(545.0, 700.0, 1.05, 1.3), (418.0, 473.0, 0.6, 0.72), (519.0, 573.0, 0.6, 0.72),
                         (633.0, 687.0, 0.6, 0.73)],
        "dyes_guides": {
            "yellow": [(381, 0.55), (391, 0.45), (400, 0.5), (423, 0.75), (448, 1.0), (469, 0.856), (492, 0.47),
                       (517, 0.21), (548, 0.096), (590, 0.033), (652, 0.018), (718, 0.012)],
            "magenta": [(381, 0.346), (395, 0.18), (400, 0.11), (413, 0.148), (429, 0.19), (448, 0.195), (500, 0.585),
                        (545, 1.0), (590, 0.52), (610, 0.21), (673, 0.023), (718, 0.01)],
            "cyan": [(381, 0.283), (393, 0.19), (423, 0.106), (465, 0.054), (475, 0.046), (506, 0.085), (527, 0.148),
                     (548, 0.294), (590, 0.523), (623, 0.835), (660, 1.0), (700, 0.8), (718, 0.617)],
        },
        "log_h_step": 0.1,
    },
    "provia_100f": {
        "source": "Fujifilm 163AR0129B (2017), FUJICHROME PROVIA100F Professional [RDP III] Product Information Bulletin (Japanese), page 6",
        "page": 5,
        "raster": True,
        # 18. Characteristic Curves (Daylight, CR-56, Fuji FAD-30S ~ Status A): a 1930x1665 image.
        # Gridlines every 0.5 log H from -3.5 (frame) to 1.0 and every 0.5 D from 0 to 4.0.
        "curves_image": (1930, 1665),
        "curves_grid": {"x": (-3.5, 0.5, 10), "y": (0.0, 0.5, 9)},
        "curves_range": (-3.45, 0.95),
        # Legend (bottom left) and the exposure/process box (top right); (x0, x1, y0, y1) in axis units.
        "curves_exclude": [(-3.6, -2.3, -0.1, 1.25), (-1.35, 1.1, 2.55, 4.1)],
        # Guides read by eye. R solid (lowest), B short dash, G long dash (highest D-max, the
        # outer line down the shoulder); all three coincide below about D 1.9.
        "curves_guides": {
            "red": [(-3.45, 3.285), (-2.8, 3.27), (-2.4, 3.16), (-2.2, 3.045), (-2.0, 2.84), (-1.8, 2.43),
                    (-1.6, 2.05), (-1.3, 1.5), (-1.0, 1.0), (-0.7, 0.55), (-0.4, 0.25), (0.0, 0.1), (0.95, 0.08)],
            "green": [(-3.45, 3.415), (-2.8, 3.415), (-2.4, 3.32), (-2.2, 3.19), (-2.0, 2.97), (-1.8, 2.52),
                      (-1.6, 2.1), (-1.3, 1.5), (-1.0, 1.0), (-0.7, 0.55), (-0.4, 0.25), (0.0, 0.1), (0.95, 0.08)],
            "blue": [(-3.45, 3.33), (-2.8, 3.32), (-2.4, 3.205), (-2.2, 3.05), (-2.0, 2.85), (-1.8, 2.44),
                     (-1.6, 2.06), (-1.3, 1.5), (-1.0, 1.0), (-0.7, 0.55), (-0.4, 0.25), (0.0, 0.1), (0.95, 0.08)],
        },
        # 21. Spectral dye density (separated exposure, CR-56), each dye normalised to peak 1.0:
        # a 1884x1418 image, gridlines at 400..700 nm and D 0, 0.5, 1.0.
        "dyes_image": (1884, 1418),
        # A horizontal gridline must span 60% of the width: the flat dye tails near D 0 do not.
        "dyes_grid": {"x": (400.0, 100.0, 4), "y": (0.0, 0.5, 3), "y_fill": 0.6},
        "dyes_range": (392.0, 715.0),   # the plot frame's right edge sits near 722 nm
        # The process box and the three dye names.
        "dyes_exclude": [(612.0, 730.0, 1.03, 1.3), (415.0, 480.0, 0.6, 0.72), (515.0, 580.0, 0.6, 0.72),
                         (630.0, 685.0, 0.6, 0.72)],
        "dyes_guides": {
            "yellow": [(392, 0.41), (420, 0.75), (445, 1.0), (470, 0.8), (495, 0.38), (520, 0.12), (550, 0.045),
                       (600, 0.03), (660, 0.035), (720, 0.02)],
            "magenta": [(392, 0.15), (420, 0.17), (435, 0.21), (455, 0.2), (480, 0.3), (500, 0.55), (520, 0.85),
                        (543, 1.0), (565, 0.85), (590, 0.5), (620, 0.28), (650, 0.1), (680, 0.05), (720, 0.02)],
            "cyan": [(392, 0.28), (420, 0.2), (450, 0.15), (495, 0.1), (520, 0.13), (560, 0.3), (600, 0.6),
                     (630, 0.85), (660, 1.0), (690, 0.9), (720, 0.58)],
        },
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


def page_image(doc, page, size: tuple[int, int]) -> np.ndarray:
    """The page image of this pixel size, as a grey array (0 = ink)."""
    import fitz  # PyMuPDF
    for info in page.get_image_info(xrefs=True):
        if (info["width"], info["height"]) == tuple(size):
            pix = fitz.Pixmap(doc, info["xref"])
            return np.frombuffer(pix.samples, np.uint8).reshape(pix.height, pix.width, pix.n)[..., :3].mean(axis=2)
    raise RuntimeError(f"no {size[0]}x{size[1]} image on page {page.number + 1}")


def _gridlines(counts: np.ndarray, threshold: float) -> list[float]:
    idx = np.where(counts > threshold)[0]
    groups = np.split(idx, np.where(np.diff(idx) > 1)[0] + 1)
    return [float(g.mean()) for g in groups if len(g)]


def _regular(lines: list[float], count: int) -> list[float]:
    """The `count` consecutive detected lines that are most evenly spaced (drops frame edges)."""
    best = None
    for i in range(len(lines) - count + 1):
        sub = np.array(lines[i:i + count])
        gaps = np.diff(sub)
        spread = gaps.std() / gaps.mean()
        if best is None or spread < best[0]:
            best = (spread, sub)
    if best is None or best[0] > 0.03:   # Provia's dye figure: 509 and 496 px (the raster is not quite even)
        raise RuntimeError(f"no {count} evenly spaced gridlines among {lines}")
    return list(best[1])


def raster_trace(grey: np.ndarray, grid: dict, x_range, exclude, guides: dict, overlay=None):
    """Curves traced from a raster figure: {name: (N, 2) array of (x, y) in axis units}.

    grid: {"x": (first value, step, count), "y": (...)}: gridlines, x increasing rightward and
    y increasing upward. Returns also the pixel<->axis calibration for the overlay.
    """
    ink = grey < 60
    h, w = ink.shape
    xs = _regular(_gridlines(ink.sum(axis=0), 0.3 * h), grid["x"][2])
    ys = _regular(_gridlines(ink.sum(axis=1), grid.get("y_fill", 0.3) * w), grid["y"][2])
    xv = grid["x"][0] + grid["x"][1] * np.arange(grid["x"][2])
    yv = grid["y"][0] + grid["y"][1] * np.arange(grid["y"][2])[::-1]   # top row is the largest value
    bx = np.polyfit(xv, xs, 1)
    by = np.polyfit(yv, ys, 1)
    clean = ink.copy()
    for p in xs:
        clean[:, max(0, int(p) - 6):int(p) + 7] = False
    for p in ys:
        clean[max(0, int(p) - 6):int(p) + 7, :] = False
    rows, cols = np.nonzero(clean)
    px_x = (cols - bx[1]) / bx[0]
    px_y = (rows - by[1]) / by[0]
    keep = (px_x >= x_range[0]) & (px_x <= x_range[1])
    for x0, x1, y0, y1 in exclude:
        keep &= ~((px_x >= x0) & (px_x <= x1) & (px_y >= y0) & (px_y <= y1))
    cols, rows, px_x, px_y = cols[keep], rows[keep], px_x[keep], px_y[keep]

    # Line width in pixels: the median vertical run of ink in flat stretches is close to it.
    line_px = 10.0
    bins = np.arange(np.floor(cols.min()), np.ceil(cols.max()) + 1, 6.0)   # 6-pixel column bins
    centres = (bins[:-1] + bins[1:]) / 2
    which = np.clip(np.digitize(cols, bins) - 1, 0, len(centres) - 1)
    names = list(guides)
    curve_rows = {n: np.interp((centres - bx[1]) / bx[0], *np.array(guides[n]).T) * by[0] + by[1] for n in names}
    for _ in range(6):
        # Normal distance in pixels: vertical distance scaled by the curve's local slope.
        dist = []
        for n in names:
            r = curve_rows[n]
            slope = np.gradient(r, centres)
            dist.append(np.abs(rows - r[which]) / np.sqrt(1.0 + slope[which] ** 2))
        dist = np.array(dist)
        nearest = dist.min(axis=0)
        closest = dist.argmin(axis=0)
        stack = np.array([curve_rows[n] for n in names])   # (curves, bins)
        new = {}
        for k, n in enumerate(names):
            # A pixel counts for this curve if it is the nearest, or if this curve coincides
            # (within half a line width, vertically) with the nearest one in that bin.
            together = np.abs(stack[k][which] - stack[closest, which]) < line_px / 2
            mine = ((closest == k) | (together & (dist[k] <= nearest + line_px / 2))) & (dist[k] <= 3 * line_px)
            med = np.full(len(centres), np.nan)
            for b in np.unique(which[mine]):
                sel = mine & (which == b)
                if sel.sum() >= 3:
                    med[b] = np.median(rows[sel])
            ok = ~np.isnan(med)
            new[n] = np.interp(centres, centres[ok], med[ok])
        curve_rows = new
    out = {}
    for n in names:
        x = (centres - bx[1]) / bx[0]
        y = (curve_rows[n] - by[1]) / by[0]
        sel = (x >= x_range[0]) & (x <= x_range[1])
        out[n] = np.stack([x[sel], y[sel]], axis=1)
    if overlay is not None:
        overlay.append((grey, bx, by, out))
    return out


def save_raster_overlay(figures, path: str) -> None:
    """The figures side by side, ink grey, each traced curve drawn in its colour."""
    import fitz  # PyMuPDF
    colours = {"red": (220, 0, 0), "green": (0, 150, 0), "blue": (0, 0, 230),
               "cyan": (0, 170, 200), "magenta": (200, 0, 160), "yellow": (200, 160, 0)}
    panels = []
    for grey, bx, by, curves in figures:
        rgb = np.where(grey[..., None] < 60, 150, 255).astype(np.uint8).repeat(3, axis=2)
        for name, pts in curves.items():
            for x, y in pts:
                c, r = int(round(bx[0] * x + bx[1])), int(round(by[0] * y + by[1]))
                rgb[max(0, r - 2):r + 3, max(0, c - 2):c + 3] = colours[name]
        panels.append(rgb[::2, ::2])
    height = max(p.shape[0] for p in panels)
    panels = [np.pad(p, ((0, height - p.shape[0]), (0, 20), (0, 0)), constant_values=255) for p in panels]
    img = np.ascontiguousarray(np.concatenate(panels, axis=1))
    fitz.Pixmap(fitz.csRGB, img.shape[1], img.shape[0], img.tobytes(), False).save(path)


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

    raster = sheet.get("raster", False)
    figures: list = []
    if raster:
        doc = page.parent
        named = raster_trace(page_image(doc, page, sheet["curves_image"]), sheet["curves_grid"], sheet["curves_range"],
                             sheet["curves_exclude"], sheet["curves_guides"], figures)
        curves = list(named.values())
    else:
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
    if raster:
        dyes = raster_trace(page_image(dye_page.parent, dye_page, sheet["dyes_image"]), sheet["dyes_grid"], sheet["dyes_range"],
                            sheet["dyes_exclude"], sheet["dyes_guides"], figures)
    else:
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
    if raster:
        save_raster_overlay(figures, overlay)
    else:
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
    print(f"  # {sheet['source']}: Characteristic Curves (Status A), read from the PDF's " + ("figure pixels" if raster else "vector paths"))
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
