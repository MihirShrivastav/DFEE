"""Digitise black-and-white negative data sheets for the black-and-white negative stage.

Reads the vector paths of a sheet's characteristic-curve family (one curve per development
time) and its spectral-sensitivity figure, and prints:

- a bw_negative_density YAML block for profiles/stocks/<stock>.yaml (flat numeric keys:
  log_h, development_minutes, density row-major minutes x log_h, base_fog, normal_minutes,
  push_minutes for stops -2..+2, speed_iso, and two strings);
- a spectral: list of [nm, log_sensitivity] pairs for tools/bw_grey_weights.py.

Black-and-white sheets draw up to four curves in one ink. The curves are told apart by the
dash pattern of each path (PyMuPDF get_drawings() "dashes"), matched to the legend's sample
lines, and named by the number printed beside each sample (top to bottom). No value is read
by eye: the axes are calibrated from the figure's own tick or gridline paths, recorded below.

Ilford's HP5 Plus curve has a relative log-exposure axis. It is placed so that its speed
point (base + fog + 0.10) sits at log10(0.8 / speed_iso), the ISO 6 speed relation.

Overlay PNGs (each figure with the resampled points drawn over the printed lines) are
written to OUTDIR so every trace can be checked by eye.

Usage (research venv python, run with -I):
    python tools/bw_datasheet_data.py STOCK PDF OUTDIR [--raster-check PDF]
    python tools/bw_datasheet_data.py infer-push hp5_plus
    python tools/bw_datasheet_data.py --self-test
infer-push prints HP5 Plus push rows INFERRED from its normal curve and Kodak's Tri-X data
(see PUSH_INFERENCE); it reads profiles/stocks/{hp5_plus,tri_x_400}.yaml.
STOCK is a key of SHEETS. --raster-check (hp5_plus only) traces the 2018 edition's raster
wedge spectrogram and compares it with the 2004 edition's vector one.
"""
from __future__ import annotations

import math
import os
import re
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from reversal_datasheet_data import _points, page_image, save_raster_overlay, to_axes  # noqa: E402

LOG_H_STEP = 0.1        # output grid of the curve family, log10 lux-seconds
SPECTRAL_STEP = 5.0     # output grid of the spectral list, nm (tools/bw_grey_weights.py integrates at 5 nm)
SPEED_POINT_ABOVE_FOG = 0.10
CI_WINDOW = 2.0         # fixed-window gradient: from the speed point, 2.0 log H further on

