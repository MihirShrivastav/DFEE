"""Digitise Kodak VISION Color Print Film 2383 data for the density print model.

Source: Kodak publication H-1-2383t (revised 3-22), "KODAK VISION Color Print Film
2383 / 3383" data sheet:
https://www.kodak.com/content/products-brochures/Film/KODAK-VISION-Color-Print-Film-2383-3383-data-sheet.pdf

What it produces (printed as a YAML block for profiles/print_stocks/kodak_2383.yaml):
- density.log_h / red / green / blue: Status A integral density against relative
  log10 exposure, traced from the Sensitometric Curves figure (page 4). The figure's
  frame spans exactly log E -3.0..3.0 and density 0..6.0, which calibrates the trace.
- density.lad: Kodak LAD aim for 2383, Status A 1.09/1.06/1.03 (Kodak H-61b).
- density.crosstalk: 3x3, row = Status A channel (R, G, B), column = dye (cyan,
  magenta, yellow). Each column is the dye's Status A band density divided by its
  density in its own band, so the diagonal is 1. Band densities use the ISO 5-3
  Status A log spectral products and dye curves read from the Spectral Dye Density
  figure (page 5).

Usage (research venv python, PyMuPDF installed):
    python -I tools/print_2383_data.py PATH/TO/data-sheet.pdf
"""
from __future__ import annotations

import sys

import numpy as np

# Frame of the Sensitometric Curves plot in the page-4 clip rendered at 300 dpi
# (clip in PDF points: x 40..300, y 60..300). Found from the frame's long dark lines.
FRAME_LEFT, FRAME_RIGHT, FRAME_TOP, FRAME_BOTTOM = 123.5, 891.5, 75.5, 845.5
LOG_E_MIN, LOG_E_MAX, DENSITY_MAX_AXIS = -3.0, 3.0, 6.0

# Read from the figure's flat toe and top plateau (line centres, +/-0.02).
D_MIN = {"red": 0.06, "green": 0.06, "blue": 0.10}
D_MAX = 4.11

LAD = [1.09, 1.06, 1.03]

# ISO 5-3:1984 table 3, Status A log10 spectral products (peak normalised to 5.000).
STATUS_A = {
    "blue": dict(zip(range(410, 500, 10), [3.602, 4.819, 5.000, 4.912, 4.620, 4.040, 2.989, 1.566, 0.165])),
    "green": dict(zip(range(500, 600, 10), [1.650, 3.822, 4.782, 5.000, 4.906, 4.644, 4.221, 3.609, 2.766, 1.579])),
    "red": dict(zip(range(590, 750, 10), [2.568, 4.638, 5.000, 4.871, 4.604, 4.286, 3.900, 3.551, 3.165,
                                         2.776, 2.383, 1.970, 1.551, 1.141, 0.741, 0.341])),
}

# Spectral dye density, read by eye from the H-1-2383t figure at 10 nm (+/-0.05).
WAVELENGTHS = list(range(400, 750, 10))
DYES = {
    "cyan": [0.06] * 15 + [0.05, 0.10, 0.18, 0.30, 0.48, 0.62, 0.75, 0.86, 0.94, 1.00, 1.08, 1.13, 1.16, 1.17,
                           1.15, 1.07, 0.95, 0.80, 0.62, 0.48],
    "magenta": [0.10, 0.08, 0.06, 0.05, 0.05, 0.05, 0.06, 0.08, 0.15, 0.28, 0.45, 0.62, 0.78, 0.86, 0.87, 0.78,
                0.62, 0.45, 0.30, 0.18, 0.10, 0.06, 0.04, 0.03, 0.02] + [0.01] * 10,
    "yellow": [0.20, 0.35, 0.55, 0.72, 0.80, 0.79, 0.70, 0.55, 0.40, 0.25, 0.14, 0.07, 0.04, 0.02] + [0.01] * 21,
}


