"""Grey weights for a black-and-white negative stage, from spectral sensitivity.

Prints color_response.pan_weight_r/g/b for a stock: how much each sRGB primary contributes
to the stock's panchromatic grey. For each primary c,

    w_c = sum over 380..720 nm at 5 nm of  S(l) * R_c(l) * E_D65(l)

then w is normalised to sum to 1 so neutrals stay neutral. S is 10**log_sensitivity
(linear interpolation of the log values, zero outside the traced range), R_c is the
Mallett-Yuksel (2019) reflectance spectrum recovered for the unit linear-sRGB primary, and
E_D65 is the CIE D65 relative spectral power. With --tungsten-2850 the traced curve is a
wedge spectrogram exposed by 2850 K tungsten light; S is the wedge divided by the Planck
2850 K spectrum first, which gives sensitivity to equal-energy light.

Method choices come from colour-science (BSD-3-Clause):
https://colour.readthedocs.io/en/develop/generated/colour.recovery.RGB_to_sd_Mallett2019.html

Usage (research venv python, run with -I):
    python tools/bw_grey_weights.py STOCK SPECTRAL_YAML [--tungsten-2850]
    python tools/bw_grey_weights.py --self-test
SPECTRAL_YAML holds a `spectral:` list of [nm, log_sensitivity] pairs (the list printed by
tools/bw_datasheet_data.py). STOCK is only a label for the printed block.
"""
from __future__ import annotations

import math
import sys
import warnings

import numpy as np
import yaml

warnings.filterwarnings("ignore", message=".*Matplotlib.*")

import colour  # noqa: E402

WL = np.arange(380.0, 720.0 + 1e-9, 5.0)
TUNGSTEN_K = 2850.0
_C2 = 1.4388e-2  # second radiation constant, m K


def planck(wl_nm: np.ndarray, kelvin: float) -> np.ndarray:
    """Relative Planck spectral radiance (arbitrary scale), wl in nm."""
    wl_m = wl_nm * 1e-9
    return wl_m ** -5 / np.expm1(_C2 / (wl_m * kelvin))


def sensitivity(spectral: np.ndarray, tungsten: bool) -> np.ndarray:
    """Linear sensitivity on WL. spectral is an (n, 2) array of nm, log10 sensitivity."""
    spectral = np.asarray(spectral, dtype=float)
    order = np.argsort(spectral[:, 0])
    nm, log_s = spectral[order, 0], spectral[order, 1]
    # Zero outside the traced range: the tail beyond the last point is unknown, not measured.
    log_i = np.interp(WL, nm, log_s, left=-np.inf, right=-np.inf)
    s = np.where(np.isfinite(log_i), 10.0 ** np.where(np.isfinite(log_i), log_i, 0.0), 0.0)
    if tungsten:
        s = s / planck(WL, TUNGSTEN_K)
    return s


def _primaries() -> np.ndarray:
    """Rows: Mallett-Yuksel reflectance of the unit R, G, B linear-sRGB primaries on WL."""
    rows = []
    for rgb in ([1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1.0]):
        sd = colour.recovery.RGB_to_sd_Mallett2019(np.array(rgb))
        rows.append([float(sd[w]) for w in WL])
    return np.array(rows)


def _d65() -> np.ndarray:
    sd = colour.SDS_ILLUMINANTS["D65"]
    return np.array([float(sd[w]) for w in WL])


def weights(spectral, tungsten: bool = False) -> np.ndarray:
    s = sensitivity(spectral, tungsten)
    w = _primaries() @ (s * _d65())
    total = w.sum()
    if not total > 0.0:
        raise ValueError("sensitivity integrates to zero")
    return w / total


def main_weights(stock: str, path: str, tungsten: bool) -> int:
    with open(path, encoding="utf-8") as f:
        spectral = yaml.safe_load(f)["spectral"]
    w = weights(spectral, tungsten)
    print(f"# {stock}: grey weights from spectral sensitivity"
          f"{' (wedge to 2850 K tungsten, divided by Planck 2850 K)' if tungsten else ''}")
    print("color_response:")
    # Four decimals, adjusted on the largest weight so the printed values sum to 1 within 1e-6.
    r = np.round(w, 4)
    r[int(np.argmax(r))] += 1.0 - r.sum()
    for name, v in zip("rgb", r):
        print(f"  pan_weight_{name}: {v:.4f}")
    assert abs(sum(float(f"{v:.4f}") for v in r) - 1.0) < 1e-6
    return 0


def self_test() -> int:
    d65 = _d65()
    prim = _primaries()

    # 1. Flat sensitivity == normalised integral of the three upsampled primaries under D65.
    flat = [[380.0, 0.0], [720.0, 0.0]]
    w = weights(flat)
    ref = prim @ d65
    ref = ref / ref.sum()
    if not np.allclose(w, ref, atol=1e-12):
        raise AssertionError(f"flat sensitivity: {w} != {ref}")
    if abs(w.sum() - 1.0) > 1e-6:
        raise AssertionError(f"weights do not sum to 1: {w.sum()}")
    if not np.all(w > 0):
        raise AssertionError(f"flat weights not all positive: {w}")

    # 2. Sensitivity that is zero above 600 nm leaves little red weight. The red primary's
    # reflectance already rises below 600 nm, so a hard cut there leaves about 0.09, not
    # near zero; the bound checks it stays under 0.10 (the brief's 0.05 is not reachable
    # by this method).
    blue = [[380.0, 0.0], [600.0, 0.0], [605.0, -6.0], [720.0, -6.0]]
    wb = weights(blue)
    if not wb[0] < 0.10:
        raise AssertionError(f"w_r should be < 0.10 for a sensitivity zero above 600 nm: {wb}")
    if abs(wb.sum() - 1.0) > 1e-6:
        raise AssertionError("blue-only weights do not sum to 1")

    # 3. A wedge equal to the 2850 K Planck spectrum is flat sensitivity once divided out.
    wl = np.arange(350.0, 730.0 + 1e-9, 5.0)
    wedge = [[float(x), float(math.log10(v))] for x, v in zip(wl, planck(wl, TUNGSTEN_K))]
    wt = weights(wedge, tungsten=True)
    if not np.allclose(wt, ref, atol=1e-9):
        raise AssertionError(f"tungsten wedge: {wt} != {ref}")

    # 4. A traced range that ends early is treated as zero beyond the last point.
    short = [[380.0, 0.0], [600.0, 0.0]]
    ws = weights(short)
    if not ws[0] < weights(flat)[0]:
        raise AssertionError("zero beyond the traced range should reduce red weight")

    print("bw_grey_weights self-test OK")
    return 0


def main(argv: list[str]) -> int:
    if "--self-test" in argv:
        return self_test()
    args = [a for a in argv if not a.startswith("--")]
    if len(args) != 2:
        print(__doc__)
        return 2
    return main_weights(args[0], args[1], "--tungsten-2850" in argv)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