# Per sheet: figures as (0-based page, plot box in PDF points, two (pt, value) ticks per axis).
# Tick positions are the figures' own tick-mark or gridline paths (see each comment).
SHEETS = {
    "tri_x_400": {
        "source": "Kodak F-4017 (2016), KODAK PROFESSIONAL TRI-X 320 and 400 Films",
        "url": "https://kodakprofessional.com/sites/default/files/wysiwyg/film/f4017_trix_320400.pdf",
        "speed_iso": 400.0,
        "reference_developer": "KODAK PROFESSIONAL T-MAX Developer, small tank, 20 C, agitation at 30 s",
        "grey_weights_source": "Kodak F-4017 p. 8 Spectral Sensitivity Curves, via tools/bw_grey_weights.py",
        # p. 3 small-tank table, T-MAX at 68 F: 6 min (aim CI 0.56). p. 6 small-tank EI 1600
        # (2-stop push), T-MAX at 68 F: 8 3/4 min. EI 800: p. 5 text, "underexpose by one stop
        # and use normal processing times". Pulls are not printed (None).
        "normal_minutes": 6.0,
        "push_minutes": (None, None, 6.0, 6.0, 8.75),
        "families": [
            {
                "name": "tmax_dev",
                "use": True,
                "figure": "p. 8, Characteristic Curves, TRI-X 400 / 400TX 35 mm, T-MAX Developer",
                "page": 7,
                # Frame path; ticks: log E -3 at x 391.30, 0 at 501.97 (bars over 4,3,2,1 mark negatives);
                # D 1 at y 201.85, 3 at 109.61.
                "box": (354.42, 63.48, 538.85, 247.98),
                "x_ticks": ((391.30, -3.0), (501.97, 0.0)),
                "y_ticks": ((201.85, 1.0), (109.61, 3.0)),
                "expect_minutes": (6.0, 7.0, 9.0, 11.0),
            },
            {
                "name": "d76",
                "use": False,   # evidence only
                "figure": "p. 9, Characteristic Curves, TRI-X 400 / 400TX 35 mm, D-76 Developer, large tank, agitation at 1 min",
                "page": 8,
                # Ticks: log E -3 at x 130.29, 0 at 240.95; D 1 at y 204.85, 3 at 112.61.
                "box": (93.41, 66.48, 277.84, 250.98),
                "x_ticks": ((130.29, -3.0), (240.95, 0.0)),
                "y_ticks": ((204.85, 1.0), (112.61, 3.0)),
                "expect_minutes": (6.0, 8.0, 10.0, 12.0),
            },
        ],
        "spectral": {
            "figure": "p. 8, Spectral Sensitivity Curves (effective exposure 0.5 s, diffuse visual)",
            "page": 7,
            # Gridlines: 300 nm at x 95.03, 500 nm at 175.38; log sensitivity 1.0 at y 405.15, 3.0 at 329.50.
            "box": (74.94, 320.57, 275.37, 442.98),
            "x_ticks": ((95.03, 300.0), (175.38, 500.0)),
            "y_ticks": ((405.15, 1.0), (329.50, 3.0)),
        },
    },
    "tmax_100": {
        "source": "Kodak F-4016, KODAK PROFESSIONAL T-MAX 100 Film",
        "url": "https://imaging.kodakalaris.com/sites/default/files/files/products/f4016_tmax_100.pdf",
        "speed_iso": 100.0,
        "reference_developer": "KODAK PROFESSIONAL T-MAX Developer (1:4), small tank, 20 C",
        "grey_weights_source": "Kodak F-4016 p. 8 Spectral Sensitivity Curves, via tools/bw_grey_weights.py",
        # p. 3 small-tank table, T-MAX (1:4) at 68 F: 7 1/2 min. p. 5 small-tank push table,
        # T-MAX at 68 F: EI 200 7 1/2 min, EI 400 12 1/4 min. Pulls are not printed (None).
        "normal_minutes": 7.5,
        "push_minutes": (None, None, 7.5, 7.5, 12.25),
        "families": [
            {
                "name": "tmax_dev",
                "use": True,
                "figure": "p. 8, Characteristic Curves (daylight), T-MAX Developer, small tank",
                "page": 7,
                # Ticks: log E -3 at x 392.70, 0 at 503.36; D 1 at y 642.78, 2 at 581.31 (frame top is D 3).
                "box": (355.81, 519.83, 540.25, 704.26),
                "x_ticks": ((392.70, -3.0), (503.36, 0.0)),
                "y_ticks": ((642.78, 1.0), (581.31, 2.0)),
                "expect_minutes": (6.0, 7.0, 10.0, 12.0),
            },
        ],
        "spectral": {
            "figure": "p. 8, Spectral Sensitivity Curves (effective exposure 1.4 s, D-76, diffuse visual)",
            "page": 7,
            # Gridlines: 300 nm at x 94.70, 700 nm at 255.47; log sensitivity 1.0 at y 536.36, 0.0 at 574.23.
            "box": (74.60, 498.49, 275.13, 649.96),
            "x_ticks": ((94.70, 300.0), (255.47, 700.0)),
            "y_ticks": ((574.23, 0.0), (536.36, 1.0)),
        },
    },
    "hp5_plus": {
        "source": "Ilford HP5 Plus fact sheet, July 2004 edition (vector)",
        "url": "https://125px.com/docs/film/ilford/HP5+-200407.pdf",
        "speed_iso": 400.0,
        "reference_developer": "ILFORD ILFOTEC HC (1+31), 20 C, intermittent agitation",
        "grey_weights_source": "Ilford HP5 Plus wedge spectrogram to tungsten light (2850 K), via tools/bw_grey_weights.py --tungsten-2850",
        "normal_minutes": 6.5,
        "push_minutes": None,   # Task 8 infers HP5's push rows; not set here
        "families": [
            {
                "name": "ilfotec_hc",
                "use": True,
                "figure": "p. 5, Characteristic Curves, HP5 Plus 35 mm, ILFOTEC HC (1+31) 6 1/2 min",
                "page": 4,
                # Grid path: relative log exposure 1 at x 367.66 and 4 at 490.98 (labelled gridlines);
                # density 1.0 at y 395.22 and 2.0 at 355.02 (tick paths beside the labels).
                "box": (326.55, 313.60, 511.25, 435.77),
                "x_ticks": ((367.66, 1.0), (490.98, 4.0)),
                "y_ticks": ((395.22, 1.0), (355.02, 2.0)),
                "relative_axis": True,
                "minutes": (6.5,),   # one curve, no legend: the caption's time
            },
        ],
        "spectral": {
            "figure": "p. 1, Spectral sensitivity, wedge spectrogram to tungsten light (2850 K)",
            "page": 0,
            # Tick paths: 400 nm at x 353.26, 650 nm at 483.94; sensitivity 0.5 at y 463.49, 1.0 at 437.86.
            "box": (326.40, 410.21, 510.80, 489.70),
            "x_ticks": ((353.26, 400.0), (483.94, 650.0)),
            "y_ticks": ((463.49, 0.5), (437.86, 1.0)),
            "wedge": True,
        },
        # 2018 edition (raster, page 1): the same wedge spectrogram as a 515 x 264 image.
        "raster_check": {"page": 0, "image": (515, 264), "x_values": (400.0, 450.0, 500.0, 550.0, 600.0, 650.0),
                         "y_values": (1.0, 0.5)},
    },
}


# ----------------------------------------------------------------------------- vector paths

def _dash(d) -> tuple[float, ...]:
    """The dash array of a drawing as floats: '[ 6.48 3.24 ] 0' -> (6.48, 3.24); solid -> ()."""
    text = (d.get("dashes") or "[] 0").split("]")[0].strip("[ ")
    return tuple(float(v) for v in text.split()) if text else ()


def _same_dash(a: tuple, b: tuple) -> bool:
    return len(a) == len(b) and all(abs(x - y) <= 0.05 + 0.03 * max(x, y) for x, y in zip(a, b))


def figure_paths(page, box, margin: float = 1.0) -> list[dict]:
    """Stroked line/curve drawings lying inside box (plus margin); rectangles and fills dropped."""
    x0, y0, x1, y1 = box
    out = []
    for d in page.get_drawings():
        r = d["rect"]
        if r.x0 < x0 - margin or r.x1 > x1 + margin or r.y0 < y0 - margin or r.y1 > y1 + margin:
            continue
        if d.get("color") is None or any(it[0] not in ("l", "c") for it in d["items"]):
            continue
        out.append(d)
    return out