def trace_curves(pdf_path: str) -> dict[str, list[tuple[float, float]]]:
    """Return (density, log E) pairs per channel, tracking each curve from D = 2.0."""
    import fitz  # PyMuPDF

    page = fitz.open(pdf_path)[3]
    pix = page.get_pixmap(dpi=300, clip=fitz.Rect(40, 60, 300, 300))
    image = np.frombuffer(pix.samples, dtype=np.uint8).reshape(pix.height, pix.width, pix.n)[..., :3].mean(axis=2)
    dark = image < 140

    def x_to_log_e(x: float) -> float:
        return LOG_E_MIN + (LOG_E_MAX - LOG_E_MIN) * (x - FRAME_LEFT) / (FRAME_RIGHT - FRAME_LEFT)

    def density_to_y(d: float) -> float:
        return FRAME_BOTTOM - (FRAME_BOTTOM - FRAME_TOP) * d / DENSITY_MAX_AXIS

    def centres(y: float) -> list[float]:
        row = dark[int(round(y)), int(FRAME_LEFT) + 4:int(FRAME_RIGHT) - 3]
        found, i = [], 0
        while i < len(row):
            if row[i]:
                j = i
                while j < len(row) and row[j]:
                    j += 1
                if j - i <= 14:  # curve strokes; wider runs are text
                    found.append(FRAME_LEFT + 4 + (i + j - 1) / 2)
                i = j
            else:
                i += 1
        return found

    start = 2.0
    first = centres(density_to_y(start))
    if len(first) != 3:
        raise RuntimeError(f"expected three curves at D=2.0, found {len(first)}")
    # Left to right at D = 2.0: blue, green, red (the blue-sensitive layer is fastest).
    tracks = {name: {start: x} for name, x in zip(("blue", "green", "red"), first)}
    for step in (+0.01, -0.01):
        previous = {name: tracks[name][start] for name in tracks}
        d = start
        while True:
            d = round(d + step, 3)
            if d > 4.05 or d < 0.15:
                break
            candidates = centres(density_to_y(d))
            for name in tracks:
                if not candidates:
                    continue
                best = min(candidates, key=lambda x: abs(x - previous[name]))
                if abs(best - previous[name]) < 25:
                    tracks[name][d] = best
                    previous[name] = best
    return {name: [(d, x_to_log_e(tracks[name][d])) for d in sorted(tracks[name])] for name in tracks}


def build_table(points: list[tuple[float, float]], d_min: float, grid: np.ndarray) -> np.ndarray:
    """Density on the log E grid: traced core, exponential toe and shoulder matched in slope."""
    d = np.array([p[0] for p in points if 0.25 <= p[0] <= 3.9])
    e = np.maximum.accumulate(np.array([p[1] for p in points if 0.25 <= p[0] <= 3.9]))
    e_lo, d_lo = e[0], d[0]
    e_hi, d_hi = e[-1], d[-1]
    k = min(15, len(d) - 1)
    slope_lo = (d[k] - d[0]) / max(e[k] - e[0], 1e-3)
    slope_hi = (d[-1] - d[-1 - k]) / max(e[-1] - e[-1 - k], 1e-3)
    out = np.empty_like(grid)
    for i, x in enumerate(grid):
        if x < e_lo:
            out[i] = d_min + (d_lo - d_min) * np.exp(slope_lo * (x - e_lo) / (d_lo - d_min))
        elif x > e_hi:
            out[i] = D_MAX - (D_MAX - d_hi) * np.exp(-slope_hi * (x - e_hi) / (D_MAX - d_hi))
        else:
            out[i] = np.interp(x, e, d)
    return np.maximum.accumulate(out)


def band_density(dye: list[float], band: dict[int, float]) -> float:
    weights = np.array([10.0 ** (band.get(w, -99.0) - 5.0) for w in WAVELENGTHS])
    transmission = 10.0 ** (-np.array(dye))
    return float(-np.log10((weights * transmission).sum() / weights.sum()))


def crosstalk() -> list[list[float]]:
    own = {"cyan": "red", "magenta": "green", "yellow": "blue"}
    matrix = []
    for channel in ("red", "green", "blue"):
        row = []
        for dye in ("cyan", "magenta", "yellow"):
            row.append(band_density(DYES[dye], STATUS_A[channel]) / band_density(DYES[dye], STATUS_A[own[dye]]))
        matrix.append(row)
    return matrix


def main() -> None:
    traced = trace_curves(sys.argv[1])
    grid = np.round(np.arange(-1.0, 2.61, 0.1), 2)
    tables = {name: build_table(traced[name], D_MIN[name], grid) for name in ("red", "green", "blue")}
    matrix = crosstalk()

    def fmt(values) -> str:
        return "[" + ", ".join(f"{v:.3f}" for v in values) + "]"

    print("density:")
    print("  # Kodak H-1-2383t, Status A integral density against relative log10 exposure")
    print("  # (traced by tools/print_2383_data.py; see docs/film-look-development/kodak-2383-print-data.md).")
    print(f"  log_h: {fmt(grid)}")
    for name in ("red", "green", "blue"):
        print(f"  {name}: {fmt(tables[name])}")
    print(f"  lad: {fmt(LAD)}")
    print("  # Status A channel rows (R, G, B) x dye columns (C, M, Y); diagonal 1.")
    print(f"  crosstalk: {fmt([v for row in matrix for v in row])}")
    for name in ("red", "green", "blue"):
        core = [(d, e) for d, e in traced[name] if d in (0.5, 1.0, 2.0, 3.0)]
        print(f"# traced {name}: " + ", ".join(f"D{d:.1f}@{e:+.3f}" for d, e in core))


if __name__ == "__main__":
    main()