def separate_by_dash(paths: list[dict], min_items: int = 3, min_width: float = 0.6) -> list[dict]:
    """The figure's curves, one per legend sample, in legend order (top to bottom).

    A legend sample is a single horizontal segment drawn at a curve's stroke width; each curve
    is the one path (of at least min_items segments) with the sample's dash pattern. Without
    legend samples, the curves are returned in drawing order. Returns dicts with "dash",
    "points" (PDF points, sorted by x) and "sample" ((x1, y) of the legend line, or None).
    """
    curves = [d for d in paths if len(d["items"]) >= min_items and (d.get("width") or 0.0) >= min_width]
    samples = []
    for d in paths:
        if len(d["items"]) != 1 or d["items"][0][0] != "l":
            continue
        p, q = d["items"][0][1], d["items"][0][2]
        if abs(p.y - q.y) > 0.05 or not 8.0 < abs(q.x - p.x) < 60.0:
            continue
        if not any(abs((d.get("width") or 0.0) - (c.get("width") or 0.0)) < 0.05 for c in curves):
            continue   # a gridline or tick, not a legend sample
        samples.append((p.y, max(p.x, q.x), _dash(d)))
    if not samples:
        return [{"dash": _dash(c), "points": _points(c["items"]), "sample": None} for c in curves]
    out, used = [], set()
    for y, x1, dash in sorted(samples):
        match = [i for i, c in enumerate(curves) if _same_dash(_dash(c), dash)]
        if len(match) != 1:
            raise RuntimeError(f"legend dash {dash} matches {len(match)} curves")
        used.add(match[0])
        out.append({"dash": dash, "points": _points(curves[match[0]]["items"]), "sample": (x1, y)})
    if len(used) != len(curves):
        raise RuntimeError(f"{len(curves) - len(used)} curve(s) have no legend sample")
    return out


def legend_labels(page, curves: list[dict]) -> list[float]:
    """The number printed right of each curve's legend sample (e.g. '11 minutes' -> 11.0)."""
    words = page.get_text("words")
    out = []
    for c in curves:
        x1, y = c["sample"]
        near = [w for w in words if abs((w[1] + w[3]) / 2 - y) < 3.5 and x1 - 1 <= w[0] <= x1 + 25]
        if not near:
            raise RuntimeError(f"no legend text beside the sample at y {y:.1f}")
        m = re.search(r"\d+(?:\.\d+)?", min(near, key=lambda w: w[0])[4])
        if m is None:
            raise RuntimeError(f"no number in legend text beside the sample at y {y:.1f}")
        out.append(float(m.group()))
    return out


def calibrate(points: np.ndarray, x_ticks, y_ticks) -> np.ndarray:
    """PDF points -> axis values, from two (pt, value) ticks per axis; sorted by x value."""
    (xa, va), (xb, vb) = x_ticks
    (ya, wa), (yb, wb) = y_ticks
    out = to_axes(points, (xa, yb, xb, ya), (va, vb, wa, wb))
    return out[np.argsort(out[:, 0])]


def resample_common_axis(curves: list[np.ndarray], step: float) -> tuple[np.ndarray, list[np.ndarray]]:
    """One shared x grid (multiples of step) clipped to the overlap of all curves; y per curve."""
    lo = math.ceil(max(c[0, 0] for c in curves) / step - 1e-6) * step
    hi = math.floor(min(c[-1, 0] for c in curves) / step + 1e-6) * step
    n = int(round((hi - lo) / step)) + 1
    grid = np.round(lo + step * np.arange(n), 6)
    return grid, [np.interp(grid, c[:, 0], c[:, 1]) for c in curves]


# ----------------------------------------------------------------------------- figures

def trace_family(page, fam: dict) -> tuple[list[float], list[np.ndarray]]:
    """(minutes, curves in axis units), ordered by development time."""
    curves = separate_by_dash(figure_paths(page, fam["box"]))
    if "minutes" in fam:
        minutes = list(fam["minutes"])
        if len(curves) != len(minutes):
            raise RuntimeError(f"{fam['name']}: expected {len(minutes)} curve(s), found {len(curves)}")
    else:
        minutes = legend_labels(page, curves)
        if sorted(minutes) != list(fam["expect_minutes"]):
            raise RuntimeError(f"{fam['name']}: legend reads {minutes}, expected {fam['expect_minutes']}")
    axis = [calibrate(c["points"], fam["x_ticks"], fam["y_ticks"]) for c in curves]
    order = np.argsort(minutes)
    return [minutes[i] for i in order], [axis[i] for i in order]


def speed_point(log_h: np.ndarray, density: np.ndarray, base_fog: float) -> float:
    """log H where density first reaches base + fog + 0.10."""
    target = base_fog + SPEED_POINT_ABOVE_FOG
    i = int(np.argmax(density >= target))
    if density[i] < target or i == 0:
        raise RuntimeError("speed point outside the traced range")
    return float(np.interp(target, density[i - 1:i + 1], log_h[i - 1:i + 1]))


def window_gradient(log_h: np.ndarray, density: np.ndarray, base_fog: float) -> float | None:
    """Mean gradient from the speed point over CI_WINDOW log H (not Kodak's arc-method CI)."""
    x0 = speed_point(log_h, density, base_fog)
    if x0 + CI_WINDOW > log_h[-1]:
        return None
    return float((np.interp(x0 + CI_WINDOW, log_h, density) - (base_fog + SPEED_POINT_ABOVE_FOG)) / CI_WINDOW)


def trace_spectral(page, spec: dict) -> tuple[np.ndarray, np.ndarray | None, str]:
    """(upper curve, lower curve or None, note) in (nm, log sensitivity).

    Two-curve Kodak figures: sensitivity is the reciprocal of the exposure giving a density, so
    the upper curve is the lower density criterion (0.3 above fog / D-min). Any legend is read
    and checked against that.
    """
    curves = separate_by_dash(figure_paths(page, spec["box"]))
    axis = [calibrate(c["points"], spec["x_ticks"], spec["y_ticks"]) for c in curves]
    if spec.get("wedge"):
        if len(axis) != 1:
            raise RuntimeError(f"expected one wedge outline, found {len(axis)}")
        return axis[0], None, "wedge outline"
    if len(axis) != 2:
        raise RuntimeError(f"expected two spectral curves, found {len(axis)}")
    order = sorted(range(2), key=lambda i: -axis[i][:, 1].mean())
    note = "no legend; upper curve is D 0.3 above D-min by the sensitivity definition"
    if curves[0]["sample"] is not None:
        labels = legend_labels(page, curves)
        upper_label = labels[order[0]]
        note = (f"legend labels the upper curve D={upper_label:g}; "
                + ("consistent with the sensitivity definition" if upper_label < labels[order[1]]
                   else "this CONTRADICTS the sensitivity definition (lower criterion needs less exposure)"))
    return axis[order[0]], axis[order[1]], note


def resample_spectral(curve: np.ndarray) -> np.ndarray:
    lo = math.ceil(curve[0, 0] / SPECTRAL_STEP - 1e-3) * SPECTRAL_STEP
    hi = math.floor(curve[-1, 0] / SPECTRAL_STEP + 1e-3) * SPECTRAL_STEP
    nm = np.arange(lo, hi + 0.5 * SPECTRAL_STEP, SPECTRAL_STEP)
    return np.stack([nm, np.interp(nm, curve[:, 0], curve[:, 1])], axis=1)


def raster_wedge(grey: np.ndarray, x_values, y_values):
    """Trace a raster wedge spectrogram calibrated from its own frame and tick marks.

    The existing raster mode (reversal_datasheet_data.raster_trace) needs evenly spaced
    gridlines on both axes; this figure has a frame and outside tick marks only. Frame edges
    are the rows/columns that are mostly ink; ticks are the ink just outside the bottom and
    right edges; the outline is the median ink row of each column inside the frame.
    Returns ((nm, value) array, bx, by) with pixel = b[0] * value + b[1].
    """
    ink = grey < 128
    h, w = ink.shape

    def runs(mask):
        idx = np.where(mask)[0]
        return [g for g in np.split(idx, np.where(np.diff(idx) > 1)[0] + 1) if len(g)]

    rows = runs(ink.sum(axis=1) > 0.5 * w)
    cols = runs(ink.sum(axis=0) > 0.5 * h)
    top, bottom = rows[0][-1] + 1, rows[-1][0] - 1
    left, right = cols[0][-1] + 1, cols[-1][0] - 1
    xt = [float(g.mean()) for g in runs(ink[rows[-1][-1] + 2:rows[-1][-1] + 7, :].any(axis=0))]
    yt = [float(g.mean()) for g in runs(ink[:, cols[-1][-1] + 2:cols[-1][-1] + 7].any(axis=1))]
    if len(xt) != len(x_values) or len(yt) != len(y_values):
        raise RuntimeError(f"raster ticks: {len(xt)} x (want {len(x_values)}), {len(yt)} y (want {len(y_values)})")
    bx = np.polyfit(x_values, xt, 1)
    by = np.polyfit(y_values, yt, 1)
    pts = []
    for c in range(left + 2, right - 1):
        r = np.where(ink[top + 2:bottom - 1, c])[0]
        if len(r):
            pts.append(((c - bx[1]) / bx[0], (np.median(r) + top + 2 - by[1]) / by[0]))
    return np.array(pts), bx, by


# ----------------------------------------------------------------------------- output

def overlay(page, box, x_ticks, y_ticks, rows: list[tuple[str, np.ndarray]], path: str) -> None:
    """The figure with each row's sampled points drawn over it, labelled at its right end."""
    import fitz  # PyMuPDF
    (xa, va), (xb, vb) = x_ticks
    (ya, wa), (yb, wb) = y_ticks
    colours = [(0.85, 0, 0), (0, 0.55, 0), (0, 0, 0.9), (0.8, 0.4, 0), (0.6, 0, 0.6)]
    for k, (label, pts) in enumerate(rows):
        shape = page.new_shape()
        colour = colours[k % len(colours)]
        for x, y in pts:
            shape.draw_circle(fitz.Point(xa + (x - va) / (vb - va) * (xb - xa), ya + (y - wa) / (wb - wa) * (yb - ya)), 1.2)
        shape.finish(color=colour, width=0.5)
        shape.commit()
        x, y = pts[-1]
        page.insert_text(fitz.Point(xa + (x - va) / (vb - va) * (xb - xa) + 2, ya + (y - wa) / (wb - wa) * (yb - ya) + 2),
                         label, fontsize=5, color=colour)
    x0, y0, x1, y1 = box
    page.get_pixmap(dpi=150, clip=fitz.Rect(x0 - 35, y0 - 5, x1 + 25, y1 + 25)).save(path)


def fmt(values, digits: int = 3) -> str:
    return "[" + ", ".join(f"{v:.{digits}f}" for v in values) + "]"


def run(stock: str, pdf: str, outdir: str, raster_pdf: str | None) -> None:
    import fitz  # PyMuPDF

    sheet = SHEETS[stock]
    os.makedirs(outdir, exist_ok=True)
    doc = fitz.open(pdf)
    print(f"# {sheet['source']}")
    print(f"# {sheet['url']}")
    print("# Read from the PDF's vector paths by tools/bw_datasheet_data.py (manufacturer data unless marked).")
    block = None
    for fam in sheet["families"]:
        page = doc[fam["page"]]
        minutes, curves = trace_family(page, fam)
        shift = 0.0
        if fam.get("relative_axis"):
            # ISO 6 speed relation: the speed point (base + fog + 0.10) at log10(0.8 / speed).
            c = curves[0]
            fog = float(c[:, 1].min())
            x_sp = speed_point(c[:, 0], c[:, 1], fog)
            shift = math.log10(0.8 / sheet["speed_iso"]) - x_sp
            curves = [np.stack([cc[:, 0] + shift, cc[:, 1]], axis=1) for cc in curves]
            print(f"# Derived: relative axis shifted by {shift:+.3f} (speed point at relative log H {x_sp:.3f} "
                  f"placed at log10(0.8/{sheet['speed_iso']:g}) = {math.log10(0.8 / sheet['speed_iso']):.3f}).")
        log_h, rows = resample_common_axis(curves, LOG_H_STEP)
        fixed = []
        for i, r in enumerate(rows):
            mono = np.maximum.accumulate(r)
            fixed.append(float((mono - r).max()))
            rows[i] = mono
        normal = sheet["normal_minutes"]
        base_row = rows[int(np.argmin([abs(m - normal) for m in minutes]))]
        base_fog = float(base_row.min())
        name = f"{stock}_{fam['name']}.png"
        overlay(page, fam["box"], fam["x_ticks"], fam["y_ticks"],
                [(f"{m:g} min", np.stack([log_h - shift, r], axis=1)) for m, r in zip(minutes, rows)],
                os.path.join(outdir, name))
        print(f"# {fam['figure']}: {len(rows)} row(s) {minutes} min, log H {log_h[0]:.2f}..{log_h[-1]:.2f} "
              f"(overlap of all curves), overlay {name}")
        for m, r, fx in zip(minutes, rows, fixed):
            g = window_gradient(log_h, r, float(r.min()))
            sp = speed_point(log_h, r, float(r.min()))
            print(f"#   {m:g} min: D-min {r.min():.3f}, D at end {r[-1]:.3f}, speed point log H {sp:+.3f} "
                  f"(0.8/H = {0.8 / 10 ** sp:.0f}), window gradient "
                  + (f"{g:.3f}" if g is not None else "n/a (window beyond trace)")
                  + f", monotone fix {fx:.4f}")
        if fam["use"]:
            block = (log_h, minutes, rows, base_fog)
        else:
            print(f"# Evidence only ({fam['name']}), not in the block:")
            print(f"#   log_h: {fmt(log_h, 2)}")
            for m, r in zip(minutes, rows):
                print(f"#   {m:g} min: {fmt(r)}")

    log_h, minutes, rows, base_fog = block
    print("bw_negative_density:")
    print("  # log_h: absolute log10 lux-seconds" + (" (derived: relative axis anchored by speed)" if any(
        f.get("relative_axis") for f in sheet["families"]) else " (manufacturer axis)") + ".")
    print(f"  log_h: {fmt(log_h, 2)}")
    print(f"  development_minutes: {fmt(minutes, 2)}  # manufacturer (legend / caption)")
    print("  # density: diffuse density incl. base + fog, row-major (one row per development time); manufacturer curves.")
    print(f"  density: {fmt(np.concatenate(rows))}")
    print(f"  base_fog: {base_fog:.3f}  # manufacturer: lowest traced density of the curve nearest the normal time")
    print(f"  normal_minutes: {normal:g}  # manufacturer (processing table / caption)")
    push = sheet["push_minutes"]
    if push is None:
        print("  push_minutes: [null, null, null, null, null]  # TODO Task 8: inferred from Ilford's per-EI times")
    else:
        print("  push_minutes: [" + ", ".join("null" if p is None else f"{p:g}" for p in push)
              + "]  # stops -2..+2; manufacturer where set, null = not printed (pull: see data note)")
    print(f"  speed_iso: {sheet['speed_iso']:g}  # manufacturer (box speed)")
    print(f"  reference_developer: \"{sheet['reference_developer']}\"")
    print(f"  grey_weights_source: \"{sheet['grey_weights_source']}\"")

    spec = sheet["spectral"]
    page = doc[spec["page"]]
    upper, lower, note = trace_spectral(page, spec)
    up = resample_spectral(upper)
    rows_ov = [("wedge" if spec.get("wedge") else "upper", up)] + ([("lower", resample_spectral(lower))] if lower is not None else [])
    name = f"{stock}_spectral.png"
    overlay(page, spec["box"], spec["x_ticks"], spec["y_ticks"], rows_ov, os.path.join(outdir, name))
    print(f"# {spec['figure']}: {note}; overlay {name}")
    if spec.get("wedge"):
        print("# spectral: relative log sensitivity to 2850 K tungsten (the wedge outline height, axis as printed).")
    else:
        print("# spectral: log sensitivity (log10 of 1 / (erg/cm^2)), upper curve (0.3 above fog / D-min).")
    print("spectral: [" + ", ".join(f"[{nm:.0f}, {v:.3f}]" for nm, v in up) + "]")
    if lower is not None:
        print("# lower curve (1.0 above fog / D-min), evidence: ["
              + ", ".join(f"[{nm:.0f}, {v:.3f}]" for nm, v in resample_spectral(lower)) + "]")

    if raster_pdf is not None:
        rc = sheet["raster_check"]
        rdoc = fitz.open(raster_pdf)
        grey = page_image(rdoc, rdoc[rc["page"]], rc["image"])
        traced, bx, by = raster_wedge(grey, rc["x_values"], rc["y_values"])
        ras = resample_spectral(traced)
        common = np.intersect1d(ras[:, 0], up[:, 0])
        diff = np.interp(common, ras[:, 0], ras[:, 1]) - np.interp(common, up[:, 0], up[:, 1])
        name = f"{stock}_spectral_2018_raster_check.png"
        save_raster_overlay([(grey, bx, by, {"blue": ras, "red": up})], os.path.join(outdir, name))
        print(f"# Raster check, 2018 edition wedge ({rc['image'][0]}x{rc['image'][1]} image): {ras[0, 0]:.0f}..{ras[-1, 0]:.0f} nm; "
              f"against the 2004 vector trace over {common[0]:.0f}..{common[-1]:.0f} nm: mean |diff| "
              f"{np.abs(diff).mean():.3f}, max |diff| {np.abs(diff).max():.3f} at {common[np.argmax(np.abs(diff))]:.0f} nm; "
              f"overlay {name} (blue 2018 raster, red 2004 vector)")


# ----------------------------------------------------------------------------- inferred push

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# HP5 Plus push/pull rows are INFERRED, not data (spec: "HP5's push is inferred, and labelled so").
# Only one HP5 curve is published (ILFOTEC HC 1+31, 6 1/2 min). Per stop:
#   1. Ilford's time for that EI. Ilford HP5 Plus technical information, Nov 2018, p. 3 table,
#      35 mm and roll film, 20 C: ILFOTEC HC 1+31 EI 400/800/1600 = 6 1/2 / 9 1/2 / 14 min
#      (EI 3200 and pulls not printed); Kodak HC-110 Dilution B in the same table: 5 / 7 1/2 / 11.
#   2. A contrast-index ratio to normal from Kodak's Tri-X HC-110 (B) contrast-index curve
#      (F-4017 p. 9), read at Ilford's own HC-110 (B) time for the same EI. HC-110 is the Kodak
#      developer on that chart closest to ILFOTEC HC: both are liquid concentrates used here at
#      1+31, and Ilford lists HP5 in both at a near-constant time ratio (1.27-1.30). Reading the
#      ILFOTEC HC times straight off the HC-110 curve gives nearly the same +1 ratio but puts
#      +2 (14 min) past the printed curve (11.92 min), so Ilford's HC-110 equivalents are used.
#   3. Pulls (not printed): a push_minutes time only, no row. Target ratio 1.80 / (1.80 + 0.30 n),
#      the range rule used for Tri-X and T-Max 100; the HC-110 (B) time giving it, converted to
#      ILFOTEC HC minutes by Ilford's mean HC/HC-110 time ratio. The engine extrapolates there.
#   4. Push rows: HP5's normal curve with its above-fog density reshaped by the Tri-X family's
#      change between its normal (6 min) and most pushed (11 min) T-MAX developer rows (placed by
#      the normal speed point, so it carries the family's speed gain), scaled until the row's
#      window contrast index equals HP5's normal CI x the ratio.
# HC-110 (B) points: F-4017 p. 9 "Contrast Index Curves" (small tank, 20 C, diffuse visual),
# traced from the vector path (legend sample matched by dash pattern and stroke width 0.72;
# axis ticks 0 min at x 365.92, 25 min at x 519.58, CI 0.0 at y 258.48, 1.0 at y 104.73).
HC110_B_CI = ((3.25, 0.530), (3.668, 0.551), (4.022, 0.571), (4.328, 0.590), (4.594, 0.609),
              (4.831, 0.628), (5.052, 0.647), (5.269, 0.665), (5.492, 0.683), (5.729, 0.701),
              (5.983, 0.719), (6.251, 0.738), (6.531, 0.757), (6.821, 0.777), (7.12, 0.798),
              (7.425, 0.820), (7.735, 0.843), (8.051, 0.868), (8.388, 0.894), (8.766, 0.921),
              (9.204, 0.949), (9.719, 0.977), (10.33, 1.005), (11.058, 1.033), (11.92, 1.060))
PUSH_INFERENCE = {
    "hp5_plus": {
        "profile": "profiles/stocks/hp5_plus.yaml",
        "family_profile": "profiles/stocks/tri_x_400.yaml",
        "family_rows": (6.0, 11.0),
        "ei": (100, 200, 400, 800, 1600),               # stops -2..+2
        "reference_minutes": (None, None, 6.5, 9.5, 14.0),
        "kodak_equivalent_minutes": (None, None, 5.0, 7.5, 11.0),
        "ci_curve": HC110_B_CI,
        "scene_range": 1.80,                            # average scene 2.20 log less 0.40 flare
    },
}


def read_bw_block(path: str):
    """(log_h, minutes, rows, block) from a stock profile's bw_negative_density block."""
    import yaml
    with open(path, encoding="utf-8") as fh:
        blk = yaml.safe_load(fh)["bw_negative_density"]
    lh = np.asarray(blk["log_h"], dtype=float)
    minutes = [float(m) for m in blk["development_minutes"]]
    rows = np.asarray(blk["density"], dtype=float).reshape(len(minutes), len(lh))
    return lh, minutes, list(rows), blk


def push_shape(log_h: np.ndarray, normal: np.ndarray, pushed: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
    """The family's change in above-fog density, against log H relative to the normal speed point."""
    u = log_h - speed_point(log_h, normal, float(normal.min()))
    return u, (pushed - pushed.min()) - (normal - normal.min())


def infer_row(log_h: np.ndarray, normal: np.ndarray, shape, target_ci: float):
    """normal + a * shape (above fog, placed by the normal speed point), a solved for target_ci.

    Returns (row, a, monotone fix). The shape is held flat beyond its own range.
    """
    fog = float(normal.min())
    u = log_h - speed_point(log_h, normal, fog)
    p = np.interp(u, shape[0], shape[1])
    base = normal - fog

    def build(a):
        r = base + a * p
        mono = np.maximum.accumulate(np.maximum(r, 0.0))
        return fog + mono, float((mono - r).max())

    def ci(a):
        # A row too flat to rise 0.1 above fog, or (a < 0) whose window leaves the table, counts
        # as flatter than any target; a steep row whose window leaves the table, as steeper.
        try:
            g = window_gradient(log_h, build(a)[0], fog)
        except RuntimeError:
            return 0.0
        if g is None:
            return 0.0 if a < 0 else math.inf
        return g

    lo, hi = -1.0, 3.0
    if not ci(lo) < target_ci < ci(hi):
        raise RuntimeError(f"target CI {target_ci:.3f} outside the reachable range")
    for _ in range(80):
        mid = 0.5 * (lo + hi)
        lo, hi = (mid, hi) if ci(mid) < target_ci else (lo, mid)
    a = 0.5 * (lo + hi)
    row, fix = build(a)
    return row, a, fix


def _curve_at(curve: np.ndarray, t: float) -> float:
    """Piecewise-linear value, extended linearly from the end segments."""
    x, y = curve[:, 0], curve[:, 1]
    if t < x[0]:
        return float(y[0] + (t - x[0]) * (y[1] - y[0]) / (x[1] - x[0]))
    if t > x[-1]:
        return float(y[-1] + (t - x[-1]) * (y[-1] - y[-2]) / (x[-1] - x[-2]))
    return float(np.interp(t, x, y))


def _time_for(curve: np.ndarray, ci: float) -> float:
    """Inverse of _curve_at for an increasing curve."""
    return _curve_at(curve[:, ::-1], ci)


def infer_push_rows(stock: str) -> dict:
    cfg = PUSH_INFERENCE[stock]
    lh, minutes, rows, blk = read_bw_block(os.path.join(REPO, cfg["profile"]))
    normal_min = float(blk["normal_minutes"])
    normal = rows[minutes.index(normal_min)]
    ci_normal = window_gradient(lh, normal, float(normal.min()))
    flh, fmin, frows, _ = read_bw_block(os.path.join(REPO, cfg["family_profile"]))
    n0, n1 = cfg["family_rows"]
    shape = push_shape(flh, frows[fmin.index(n0)], frows[fmin.index(n1)])
    curve = np.asarray(cfg["ci_curve"], dtype=float)
    ref, kod = cfg["reference_minutes"], cfg["kodak_equivalent_minutes"]
    known = [(r, k) for r, k in zip(ref, kod) if r is not None]
    time_ratio = float(np.mean([r / k for r, k in known]))
    k_normal = kod[ref.index(normal_min)]
    ci_k_normal = _curve_at(curve, k_normal)
    out = []
    for stop, ei, r_min, k_min in zip(range(-2, 3), cfg["ei"], ref, kod):
        if r_min is not None:
            ratio = _curve_at(curve, k_min) / ci_k_normal
            kind = "inferred (Ilford time; Tri-X HC-110 (B) contrast ratio)"
            if k_min > curve[-1, 0] or k_min < curve[0, 0]:
                kind += "; chart extended"
        else:
            ratio = cfg["scene_range"] / (cfg["scene_range"] - 0.30 * stop)
            k_min = _time_for(curve, ratio * ci_k_normal)
            r_min = k_min * time_ratio
            kind = "inferred (time derived: range rule, HC-110 (B) chart"
            kind += " extended below its printed range)" if k_min < curve[0, 0] else ")"
        target = ci_normal * ratio
        rec = {"stop": stop, "ei": ei, "minutes": round(float(r_min), 2), "kodak_minutes": float(k_min),
               "ratio": ratio, "target_ci": target, "kind": kind}
        if stop == 0:
            rec.update(row=normal.copy(), a=0.0, fix=0.0, kind="manufacturer (traced curve)")
        elif stop > 0:
            rec["row"], rec["a"], rec["fix"] = infer_row(lh, normal, shape, target)
        else:
            # No row: the Tri-X family holds only longer development (shape scale 0..1), and a
            # negative scale strips HP5's toe (about 2.5 stops of speed at -2). The engine
            # extrapolates below the first row by its contrast-index trend, capped, as it does
            # for Tri-X and T-Max 100 pulls.
            rec["row"] = None
        if rec["row"] is not None:
            rec["ci"] = window_gradient(lh, rec["row"], float(rec["row"].min()))
        out.append(rec)
    rows_out = [r for r in out if r["row"] is not None]
    return {"log_h": lh, "push_minutes": [r["minutes"] for r in out], "minutes": [r["minutes"] for r in rows_out],
            "rows": rows_out, "all": out, "ci_normal": ci_normal, "time_ratio": time_ratio, "family": (n0, n1)}


def infer_push(stock: str) -> None:
    res = infer_push_rows(stock)
    cfg = PUSH_INFERENCE[stock]
    print(f"# INFERRED push/pull rows for {stock} by tools/bw_datasheet_data.py infer-push (not data).")
    print(f"# Normal curve window CI {res['ci_normal']:.3f}; shape = {cfg['family_profile']} rows "
          f"{res['family'][0]:g} -> {res['family'][1]:g} min (above-fog change, by speed point);")
    print(f"# ratio = Tri-X HC-110 (B) CI at Ilford's HC-110 (B) time / at its normal time (F-4017 p. 9); "
          f"pull minutes = HC-110 (B) time x {res['time_ratio']:.3f} (Ilford's mean HC/HC-110 ratio).")
    for r in res["all"]:
        head = (f"#   stop {r['stop']:+d} (EI {r['ei']}): {r['minutes']:.2f} min (HC-110 B {r['kodak_minutes']:.2f}), "
                f"ratio {r['ratio']:.3f}, target CI {r['target_ci']:.3f}")
        if r["row"] is None:
            print(head + f": no row, engine extrapolation (capped); {r['kind']}")
        else:
            print(head + f", row CI {r['ci']:.3f}, shape scale {r['a']:+.3f}, monotone fix {r['fix']:.4f}: {r['kind']}")
    print(f"  development_minutes: {fmt(res['minutes'], 2)}")
    print(f"  density: {fmt(np.concatenate([r['row'] for r in res['rows']]))}")
    print(f"  push_minutes: {fmt(res['push_minutes'], 2)}")


def _self_test() -> None:
    import fitz  # PyMuPDF

    # Synthetic figure: frame 100..400 x 100..400 pt; log H -4..1 over x, D 0..4 over y.
    x_ticks, y_ticks = ((100.0, -4.0), (400.0, 1.0)), ((400.0, 0.0), (100.0, 4.0))

    def to_pt(lh, d):
        return 100.0 + (lh + 4.0) * 60.0, 400.0 - d * 75.0

    def density(k, lh):   # three toe-and-straight-line curves, contrast rising with k
        return 0.3 + (0.45 + 0.15 * k) * np.log1p(np.exp((lh + 2.8) * 2.2)) / 2.2

    extents = [(-3.40, 0.30), (-3.20, 0.45), (-3.50, 0.20)]
    dashes = ["[] 0", "[6 3] 0", "[2 2] 0"]
    legend = [1, 2, 0]   # legend order, top to bottom, as indices into the curves above
    doc = fitz.open()
    page = doc.new_page(width=500, height=500)
    shape = page.new_shape()
    shape.draw_rect(fitz.Rect(100, 100, 400, 400))
    shape.finish(color=(0, 0, 0), width=0.4)
    for k, (lo, hi) in enumerate(extents):
        lh = np.linspace(lo, hi, 120)
        pts = [fitz.Point(*to_pt(a, b)) for a, b in zip(lh, density(k, lh))]
        shape.draw_polyline(pts)
        shape.finish(color=(0, 0, 0), width=0.72, dashes=dashes[k], closePath=False)
    for row, k in enumerate(legend):
        y = 130.0 + 9.0 * row
        shape.draw_line(fitz.Point(120, y), fitz.Point(150, y))
        shape.finish(color=(0, 0, 0), width=0.72, dashes=dashes[k], closePath=False)
    shape.commit()
    for row, k in enumerate(legend):
        page.insert_text(fitz.Point(155, 130.0 + 9.0 * row + 2.5), f"{6 + 2 * k} minutes", fontsize=7)

    box = (100.0, 100.0, 400.0, 400.0)
    curves = separate_by_dash(figure_paths(page, box))
    assert len(curves) == 3, f"expected 3 curves, got {len(curves)}"
    labels = legend_labels(page, curves)
    assert labels == [6 + 2 * k for k in legend], f"legend labels {labels}"
    axis = [calibrate(c["points"], x_ticks, y_ticks) for c in curves]
    for c, k in zip(axis, legend):
        lo, hi = extents[k]
        assert abs(c[0, 0] - lo) < 0.01 and abs(c[-1, 0] - hi) < 0.01, f"curve {k} extent {c[0, 0]}..{c[-1, 0]}"

    grid, rows = resample_common_axis(axis, step=0.05)
    assert abs(grid[0] - (-3.20)) < 1e-9 and abs(grid[-1] - 0.20) < 1e-9, f"grid {grid[0]}..{grid[-1]}"
    assert np.allclose(np.diff(grid), 0.05), "grid step"
    for row, k in zip(rows, legend):
        err = np.abs(row - density(k, grid)).max()
        assert err < 0.005, f"curve {k} resampled density off by {err:.4f}"
    _infer_self_test()
    print("self-test passed")


def _infer_self_test() -> None:
    """infer-push checks on the repo's Tri-X data and the HP5 rows it infers."""
    lh, minutes, rows, _ = read_bw_block(os.path.join(REPO, "profiles/stocks/tri_x_400.yaml"))
    normal = rows[minutes.index(6.0)]
    shape = push_shape(lh, normal, rows[minutes.index(11.0)])
    # Kodak's +1 for Tri-X (EI 800) is the normal time, so its row is the normal row.
    same, a, _ = infer_row(lh, normal, shape, window_gradient(lh, normal, float(normal.min())))
    assert abs(a) < 1e-3 and np.abs(same - normal).max() < 1e-3, f"identity: a {a:.4f}"
    # Held out: the published 7- and 9-min rows, inferred from the 6-min row with the 6 -> 11 shape.
    for m in (7.0, 9.0):
        pub = rows[minutes.index(m)]
        got, _, _ = infer_row(lh, normal, shape, window_gradient(lh, pub, float(pub.min())))
        err = np.abs((got - got.min()) - (pub - pub.min())).max()
        assert err < 0.03, f"Tri-X {m:g} min inferred above-fog density off by {err:.4f}"
    # HP5 rows: monotone in log H, ordered by push, contrast index rising with push.
    res = infer_push_rows("hp5_plus")
    out = np.array([r["row"] for r in res["rows"]])
    assert len(out) == 3 and np.all(np.diff(out, axis=1) >= 0.0), "inferred rows must not fall with exposure"
    assert np.all(np.diff(out, axis=0) >= -1e-9), "inferred rows must be ordered by push"
    cis = [r["ci"] for r in res["rows"]]
    assert all(b > a for a, b in zip(cis, cis[1:])), f"contrast index must rise with push: {cis}"
    assert all(b > a for a, b in zip(res["minutes"], res["minutes"][1:])), "minutes must increase"
    pm = res["push_minutes"]
    assert len(pm) == 5 and all(b > a for a, b in zip(pm, pm[1:])), f"push minutes must rise: {pm}"


def main() -> None:
    sys.stdout.reconfigure(encoding="utf-8")
    args = sys.argv[1:]
    if args == ["--self-test"]:
        _self_test()
        return
    if len(args) == 2 and args[0] == "infer-push" and args[1] in PUSH_INFERENCE:
        infer_push(args[1])
        return
    raster_pdf = None
    if "--raster-check" in args:
        i = args.index("--raster-check")
        raster_pdf = args[i + 1]
        del args[i:i + 2]
    if len(args) != 3 or args[0] not in SHEETS:
        raise SystemExit(__doc__)
    run(args[0], args[1], args[2], raster_pdf)


if __name__ == "__main__":
    main()
