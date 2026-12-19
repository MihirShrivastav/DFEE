"""Reversal-film reference corpora (Kodachrome 64, Velvia 100, Provia 100F, Astia 100F, Velvia 50, Kodachrome 25, Ektachrome E100): provenance register and colour metrics.

The same measure() is used for reference scans and for FilmLab renders, so the two can be
compared family by family (docs/superpowers/specs/2026-12-12-reversal-pipeline-design.md).
References are studied and measured only: no reference image is committed or shipped.

Commands (python with numpy and Pillow; run from a scratch directory, the downloads are
untrusted data):
    python tools/reversal_reference_metrics.py --self-test
    python tools/reversal_reference_metrics.py register [--stock STOCK] OUT_REGISTER.json
        Builds the provenance register (licence, author, date, source URL) from Wikimedia Commons
        files, and for Velvia 100 also Openverse's Creative Commons Flickr index, whose text or
        tags name the film and none of the excluded films/processes (FILMS). Default stock:
        kodachrome_64.
    python tools/reversal_reference_metrics.py corpus [--stock STOCK] REGISTER.json WORK_DIR OUT_METRICS.json
        Fetches each register item's 800 px rendition into WORK_DIR, measures it, writes
        per-item metrics and corpus aggregates, keeps at most 12 small crops in
        WORK_DIR/crops and deletes the rest.
    python tools/reversal_reference_metrics.py measure IMAGE [IMAGE ...]
        Prints the metrics of local images (renders), as JSON.
    python tools/reversal_reference_metrics.py measure --stock STOCK --mono REGISTER.json WORK_DIR [OUT.json]
        Black-and-white stocks (tri_x_400, tmax_100, hp5_plus): monochrome tone metrics on OKLab L per
        image (black_p1/p5, hi_p95/p99, top_decile_sep, mid_slope_25_75, local_gradient, band_occupancy[5],
        shadow_gradient_energy, residual_chroma) and their median/IQR aggregates. Pushed frames
        are aggregated apart, red/orange-filter frames are left out of the main aggregate, and frames whose
        residual_chroma exceeds MONO_RESIDUAL_MAX are dropped as not black and white. OUT defaults to
        docs/film-look-development/STOCK-reference-metrics.json. `corpus --stock STOCK` does the same.
    python tools/reversal_reference_metrics.py measure --mono IMAGE [IMAGE ...]
        Prints the monochrome tone metrics of local images (renders), as JSON.

Families (OKLCH, documented here because the guide's failure criteria are phrased in them):
- neutral: C < 0.02 (excluded from the families; used for the cast);
- skin: hue 35-80 deg, C 0.03-0.13, L 0.45-0.88 (checked before the hue sectors);
- earth: hue 35-100 deg, C 0.02-0.09, L < 0.45;
- hue sectors on the rest: red 0-35 and 345-360, orange 35-70, yellow 70-110,
  green 110-170, cyan 170-220, blue 220-290, purple 290-345.
"""
from __future__ import annotations

import io
import json
import os
import re
import sys
import time
import urllib.parse
import urllib.request

import numpy as np

USER_AGENT = "FilmLabResearch/0.1 (colour reference study)"
FAMILIES = ("red", "orange", "yellow", "green", "cyan", "blue", "purple", "skin", "earth")
SECTORS = (("red", 0, 35), ("orange", 35, 70), ("yellow", 70, 110), ("green", 110, 170), ("cyan", 170, 220),
           ("blue", 220, 290), ("purple", 290, 345), ("red", 345, 360.01))


def srgb_to_oklab(rgb8: np.ndarray) -> np.ndarray:
    c = rgb8.reshape(-1, 3).astype(np.float64) / 255.0
    lin = np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
    m1 = np.array([[0.4122214708, 0.5363325363, 0.0514459929],
                   [0.2119034982, 0.6806995451, 0.1073969566],
                   [0.0883024619, 0.2817188376, 0.6299787005]])
    m2 = np.array([[0.2104542553, 0.7936177850, -0.0040720468],
                   [1.9779984951, -2.4285922050, 0.4505937099],
                   [0.0259040371, 0.7827717662, -0.8086757660]])
    lms = np.cbrt(lin @ m1.T)
    return lms @ m2.T


def _pct(v: np.ndarray, q: float) -> float:
    return float(np.percentile(v, q)) if v.size else float("nan")


def measure(rgb: np.ndarray) -> dict:
    """Colour metrics of an sRGB 8-bit image (H x W x 3)."""
    lab = srgb_to_oklab(rgb[..., :3])
    L, a, b = lab[:, 0], lab[:, 1], lab[:, 2]
    C = np.hypot(a, b)
    h = (np.degrees(np.arctan2(b, a)) + 360.0) % 360.0
    n = L.size
    neutral = C < 0.02
    labels = np.full(n, "", dtype=object)
    skin = ~neutral & (h >= 35) & (h < 80) & (C >= 0.03) & (C <= 0.13) & (L >= 0.45) & (L <= 0.88)
    earth = ~neutral & ~skin & (h >= 35) & (h < 100) & (C <= 0.09) & (L < 0.45)
    labels[skin] = "skin"
    labels[earth] = "earth"
    rest = ~neutral & ~skin & ~earth
    for name, lo, hi in SECTORS:
        labels[rest & (h >= lo) & (h < hi)] = name
    families = {}
    for name in FAMILIES:
        sel = labels == name
        families[name] = {
            "share": float(sel.sum()) / n,
            "c10": _pct(C[sel], 10), "c50": _pct(C[sel], 50), "c90": _pct(C[sel], 90),
            "l10": _pct(L[sel], 10), "l50": _pct(L[sel], 50), "l90": _pct(L[sel], 90),
        }
    cast = {}
    for zone, sel in (("shadows", L < 0.35), ("mid", (L >= 0.35) & (L <= 0.75)), ("highlights", L > 0.75)):
        s = neutral & sel
        cast[zone] = [float(np.median(a[s])), float(np.median(b[s]))] if s.sum() >= 20 else None
    darkest = np.sort(L)[: max(1, n // 20)]
    rolloff = {}
    for lo in (0.75, 0.80, 0.85, 0.90):
        s = (L >= lo) & (L < lo + 0.05)
        rolloff[f"{lo:.2f}"] = float(np.median(C[s])) if s.sum() >= 20 else None
    return {
        "families": families,
        "neutral_share": float(neutral.sum()) / n,
        "neutral_cast": cast,
        "shadow_depth_l": float(np.median(darkest)),
        "highlight_chroma_by_l": rolloff,
        "l_percentiles": {str(q): _pct(L, q) for q in (1, 5, 50, 95, 99)},
    }


def self_test() -> None:
    # Quadrants of known colours (sRGB 8-bit): saturated red, a skin tone, a sky blue, mid grey.
    img = np.zeros((40, 40, 3), np.uint8)
    img[:20, :20] = (200, 30, 40)
    img[:20, 20:] = (225, 172, 140)
    img[20:, :20] = (70, 130, 210)
    img[20:, 20:] = (119, 119, 119)
    m = measure(img)
    fam = m["families"]
    assert abs(fam["red"]["share"] - 0.25) < 0.01, fam["red"]
    assert abs(fam["skin"]["share"] - 0.25) < 0.01, fam["skin"]
    assert abs(fam["blue"]["share"] - 0.25) < 0.01, fam["blue"]
    assert abs(m["neutral_share"] - 0.25) < 0.01, m["neutral_share"]
    assert fam["red"]["c50"] > fam["skin"]["c50"] > 0.03
    assert abs(fam["skin"]["l50"] - 0.80) < 0.03, fam["skin"]["l50"]
    assert abs(m["neutral_cast"]["mid"][0]) < 0.003 and abs(m["neutral_cast"]["mid"][1]) < 0.003
    assert 0.0 <= m["shadow_depth_l"] < 0.6

    # Velvia 100 corpus filter, Flickr id parsing and cross-source de-duplication.
    v = FILMS["velvia_100"]
    assert eligible({"title": "Velvia Badlands (Velvia 100)", "tags": ["645"]}, v)
    assert eligible({"title": "GF670W+ RVP100", "tags": []}, v)
    assert not eligible({"title": "Morning, Velvia 100F", "tags": []}, v)
    assert not eligible({"title": "Velvia 100 xpro", "tags": ["crossprocessed"]}, v)
    assert not eligible({"title": "Lake", "tags": ["velvia50", "velvia 100"]}, v)
    assert eligible({"title": "Pier, Velvia 100 f/8", "tags": []}, v)
    assert not eligible({"title": "Ostia Diana f Velvia 100 X-process", "tags": []}, v)
    assert not eligible({"title": "Velvia 100", "tags": ["xprocess", "lomography"]}, v)
    assert not eligible({"title": "Mill Valley, Velvia 100", "tags": ["kodakportra800"]}, v)
    assert not eligible({"title": "Damaged Fuji Velvia 100", "tags": ["expiredfilm"]}, v)
    # A following word that merely starts with f is not Velvia 100F; portrait is not Portra.
    assert eligible({"title": "Velvia 100 film", "tags": []}, v)
    assert eligible({"title": "Lake", "tags": ["velvia100", "fujifilm"]}, v)
    assert eligible({"title": "Portrait of Ann, Velvia 100", "tags": ["portrait"]}, v)
    assert eligible({"title": "Sebastian at Bastia, RVP100", "tags": []}, v)
    # Digital film emulations are not film.
    assert not eligible({"title": "Generic Fuji Velvia 100 - DXO PhotoLab", "tags": []}, v)
    assert not eligible({"title": "LR/ACR Preset: Fuji Velvia 100 at 80", "tags": ["lightroom"]}, v)
    assert not eligible({"title": "Rawtherapee film simulation fuji velvia 100", "tags": []}, v)
    assert eligible({"title": "Kodachrome 64 slide, Utah", "tags": []}, FILMS["kodachrome_64"])
    # Provia 100F: its names, and the Fuji digital cameras whose default film simulation is "Provia".
    p = FILMS["provia_100f"]
    assert eligible({"title": "Lake, Provia 100F", "tags": []}, p)
    assert eligible({"title": "Mamiya 7, RDP III", "tags": []}, p)
    assert eligible({"title": "Street", "tags": ["provia100f", "fujifilm"]}, p)
    assert eligible({"title": "Fuji Provia 100 slide", "tags": []}, p)
    assert eligible({"title": "Fujichrome Provia 100F (RDPIII)", "tags": ["portrait"]}, p)
    assert not eligible({"title": "Provia 400X sunset", "tags": []}, p)
    assert not eligible({"title": "Provia 100F", "tags": ["xpro"]}, p)
    assert not eligible({"title": "Provia 100F cross processed", "tags": []}, p)
    assert not eligible({"title": "X-T3, Provia 100 film simulation", "tags": []}, p)
    assert not eligible({"title": "Provia 100F", "tags": ["fujifilmxt2"]}, p)
    assert not eligible({"title": "Provia 100F", "tags": ["x100f"]}, p)
    assert not eligible({"title": "Provia 100F", "tags": ["velvia50"]}, p)
    assert not eligible({"title": "Provia 100F expired 2009", "tags": []}, p)
    assert not eligible({"title": "Provia 100 RDP II", "tags": []}, p)
    assert not eligible({"title": "Provia 100F", "tags": ["sooc", "jpeg"]}, p)
    a = FILMS["astia_100"]
    assert eligible({"title": "Beach, Astia 100F", "tags": []}, a)
    assert eligible({"title": "Mamiya 7, RAP100F", "tags": []}, a)
    assert eligible({"title": "Portrait", "tags": ["fujichrome astia", "slide"]}, a)
    assert eligible({"title": "Street", "tags": ["astia100f"]}, a)
    assert not eligible({"title": "Ostia Antica", "tags": ["velvia 100"]}, a)
    assert not eligible({"title": "Bastia harbour, Astia 100F", "tags": ["provia"]}, a)
    assert not eligible({"title": "X-T4 Astia film simulation", "tags": []}, a)
    assert not eligible({"title": "Astia/Soft", "tags": ["fujifilmxt3"]}, a)
    assert not eligible({"title": "Winter market / Fuji Astia Soft", "tags": ["fujiastiasoft"]}, a)
    assert not eligible({"title": "Astia 100F", "tags": ["xpro"]}, a)
    assert not eligible({"title": "Astia 100F", "tags": ["expired"]}, a)
    v50 = FILMS["velvia_50"]
    assert eligible({"title": "Monument Valley, Velvia 50", "tags": []}, v50)
    assert eligible({"title": "Mamiya 7, RVP50", "tags": []}, v50)
    assert eligible({"title": "Lake", "tags": ["velvia50", "4x5"]}, v50)
    assert not eligible({"title": "Velvia 100 at f/8", "tags": []}, v50)
    assert not eligible({"title": "Velvia 50", "tags": ["velvia100"]}, v50)
    assert not eligible({"title": "X-T3 Velvia 50 film simulation", "tags": []}, v50)
    assert not eligible({"title": "Velvia 50", "tags": ["fujifilmxt2"]}, v50)
    assert not eligible({"title": "Velvia 50 cross processed", "tags": []}, v50)
    assert not eligible({"title": "Velvia 500", "tags": []}, v50)
    assert not eligible({"title": "Taipei / RVP50", "tags": ["e6toc41"]}, v50)
    assert not eligible({"title": "Velvia 50 temple", "tags": ["instagramapp"]}, v50)
    e1 = FILMS["ektachrome_100"]
    assert eligible({"title": "Lisbon on Ektachrome E100", "tags": []}, e1)
    assert eligible({"title": "Coast", "tags": ["ektachromee100", "35mm"]}, e1)
    assert eligible({"title": "Bridge", "tags": ["kodak e100", "slide"]}, e1)
    assert eligible({"title": "Market", "tags": ["ektachrome100", "nikonf3"]}, e1)
    assert not eligible({"title": "Valley, Ektachrome E100VS", "tags": []}, e1)
    assert not eligible({"title": "Kodak E100G", "tags": []}, e1)
    assert not eligible({"title": "Dad 1978", "tags": ["ektachrome100"]}, e1)
    assert not eligible({"title": "Shot on Ektachrome 100D 7294", "tags": []}, e1)
    assert not eligible({"title": "Ektachrome 100 Plus", "tags": ["epp"]}, e1)
    assert not eligible({"title": "E100 xpro", "tags": ["ektachrome e100", "crossprocessed"]}, e1)
    assert not eligible({"title": "Passage", "tags": ["crossed", "ektachrome100"]}, e1)
    assert not eligible({"title": "Pier", "tags": ["ektachrome e100", "lightroom preset"]}, e1)
    assert not eligible({"title": "Fall", "tags": ["ektachrome e100", "x-t4", "recipe"]}, e1)
    k25 = FILMS["kodachrome_25"]
    assert eligible({"title": "Venice, Kodachrome 25", "tags": []}, k25)
    assert eligible({"title": "Street", "tags": ["kodachrome25", "slide"]}, k25)
    assert eligible({"title": "Canyon (PKM)", "tags": []}, k25)
    assert not eligible({"title": "Kodachrome 64 slide", "tags": ["kodachrome 25"]}, k25)
    assert not eligible({"title": "Kodachrome 25 preset", "tags": ["lightroom"]}, k25)
    assert not eligible({"title": "Kodachrome 25", "tags": ["faded"]}, k25)
    assert not eligible({"title": "Kodachrome 250 years", "tags": []}, k25)
    assert not eligible({"title": "Glasvasen", "tags": ["d750", "gmic", "kodachrome25"]}, k25)
    assert not eligible({"title": "Sunrise", "tags": ["alienskin", "kodachrome25"]}, k25)
    assert not eligible({"title": "balcony views", "tags": ["kodachrome25", "panasonicgf1"]}, k25)
    assert flickr_id("https://www.flickr.com/photos/someone/5340216871/") == "5340216871"
    assert flickr_id("https://commons.wikimedia.org/wiki/File:X.jpg") is None
    items = [{"flickr_id": "1", "source": "openverse"}, {"flickr_id": "1", "source": "commons"},
             {"flickr_id": None, "source": "commons"}]
    assert len(dedupe(items)) == 2 and dedupe(items)[0]["source"] == "commons"
    mono_self_test()
    print("self-test passed")


def _grey_oklab_l(v: np.ndarray) -> np.ndarray:
    """OKLab L of sRGB grey level(s) v in 0..255 (continuous), independent of srgb_to_oklab."""
    c = np.asarray(v, dtype=np.float64) / 255.0
    return np.cbrt(np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4))


def mono_self_test() -> None:
    # Five equal band occupancies on a ramp that is uniform in OKLab L.
    target = np.linspace(0.0, 1.0, 1000)
    lin = target ** 3
    enc = np.where(lin <= 0.0031308, 12.92 * lin, 1.055 * lin ** (1 / 2.4) - 0.055)
    ramp_l = np.tile(np.round(enc * 255).astype(np.uint8)[None, :, None], (40, 1, 3))
    m = measure_mono(ramp_l)
    assert len(m["band_occupancy"]) == 5 and abs(sum(m["band_occupancy"]) - 1.0) < 1e-9, m["band_occupancy"]
    assert all(abs(o - 0.2) < 0.02 for o in m["band_occupancy"]), m["band_occupancy"]
    assert is_mono(m), m["residual_chroma"]
    # Mid slope within 2 % of the analytic value on a ramp linear in sRGB level (256 levels x 4 columns).
    lv = np.repeat(np.arange(256, dtype=np.uint8), 4)
    ramp_s = np.tile(lv[None, :, None], (40, 1, 3))
    m = measure_mono(ramp_s)
    analytic = float(_grey_oklab_l(255 * 0.75) - _grey_oklab_l(255 * 0.25)) / 0.5
    assert abs(m["mid_slope_25_75"] - analytic) / analytic < 0.02, (m["mid_slope_25_75"], analytic)
    assert abs(m["black_p1"] - float(_grey_oklab_l(255 * 0.01))) < 0.02, m["black_p1"]
    assert abs(m["hi_p99"] - float(_grey_oklab_l(255 * 0.99))) < 0.02, m["hi_p99"]
    assert m["hi_p99"] > m["hi_p95"] > m["black_p5"] > m["black_p1"] and m["top_decile_sep"] > 0.0
    # Local gradient: an L ramp over 512 px has a mean Sobel step of 1/512 per pixel.
    flat = np.full((64, 64, 3), 128, np.uint8)
    assert measure_mono(flat)["local_gradient"] < 1e-9 and measure_mono(flat)["shadow_gradient_energy"] < 1e-9
    wide = np.tile(np.round(np.interp(np.linspace(0, 1, 512), target, enc) * 255).astype(np.uint8)[None, :, None], (32, 1, 3))
    assert abs(measure_mono(wide)["local_gradient"] - 1 / 512) / (1 / 512) < 0.08, measure_mono(wide)["local_gradient"]
    # A slight warm paper/scanner cast stays in; a sepia-toned ramp is rejected by residual_chroma.
    g = ramp_s.astype(np.float64)
    warm = np.clip(g * np.array([1.0, 0.985, 0.955]), 0, 255).astype(np.uint8)
    sepia = np.clip(g * np.array([1.0, 0.82, 0.60]), 0, 255).astype(np.uint8)
    mw, ms = measure_mono(warm), measure_mono(sepia)
    assert is_mono(mw), mw["residual_chroma"]
    assert not is_mono(ms) and ms["residual_chroma"] > MONO_RESIDUAL_MAX, ms["residual_chroma"]
    assert not is_mono(measure_mono(np.tile(np.array([200, 30, 40], np.uint8), (40, 40, 1))))

    # Corpus entries: the film is named with its box speed, and other films / toning / chromogenics are out.
    for key, yes, no in (
            ("tri_x_400", ["Kodak Tri-X 400", "Tri-X 400 on a Leica", "TriX400", "street, 400TX", "TX 400"],
             ["Tri-X 320", "Kodak Tri-X", "T-Max 400"]),
            ("tmax_100", ["TMax 100", "T-Max 100", "Kodak T-MAX 100 Professional", "TMX 100"],
             ["T-Max 400", "TMax 3200", "Tri-X 400"]),
            ("hp5_plus", ["HP5+", "Ilford HP5 Plus 400", "HP5 Plus", "hp5"],
             ["HP5 Plus 400 xp2", "FP4 Plus", "HP50"])):
        f = FILMS[key]
        assert f["mono"] and f["total"] >= 250 and "per_author" in f["caps"], key
        for t in yes:
            assert f["film_re"].search(t), (key, t)
        for t in no:
            assert not f["film_re"].search(t), (key, t)
    tx, tm, hp = FILMS["tri_x_400"], FILMS["tmax_100"], FILMS["hp5_plus"]
    assert eligible({"title": "Harbour, Kodak Tri-X 400", "tags": ["ilford d76", "leica"]}, tx)
    assert eligible({"title": "Portrait", "tags": ["hp5+", "pushed to 1600"]}, hp)
    assert eligible({"title": "Trees, TMax 100", "tags": ["red filter"]}, tm)
    for title, tags, film in (
            ("Tri-X 400 sepia toned", [], tx), ("Tri-X 400 selenium toning", [], tx), ("Tri-X 400 lith print", [], tx),
            ("Tri-X 400 cyanotype", [], tx), ("Tri-X 400 vs HP5+", [], tx), ("Tri-X 400 and T-Max 100", [], tx),
            ("HP5+ vs Tri-X 400", [], hp), ("T-Max 100 xp2 super", [], tm), ("HP5+", ["bw400cn"], hp),
            ("HP5+ infrared", [], hp), ("Tri-X 400 film soup", [], tx), ("Tri-X 400 cross processed", [], tx),
            ("Tri-X 400 lightroom preset", [], tx), ("Tri-X 400 film simulation", [], tx),
            ("Tri-X 400", ["fujifilmxt4", "acros"], tx), ("Tri-X 400 silver efex", [], tx),
            ("Tri-X 400 pulled to 200", [], tx), ("TMax 100 expired", [], tm), ("HP5+ double exposure", [], hp)):
        assert not eligible({"title": title, "tags": tags}, film), (title, tags)
    # Pushed and filter detection.
    for t in ("pushed to 1600", "Tri-X @3200", "HP5+ +2", "EI 800", "shot at EI 1600", "push processed"):
        assert PUSHED.search(t), t
    for t in ("Tri-X 400", "HP5+", "400TX street", "T-Max 100 at box speed", "Tri-X 320"):
        assert not PUSHED.search(t), t
    assert is_pushed("TMax 100 shot at EI 400", 100) and not is_pushed("Tri-X 400 EI 400", 400)
    assert is_pushed("HP5+ @1600", 400) and not is_pushed("HP5+ in D-76 1+1", 400)
    assert not is_pushed("Tri-X 400 @2015", 400) and not is_pushed("Paris @2019, Tri-X 400", 400)
    assert is_pushed("TMax 100 @200", 100) and is_pushed("Tri-X 400 @ 3200", 400)
    # Time budget: past the deadline the page loops stop before sending a request.
    global _DEADLINE
    _DEADLINE = time.monotonic() - 1.0
    assert _past_deadline() and openverse_items("tri-x 400") == []
    _DEADLINE = None
    assert not _past_deadline()
    _budget_self_test()
    for t in ("red filter", "orange filter", "Wratten 25", "R25", "deep red filter", "filter: orange", "Wratten 21"):
        assert FILTER_TAG.search(t), t
    for t in ("yellow filter", "HP5+", "ND filter", "Tri-X 400 at red rock"):
        assert not FILTER_TAG.search(t), t
    agg = aggregate_mono([{"metrics": measure_mono(ramp_s), "pushed": False, "filter_tag": False}] * 3)
    assert agg["black_p1"]["median"] == agg["black_p1"]["q25"] and len(agg["band_occupancy"]) == 5, agg


def _budget_self_test() -> None:
    """Commons keeps what it listed when a request fails (e.g. a 429/503 past the deadline), and
    build_register clears the run deadline afterwards, also when the run raises. No network."""
    import tempfile
    import types
    import urllib.error

    g = globals()
    saved = {k: g[k] for k in ("_api", "time", "commons_items", "openverse_items")}
    saved_film = FILMS.get("_selftest")
    calls = {"n": 0}

    def fake_api(params: dict) -> dict:
        calls["n"] += 1
        if params.get("list") == "search":
            return {"query": {"search": [{"title": f"File:T{k}.jpg"} for k in range(50)]}}
        if calls["n"] == 2:   # first info batch answers, the second gets a 429
            return {"query": {"pages": {str(k): {"title": f"File:T{k}.jpg", "imageinfo": [
                {"mime": "image/jpeg", "thumburl": "u", "descriptionurl": "d", "extmetadata": {}}]} for k in range(40)}}}
        raise urllib.error.HTTPError("u", 429, "Too Many Requests", None, None)

    try:
        g["time"] = types.SimpleNamespace(sleep=lambda s: None, monotonic=saved["time"].monotonic,
                                          strftime=saved["time"].strftime)
        g["_api"] = fake_api
        got = commons_items("tri-x 400")
        assert len(got) == 40 and calls["n"] == 3, (len(got), calls)
        g["_api"] = lambda params: (_ for _ in ()).throw(urllib.error.HTTPError("u", 503, "busy", None, None))
        assert commons_items("tri-x 400") == []
        FILMS["_selftest"] = {**FILMS["tri_x_400"], "commons_queries": ["q"], "openverse_queries": ["q"]}
        g["commons_items"] = lambda q: []
        g["openverse_items"] = lambda q: []
        with tempfile.TemporaryDirectory() as tmp:
            out = os.path.join(tmp, "register.json")
            build_register(out, "_selftest")
            assert os.path.exists(out) and _DEADLINE is None
            g["openverse_items"] = lambda q: (_ for _ in ()).throw(RuntimeError("boom"))
            try:
                build_register(out, "_selftest")
                raise AssertionError("build_register should re-raise")
            except RuntimeError:
                pass
            assert _DEADLINE is None
            bad = os.path.join(tmp, "bad.json")   # an item without its keys fails after the deadline is set
            with open(bad, "w", encoding="utf-8") as f:
                json.dump({"items": [{}]}, f)
            try:
                run_corpus_mono(bad, tmp, out, "tri_x_400")
                raise AssertionError("run_corpus_mono should raise on a malformed register")
            except KeyError:
                pass
            assert _DEADLINE is None
    finally:
        g.update(saved)
        if saved_film is None:
            FILMS.pop("_selftest", None)
        else:
            FILMS["_selftest"] = saved_film


# ---- Register (Wikimedia Commons) ----

# Wall-clock deadline (time.monotonic()) of a time-budgeted run, or None. Past it, page loops stop
# and _fetch gives up instead of backing off (a 429 Retry-After can otherwise hold a run for minutes).
_DEADLINE: float | None = None


def _past_deadline(extra: float = 0.0) -> bool:
    return _DEADLINE is not None and time.monotonic() + extra > _DEADLINE


def _fetch(url: str) -> bytes:
    """GET with the polite user agent; backs off on 429/503 (Retry-After, else 10 s, 20 s, ...)."""
    import urllib.error

    for attempt in range(6):
        req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
        try:
            with urllib.request.urlopen(req, timeout=60) as r:
                return r.read()
        except urllib.error.HTTPError as exc:
            if exc.code not in (429, 503) or attempt == 5:
                raise
            wait = float(exc.headers.get("Retry-After") or 10 * (attempt + 1))
            if _past_deadline(min(wait, 120)):
                raise
            time.sleep(min(wait, 120))
    raise RuntimeError("unreachable")


def _api(params: dict) -> dict:
    url = "https://commons.wikimedia.org/w/api.php?" + urllib.parse.urlencode({**params, "format": "json", "maxlag": 5})
    return json.loads(_fetch(url))


def _strip(html: str) -> str:
    return re.sub(r"\s+", " ", re.sub(r"<[^>]+>", " ", html or "")).strip()


FILMS = {
    "kodachrome_64": {
        "claimed_film": "Kodachrome 64",
        "film_re": re.compile(r"kodachrome\s*64|\bK-?64\b|\bPKR\b|\bKR\s?64\b", re.I),
        "exclude_re": None,
        "commons_queries": ['"Kodachrome 64"'],
        "openverse_queries": [],
        "min_year": 1974,          # Kodachrome 64 was introduced in 1974
        "total": 100,
        "caps": {"vehicle": 25, "city_only": 30},
    },
    "velvia_100": {
        "claimed_film": "Fujichrome Velvia 100 (RVP100)",
        "film_re": re.compile(r"velvia\s*100(?!\s*f\b(?![/\d.]))|rvp\s*100(?!\s*f\b(?![/\d.]))|fujivelvia100(?!f\b)", re.I),
        # Cross-processed frames, Velvia 100F (a different film), Velvia 50, other Fuji slides, frames
        # also tagged with another film, expired or damaged film, and digital film emulations.
        "exclude_re": re.compile(r"x-?pro|cross.?pro|\bc-?41\b|100\s*f\b(?![/\d.])|rvp\s*100\s*f\b(?![/\d.])|velvia\s*50|rvp\s*50|provia|\bastia\b"
                                r"|\bportra\b|portra\s*\d{3}|kodakportra|ektar|kodachrome|ektachrome|superia|cinestill"
                                r"|redscale|lomochrome|expired|damaged"
                                r"|dxo|filmpack|preset|emulat|simulat|lightroom|rawtherapee|vsco", re.I),
        "commons_queries": ['"Velvia 100"'],
        "openverse_queries": ["velvia 100", "velvia100", "rvp100", "fuji velvia 100", "fujichrome velvia 100",
                              "velvia 100 slide"],
        "min_year": 2005,          # RVP100 was introduced in 2005 (Velvia 100F, a different film, in 2003)
        "total": 400,
        "caps": {"landscape_fraction": 0.40},   # Velvia is a landscape film: keep people, flora, city in play
    },
    "provia_100f": {
        "claimed_film": "Fujichrome Provia 100F (RDP III)",
        "film_re": re.compile(r"provia\s*-?\s*100\s*f?(?!\d)|provia100f?|\brdp\s*-?\s*(iii|3)\b|\brdpiii\b", re.I),
        # As Velvia 100, plus: Provia 400F/400X and the earlier RDP II, and Fuji digital cameras,
        # whose default film simulation is called Provia (X-series, GFX, straight-from-camera JPEGs).
        "exclude_re": re.compile(r"x-?pro|cross.?pro|\bc-?41\b|velvia|\bastia\b|provia\s*400|\brdp\s*-?\s*ii\b|\brxp\b|\brhp\b"
                                r"|\bportra\b|portra\s*\d{3}|kodakportra|ektar|kodachrome|ektachrome|superia|cinestill"
                                r"|redscale|lomochrome|expired|damaged"
                                r"|dxo|filmpack|preset|emulat|simulat|lightroom|rawtherapee|vsco"
                                r"|\bx-?(t|e|h|s|a)\d|xt\d|fujifilmx|\bx100|\bgfx|\bsooc\b|\bjpe?g\b|classic\s*chrome", re.I),
        "commons_queries": ['"Provia 100F"', '"Provia 100"', '"RDP III"'],
        "openverse_queries": ["provia 100f", "provia100f", "provia 100", "fuji provia 100f", "fujichrome provia 100f",
                              "rdp iii", "rdpiii", "provia 100f slide"],
        "min_year": 2000,          # RDP III replaced RDP II in 2000
        "total": 400,
        "caps": {"landscape_fraction": 0.40},
    },
    "astia_100": {
        "claimed_film": "Fujichrome Astia 100F (RAP100F)",
        "film_re": re.compile(r"\bastia\s*-?\s*100\s*f?(?!\d)|\bastia100f?|\brap\s*-?\s*100\s*f?\b|fuji(chrome|film)?\s*astia\b", re.I),
        # As Provia 100F: other Fuji slides and Fuji digital cameras, whose "ASTIA/Soft" film
        # simulation shares the name.
        "exclude_re": re.compile(r"x-?pro|cross.?pro|\bc-?41\b|velvia|provia|\brdp\b|\brvp\b|astia\s*[/-]?\s*soft"
                                r"|\bportra\b|portra\s*\d{3}|kodakportra|ektar|kodachrome|ektachrome|superia|cinestill"
                                r"|redscale|lomochrome|expired|damaged"
                                r"|dxo|filmpack|preset|emulat|simulat|lightroom|rawtherapee|vsco"
                                r"|\bx-?(t|e|h|s|a)\d|xt\d|fujifilmx|\bx100|\bgfx|\bsooc\b|\bjpe?g\b|classic\s*chrome", re.I),
        "commons_queries": ['"Astia 100F"', '"Astia 100"', '"RAP100F"'],
        "openverse_queries": ["astia 100f", "astia100f", "astia 100", "fuji astia", "fujichrome astia",
                              "rap100f", "astia slide"],
        "min_year": 2003,          # RAP100F replaced Astia 100 (RAP) in 2003
        "total": 400,
        "caps": {"landscape_fraction": 0.40},
    },
    "velvia_50": {
        "claimed_film": "Fujichrome Velvia 50 (RVP 50, and the original RVP)",
        "film_re": re.compile(r"velvia\s*-?\s*50(?!\d)|velvia50|\brvp\s*-?\s*50(?!\d)", re.I),
        # As Provia 100F: other Fuji slides (Velvia 100/100F included) and Fuji digital cameras,
        # whose "Velvia/Vivid" film simulation shares the name.
        "exclude_re": re.compile(r"x-?pro|cross.?pro|\bc-?41\b|velvia\s*-?\s*100|velvia100|rvp\s*100|provia|\bastia\b|\brdp\b"
                                r"|velvia\s*/\s*vivid|e-?6\s*-?to\s*-?c-?41|\betoc\b|instagram|iphoneography|hipstamatic|\bportra\b|portra\s*\d{3}|kodakportra|ektar|kodachrome|ektachrome|superia|cinestill"
                                r"|redscale|lomochrome|expired|damaged"
                                r"|dxo|filmpack|preset|emulat|simulat|lightroom|rawtherapee|vsco"
                                r"|\bx-?(t|e|h|s|a)\d|xt\d|fujifilmx|\bx100|\bgfx|\bsooc\b|\bjpe?g\b|classic\s*chrome", re.I),
        "commons_queries": ['"Velvia 50"', '"RVP50"'],
        "openverse_queries": ["velvia 50", "velvia50", "rvp50", "fuji velvia 50", "fujichrome velvia 50",
                              "velvia 50 slide"],
        "min_year": 1990,          # the original Velvia (RVP), "nearly identical" per AF3-0221E2
        "total": 400,
        "caps": {"landscape_fraction": 0.40},
    },
    "kodachrome_25": {
        "claimed_film": "Kodachrome 25 (KM, PKM)",
        "film_re": re.compile(r"kodachrome\s*-?\s*25(?!\d)|kodachrome25|\bp?km\s*-?\s*135|\bpkm\b|\bkm\s*-?\s*25\b|\bk-?25\b", re.I),
        # Other Kodachromes, other slide films, cross processing, aged or damaged slides, and
        # digital "Kodachrome" looks (presets, apps, emulations, Fuji/Nikon recipes).
        "exclude_re": re.compile(r"kodachrome\s*-?\s*(64|200|40|ii|x)\b|kodachrome(64|200|40)|\bk-?64\b|\bk-?200\b|\bpkr\b|\bpkl\b"
                                r"|ektachrome|velvia|provia|astia|agfa|x-?pro|cross.?pro|\bc-?41\b|expired|damaged|faded"
                                r"|dxo|filmpack|preset|emulat|simulat|lightroom|rawtherapee|vsco|recipe|instagram|iphoneography"
                                r"|g'?mic|darktable|\bgimp\b|alien\s*skin|exposure\s*x|\bnik\b|colou?r\s*efex|film\s*look|filter"
                                r"|\bx-?(t|e|h|s|a)\d|xt\d|fujifilmx|\bx100|\bgfx|\bsooc\b|\bjpe?g\b|classic\s*chrome"
                                r"|\bd\d{3,4}\b|\beos\s*\d|panasonic|lumix|\bgf\d|olympus\s*(e-?m|om-?d)|sony\s*a\d|\bilce|iphone|digital", re.I),
        "commons_queries": ['"Kodachrome 25"'],
        "openverse_queries": ["kodachrome 25", "kodachrome25", "kodachrome 25 slide", "pkm kodachrome"],
        "min_year": 1974,          # Kodachrome 25 was introduced in 1974 (discontinued 2002)
        "total": 400,
        "caps": {"landscape_fraction": 0.40, "vehicle": 60, "per_author": 20},
    },
    "ektachrome_100": {
        "claimed_film": "Kodak Ektachrome E100 (2018 reintroduction, E-6)",
        # E100 by name, or "Ektachrome 100" (the 2018 film's common tag). Older Ektachromes
        # sold as 100 (EPN, 100 Plus, Elite, E100S/SW/G/GX/VS) and the 100D cinema stock are
        # excluded below, as is any frame dated 1950-2017 in its text.
        "film_re": re.compile(r"ektachrome\s*-?\s*e\s*-?\s*100(?![a-z0-9])|ektachromee100(?![a-z0-9])"
                              r"|kodak\s*-?\s*e\s*-?\s*100(?![a-z0-9])|kodake100(?![a-z0-9])"
                              r"|ektachrome\s*-?\s*100(?![a-z0-9])|ektachrome100(?![a-z0-9])", re.I),
        "exclude_re": re.compile(r"e\s*-?\s*100\s*-?\s*(g|gx|vs|s|sw)\b|e100(g|gx|vs|s|sw)|\bepn\b|\bepp\b|100\s*plus|100plus|elite"
                                r"|100\s*d\b|100d\b|7294|5294|\bvnf\b|ektachrome\s*-?\s*(64|160|200|400|320|50)\b"
                                r"|\b(19[5-9]\d|200\d|201[0-7])\b"
                                r"|kodachrome|velvia|provia|astia|agfa|x-?pro|cross.?pro|\bcrossed\b|\bc-?41\b|e-?6\s*-?to\s*-?c-?41|\betoc\b"
                                r"|expired|damaged|faded|redscale|lomochrome|\bportra\b|ektar|superia|cinestill"
                                r"|dxo|filmpack|preset|emulat|simulat|lightroom|rawtherapee|vsco|recipe|instagram|iphoneography|hipstamatic"
                                r"|g'?mic|darktable|\bgimp\b|alien\s*skin|exposure\s*x|\bnik\b|colou?r\s*efex|film\s*look|filter"
                                r"|\bx-?(t|e|h|s|a)\d|xt\d|fujifilmx|\bx100|\bgfx|\bsooc\b|\bjpe?g\b|classic\s*chrome"
                                r"|\bd\d{3,4}\b|\beos\s*r?\d|panasonic|lumix|\bgf\d|olympus\s*(e-?m|om-?d)|sony\s*a\d|\bilce|iphone|digital", re.I),
        "commons_queries": ['"Ektachrome E100"', '"Kodak E100"'],
        "openverse_queries": ["ektachrome e100", "kodak ektachrome e100", "ektachromee100", "kodak e100",
                              "ektachrome 100", "ektachrome100", "e100 slide film"],
        "min_year": 2018,          # E100 was reintroduced in 2018 (E-4000, August 2018)
        "total": 400,
        "caps": {"landscape_fraction": 0.40, "per_author": 20},
    },
}
# ---- Black-and-white negative stocks (docs/superpowers/specs/2026-12-20-bw-negative-stage-design.md) ----

# Digital conversions and film-simulation looks: the Kodachrome 25 list, minus the bare word "filter"
# (a red or orange lens filter is recorded as a tag, not a reason to drop the frame) and plus the
# black-and-white conversion tools.
BW_DIGITAL = (r"dxo|filmpack|preset|emulat|simulat|lightroom|rawtherapee|vsco|recipe|instagram|iphoneography|hipstamatic"
              r"|g'?mic|darktable|\bgimp\b|alien\s*skin|exposure\s*x|\bnik\b|colou?r\s*efex|silver\s*efex|film\s*look"
              r"|app\s*filter|digital\s*filter|filter\s*pack|\bx-?(t|e|h|s|a)\d|xt\d|fujifilmx|\bx100|\bgfx|\bsooc\b|\bjpe?g\b"
              r"|classic\s*chrome|\bd\d{3,4}\b|\beos\s*r?\d|panasonic|lumix|\bgf\d"
              r"|olympus\s*(e-?m|om-?d)|sony\s*a\d|\bilce|iphone|digital|b\s*&\s*w\s*conversion|bw\s*conversion")
# Toning, lith, sepia, cyanotype and other treatments that move the neutral tone scale.
BW_TONING = (r"sepia|\btoned|toning|selenium|gold\s*ton|\blith\b|\blith\s*print|cyanotype|van\s*dyke|split\s*-?\s*ton|blue\s*ton"
             r"|caffenol|bleach|duotone|tinted|colou?r\s*graded")
# Chromogenic black-and-white, infrared, film soup, cross processing, aged film, double exposure, pulls.
BW_PROCESS = (r"xp\s*-?\s*2|bw\s*-?\s*400\s*-?\s*cn|\bc-?41\b|chromogenic|\bt400cn|\bcn400"
              r"|infrared|\bir\s*(film|\d{3})|\bir\b|film\s*soup|souped|x-?pro\b|cross.?pro|redscale"
              r"|expired|damaged|faded|double\s*-?\s*exp|multi(ple)?\s*-?\s*exp|\bpull(ed)?\b|reversal|slide\s*film|\be-?6\b")
# Each film's own names; every other stock's patterns are excluded from a stock's corpus.
BW_FAMILIES = {
    "tri_x_400": r"tri\s*-?\s*x|\btrix|\btx\s*-?\s*400|(?<!\d)400\s*-?\s*tx\b",
    "tmax_100": r"\bt\s*-?\s*max\s*-?\s*(100|400|3200|p3200)(?!\d)|\btmx\s*-?\s*(100|400)|\btmy\b|\btmz\b|\bp3200",
    "hp5_plus": r"\bhp\s*-?\s*[1-5](?!\d)|\bfp\s*-?\s*4|\bpan\s*f\b|delta\s*-?\s*(100|400|3200)|\bsfx\b|kentmere|ilford\s*(delta|fp4|pan\s*f|sfx|ortho)",
}
BW_OTHER_FILMS = (r"\bacros\b|apx\b|agfa|plus-?x|double-?x|panatomic|rollei|retro\s*80|fomapan|\bfoma\b|cinestill|bwxx|adox|orwo|ferrania"
                  r"|lomography\s*(potsdam|earl)|berlin\s*kino|vision3|eterna|ektar|\bportra\b|portra\s*\d{3}|ultramax|colorplus|superia|velvia|provia"
                  r"|kodachrome|ektachrome|lomochrome|fuji\s*neopan|neopan|silvermax|shanghai\s*gp3|\bgp3\b|efke|\bpan\s*400\b")


# The other speeds and spellings of each stock's own emulsion line (Tri-X 320, T-Max 400/3200, HP4/FP4).
BW_OWN_VARIANTS = {
    "tri_x_400": r"tri\s*-?\s*x\s*(pan\s*)?-?\s*(320|200|100)(?!\d)|320\s*t(x|pan|px)|trix320",
    "tmax_100": r"\bt\s*-?\s*max\s*-?\s*(400|3200|p3200)(?!\d)|\btmx\s*-?\s*400|\btmy\b|\btmz\b|\bp3200",
    "hp5_plus": r"\bhp\s*-?\s*[1-4](?!\d)|\bfp\s*-?\s*4|\bpan\s*f\b|delta\s*-?\s*(100|400|3200)|\bsfx\b|kentmere",
}


def _bw_exclude(own: str) -> "re.Pattern[str]":
    others = "|".join(p for k, p in BW_FAMILIES.items() if k != own)
    return re.compile("|".join((BW_DIGITAL, BW_TONING, BW_PROCESS, BW_OTHER_FILMS, others, BW_OWN_VARIANTS[own])), re.I | re.S)


_BW_CAPS = {"landscape_fraction": 0.40, "vehicle": 40, "per_author": 15}
FILMS.update({
    "tri_x_400": {
        "mono": True,
        "claimed_film": "Kodak Tri-X 400 (400TX)",
        "film_re": re.compile(r"tri\s*-?\s*x\s*-?\s*400(?!\d)|trix400(?!\d)|\btx\s*-?\s*400(?!\d)|(?<!\d)400\s*-?\s*tx\b", re.I),
        "exclude_re": _bw_exclude("tri_x_400"),
        "commons_queries": ['"Tri-X 400"', '"Kodak Tri-X"'],
        "openverse_queries": ["tri-x 400", "trix 400", "kodak tri-x 400", "tri-x 400 film", "400tx", "tri-x street"],
        "min_year": 2000,          # tooling choice: modern scans of the current emulsion, not 1950s-80s prints
        "total": 300,              # about 150 per source (Commons/Openverse and Lomography)
        "caps": dict(_BW_CAPS),
    },
    "tmax_100": {
        "mono": True,
        "claimed_film": "Kodak T-Max 100 (TMX)",
        "film_re": re.compile(r"\bt\s*-?\s*max\s*-?\s*100(?!\d)|\btmx\s*-?\s*100(?!\d)|\btmax100(?!\d)", re.I),
        "exclude_re": _bw_exclude("tmax_100"),
        "commons_queries": ['"T-Max 100"', '"TMax 100"'],
        "openverse_queries": ["t-max 100", "tmax 100", "kodak tmax 100", "kodak t-max 100", "tmx 100"],
        "min_year": 2000,          # tooling choice (T-Max 100 dates from 1986, the 2000s scans are the modern look)
        "total": 300,
        "caps": dict(_BW_CAPS),
    },
    "hp5_plus": {
        "mono": True,
        "claimed_film": "Ilford HP5 Plus 400",
        # "HP5 Plus 400 xp2" names two films (the text is also tested against xp2 in exclude_re).
        "film_re": re.compile(r"(?s)\bhp\s*-?\s*5(?!\d)(?!.*\bxp\s*-?\s*2)", re.I),
        "exclude_re": _bw_exclude("hp5_plus"),
        "commons_queries": ['"HP5 Plus"', '"HP5+"', '"Ilford HP5"'],
        "openverse_queries": ["hp5+", "hp5 plus", "ilford hp5 plus 400", "ilford hp5", "hp5 400"],
        "min_year": 1990,          # HP5 Plus replaced HP5 in 1989-1990
        "total": 300,
        "caps": dict(_BW_CAPS),
    },
})

# Pushed development (recorded and measured separately, not excluded) and strong colour filters
# (recorded as a tag and left out of the main aggregate).
PUSHED = re.compile(r"\bpush(ed|ing)?\b|@\s*(800|1000|1250|1600|2400|3200|6400|12800)\b|(?<!\w)\+[1-3](?![\d.])"
                    r"|\bEI\s*-?\s*(800|1000|1250|1600|2400|3200|6400|12800)\b", re.I)
# "@" is also a date or count ("@2015"), so its branch takes only standard film speeds (2000 and
# 2500 left out: they read as years); EI / ISO / ASA take any number.
_ISO_AT = r"25|32|40|50|64|80|100|125|160|200|250|320|400|500|640|800|1000|1250|1600|3200|6400|12800"
_SPEED = re.compile(r"(?:(?:\bEI|\biso|\basa)\s*-?\s*(\d{2,5})|@\s*(" + _ISO_AT + r"))\b", re.I)
FILTER_TAG = re.compile(r"\b(red|orange|deep\s*red)\s*(lens\s*)?filter\b|\bfilter\s*[:=]?\s*(red|orange)\b"
                        r"|\bwratten\s*-?\s*(25|23a?|21|29)\b|\b[ro]-?(25a?|23a?|21)\b", re.I)


def is_pushed(text: str, box_iso: int) -> bool:
    """Pushed by name, or rated at 2x the box speed or more (T-Max 100 at EI 200 and up)."""
    return bool(PUSHED.search(text)) or any(int(a or b) >= 2 * box_iso for a, b in _SPEED.findall(text))


K64 = FILMS["kodachrome_64"]["film_re"]
EDITED = re.compile(r"restor|retouch|colou?r[- ]correct|edited|enhanc|digitally (cleaned|repaired)", re.I)
FADED = re.compile(r"\bfaded\b|colou?r shift", re.I)
SUBJECTS = {
    "portrait": r"portrait|\bman\b|\bwoman\b|girl|boy|child|people|person|family",
    "landscape": r"landscape|mountain|valley|canyon|lake|river|beach|coast|forest|desert|national park|\bNP\b|falls",
    "city": r"street|city|town|building|church|station|square|bridge|harbou?r",
    "vehicle": r"\bcar\b|train|locomotive|aircraft|plane|bus|truck|ship|boat|tram",
    "flora": r"flower|garden|tree|blossom|plant",
    "sky": r"sunset|sunrise|sky|dawn|dusk",
}


def _text(item: dict) -> str:
    return " ".join([item.get("title") or "", item.get("description") or "", item.get("categories") or "",
                     " ".join(item.get("tags") or [])])


def eligible(item: dict, film: dict) -> bool:
    """The item names the film, names none of the excluded films or processes, and is not edited."""
    text = _text(item)
    if not film["film_re"].search(text):
        return False
    if film["exclude_re"] is not None and film["exclude_re"].search(text):
        return False
    return not EDITED.search(text)


def flickr_id(text: str) -> str | None:
    m = re.search(r"flickr\.com/photos/[^/\s\"']+/(\d+)", text or "")
    return m.group(1) if m else None


def dedupe(items: list[dict]) -> list[dict]:
    """One item per Flickr photo, preferring the Commons copy (its provenance is fuller)."""
    ordered = sorted(items, key=lambda i: i.get("source") != "commons")
    seen, out = set(), []
    for item in ordered:
        fid = item.get("flickr_id")
        if fid is not None:
            if fid in seen:
                continue
            seen.add(fid)
        out.append(item)
    return out


def _subjects(text: str) -> list[str]:
    return [k for k, pat in SUBJECTS.items() if re.search(pat, text, re.I)]


def _year(date: str) -> int | None:
    m = re.search(r"(19[3-9]\d|20[0-2]\d)", date or "")
    return int(m.group(1)) if m else None


def commons_items(query: str) -> list[dict]:
    titles: list[str] = []
    offset = 0
    while offset is not None and len(titles) < 600 and not _past_deadline():
        try:
            d = _api({"action": "query", "list": "search", "srsearch": query, "srnamespace": 6,
                      "srlimit": 100, "sroffset": offset})
        except Exception as exc:  # noqa: BLE001 - e.g. a 429/503 past the deadline; keep what was listed
            print("commons stopped:", query, exc)
            break
        if "query" not in d:   # Commons may refuse deep offsets; keep what was listed
            print("search stopped:", d.get("error", {}).get("code", d))
            break
        titles += [x["title"] for x in d["query"]["search"]]
        offset = d.get("continue", {}).get("sroffset")
        time.sleep(2.0)
    items = []
    for i in range(0, len(titles), 40):
        if _past_deadline():
            break
        try:
            d = _api({"action": "query", "titles": "|".join(titles[i:i + 40]), "prop": "imageinfo|categories",
                      "iiprop": "url|extmetadata|size|mime", "iiurlwidth": 800, "cllimit": "max"})
        except Exception as exc:  # noqa: BLE001 - e.g. a 429/503 past the deadline; keep the items so far
            print("commons stopped:", query, "info batch", i // 40, exc)
            break
        if "query" not in d:
            print("info stopped:", d.get("error", {}).get("code", d))
            break
        for page in d["query"]["pages"].values():
            info = (page.get("imageinfo") or [{}])[0]
            if info.get("mime") not in ("image/jpeg", "image/png", "image/tiff"):
                continue
            meta = info.get("extmetadata", {})
            credit = meta.get("Credit", {}).get("value", "") + " " + meta.get("ImageDescription", {}).get("value", "")
            date = _strip(meta.get("DateTimeOriginal", {}).get("value", ""))
            items.append({
                "source": "commons",
                "title": page["title"],
                "source_url": info.get("descriptionurl"),
                "rendition_url": info.get("thumburl"),
                "licence": _strip(meta.get("LicenseShortName", {}).get("value", "")),
                "author": _strip(meta.get("Artist", {}).get("value", ""))[:120],
                "date": date[:40],
                "year": _year(date),
                "description": _strip(meta.get("ImageDescription", {}).get("value", ""))[:240],
                "categories": " ".join(c["title"] for c in page.get("categories", [])),
                "tags": [],
                "flickr_id": flickr_id(credit),
            })
        time.sleep(2.0)
    return items


def _flickr_rendition(url: str) -> str:
    """Flickr static URLs carry a size suffix; ask for the 640 px rendition (_z)."""
    return re.sub(r"_[a-z](\.jpe?g)$", r"_z\1", url) if "staticflickr.com" in (url or "") else url


def openverse_items(query: str) -> list[dict]:
    """Anonymous Openverse image search (at most 240 results a query), Flickr results only."""
    items = []
    for page in range(1, 13):
        if _past_deadline():
            break
        url = "https://api.openverse.org/v1/images/?" + urllib.parse.urlencode(
            {"q": query, "page": page, "page_size": 20, "source": "flickr"})
        try:
            d = json.loads(_fetch(url))
        except Exception as exc:  # noqa: BLE001 - the anonymous page limit ends the query
            print("openverse stopped:", query, page, exc)
            break
        for r in d.get("results", []):
            items.append({
                "source": "openverse",
                "title": r.get("title") or "",
                "source_url": r.get("foreign_landing_url"),
                "rendition_url": _flickr_rendition(r.get("url")),
                "licence": f"{r.get('license', '')} {r.get('license_version', '')}".strip(),
                "licence_url": r.get("license_url"),
                "author": (r.get("creator") or "")[:120],
                "date": "",
                "year": None,
                "description": "",
                "categories": "",
                "tags": [t["name"] for t in (r.get("tags") or [])],
                "flickr_id": flickr_id(r.get("foreign_landing_url") or ""),
            })
        if page >= (d.get("page_count") or 0):
            break
        time.sleep(1.5)
    return items


def build_register(out_path: str, stock: str = "kodachrome_64") -> None:
    """Build and write the register; the run's deadline is cleared afterwards, even on error."""
    global _DEADLINE
    try:
        _build_register(out_path, stock)
    finally:
        _DEADLINE = None


def _build_register(out_path: str, stock: str) -> None:
    film = FILMS[stock]
    global _DEADLINE
    found, start, skipped = [], time.monotonic(), []
    if film.get("mono"):
        _DEADLINE = start + RUN_BUDGET_S
    for kind, q in [("commons", q) for q in film["commons_queries"]] + [("openverse", q) for q in film["openverse_queries"]]:
        if film.get("mono") and time.monotonic() - start > RUN_BUDGET_S:
            skipped.append(q)   # the run's time budget is spent; later queries are not sent
            continue
        found += commons_items(q) if kind == "commons" else openverse_items(q)
    if skipped:
        print("time budget reached; queries not sent:", skipped)
    kept = [i for i in found if eligible(i, film)]
    unique = dedupe(kept)
    items = []
    for i in unique:
        text = _text(i)
        i["claimed_film"] = film["claimed_film"]
        i["claim_text"] = film["film_re"].search(text).group(0)
        i["subjects"] = _subjects(text)
        i["flags"] = [f for f, pat in (("possibly_edited", EDITED), ("possibly_faded", FADED)) if pat.search(text)]
        if film.get("mono"):
            i.update(mono_tags({**i, "categories": i.get("categories")}, stock))
        i.pop("categories", None)
        items.append(i)
    with open(out_path, "w", encoding="utf-8") as f:
        json.dump({"stock": stock, "sources": {"commons": film["commons_queries"], "openverse": film["openverse_queries"]},
                   "built": time.strftime("%Y-%m-%d"), "count": len(items), "queries_skipped_at_time_budget": skipped,
                   "elapsed_s": round(time.monotonic() - start, 1),
                   "dropped": {"excluded": len(found) - len(kept), "duplicate": len(kept) - len(unique)},
                   "by_source": {s: sum(1 for i in items if i["source"] == s) for s in ("commons", "openverse")},
                   "items": items}, f, indent=1)
    print(f"register: {len(items)} items ({len(found) - len(kept)} excluded, {len(kept) - len(unique)} duplicates) -> {out_path}")


# ---- Corpus metrics ----

def _summary(values: list[float]) -> dict | None:
    v = np.array([x for x in values if x is not None and np.isfinite(x)])
    if v.size < 3:
        return None
    return {"median": float(np.median(v)), "q25": float(np.percentile(v, 25)), "q75": float(np.percentile(v, 75)), "n": int(v.size)}


def aggregate(per_item: list[dict]) -> dict:
    out = {"families": {}}
    for name in FAMILIES:
        fam = {}
        for key in ("share", "c50", "c90", "l50"):
            vals = [m["families"][name][key] for m in per_item
                    if m["families"][name]["share"] >= (0.0 if key == "share" else 0.01)]
            fam[key] = _summary(vals)
        out["families"][name] = fam
    for zone in ("shadows", "mid", "highlights"):
        casts = [m["neutral_cast"][zone] for m in per_item if m["neutral_cast"][zone] is not None]
        out[f"neutral_cast_{zone}"] = {"a": _summary([c[0] for c in casts]), "b": _summary([c[1] for c in casts])}
    out["shadow_depth_l"] = _summary([m["shadow_depth_l"] for m in per_item])
    out["neutral_share"] = _summary([m["neutral_share"] for m in per_item])
    out["highlight_chroma_by_l"] = {k: _summary([m["highlight_chroma_by_l"][k] for m in per_item])
                                    for k in per_item[0]["highlight_chroma_by_l"]}
    return out


# ---- Monochrome tone metrics (black-and-white stocks) ----

# Residual chroma = 100 x the 95th percentile of OKLab chroma over all pixels. A neutral scan of a
# black-and-white print or negative carries only paper-base, scanner and lamp cast (about 1-3 units);
# sepia, selenium, cyanotype or a colour frame that slipped in sits well above. 4 keeps the cast and
# drops the toned frames (mono_self_test ramps: warm cast 1.0, cool 0.7, light sepia 4.4, sepia 8.5).
MONO_RESIDUAL_MAX = 4.0
MONO_BAND_EDGES = (0.0, 0.2, 0.4, 0.6, 0.8, 1.0)   # five equal OKLab L bands
MONO_GRADIENT_EDGE = 512                            # long edge (px) for the gradient measures; never upscaled
MONO_KEYS = ("black_p1", "black_p5", "hi_p95", "hi_p99", "top_decile_sep", "mid_slope_25_75",
             "local_gradient", "shadow_gradient_energy", "residual_chroma")


def _resize_long(rgb: np.ndarray, long_edge: int) -> np.ndarray:
    h, w = rgb.shape[:2]
    if max(h, w) <= long_edge:
        return rgb
    from PIL import Image

    s = long_edge / max(h, w)
    return np.asarray(Image.fromarray(rgb).resize((max(1, round(w * s)), max(1, round(h * s))), Image.BOX))


def _sobel_mag(L2: np.ndarray) -> np.ndarray:
    """Sobel gradient magnitude of a 2-D plane, normalised to L change per pixel (a unit ramp gives 1)."""
    p = np.pad(L2, 1, mode="edge")
    gx = (p[:-2, 2:] + 2 * p[1:-1, 2:] + p[2:, 2:]) - (p[:-2, :-2] + 2 * p[1:-1, :-2] + p[2:, :-2])
    gy = (p[2:, :-2] + 2 * p[2:, 1:-1] + p[2:, 2:]) - (p[:-2, :-2] + 2 * p[:-2, 1:-1] + p[:-2, 2:])
    return np.hypot(gx, gy) / 8.0


def measure_mono(rgb: np.ndarray) -> dict:
    """Tone metrics of an sRGB 8-bit image (H x W x 3), on OKLab L (0 black .. 1 white)."""
    rgb = np.ascontiguousarray(rgb[..., :3])
    lab = srgb_to_oklab(rgb)
    L, C = lab[:, 0], np.hypot(lab[:, 1], lab[:, 2])
    small = _resize_long(rgb, MONO_GRADIENT_EDGE)
    Ls = srgb_to_oklab(small)[:, 0].reshape(small.shape[:2])
    grad = _sobel_mag(Ls)
    dark = Ls <= np.percentile(Ls, 25)
    p25, p75 = _pct(L, 25), _pct(L, 75)
    return {
        "black_p1": _pct(L, 1), "black_p5": _pct(L, 5),
        "hi_p95": _pct(L, 95), "hi_p99": _pct(L, 99),
        "top_decile_sep": _pct(L, 99) - _pct(L, 90),            # spread of the top decile: highlight separation
        "mid_slope_25_75": (p75 - p25) / 0.5,                   # L per unit of rank between percentiles 25 and 75
        "local_gradient": float(grad.mean()),                   # mean Sobel step (L per pixel) at 512 px
        "band_occupancy": [float(x) for x in np.histogram(np.clip(L, 0.0, 1.0), bins=MONO_BAND_EDGES)[0] / L.size],
        "shadow_gradient_energy": float(grad[dark].mean()),      # the same, within the darkest quartile
        "residual_chroma": 100.0 * _pct(C, 95),
    }


def is_mono(m: dict) -> bool:
    return m["residual_chroma"] <= MONO_RESIDUAL_MAX


def aggregate_mono(records: list[dict]) -> dict:
    """Median and inter-quartile spread of every mono metric over records {metrics, pushed, filter_tag}."""
    ms = [r["metrics"] for r in records]
    out = {k: _summary([m[k] for m in ms]) for k in MONO_KEYS}
    out["band_occupancy"] = [_summary([m["band_occupancy"][i] for m in ms]) for i in range(len(MONO_BAND_EDGES) - 1)]
    return out


def select(items: list[dict], film: dict | None = None) -> list[dict]:
    """A subject-balanced sample. Flagged (edited/faded) items, items without a rendition and items
    dated before the film existed are left out; portraits, flora, sky and landscape come first.
    Kodachrome 64 (Commons: mostly railways and streets) caps vehicles at 25 and city-only views at
    30; Velvia 100 caps landscapes at 40% so people, flora and city frames still count.
    Deterministic (register order within each rank)."""
    film = film or FILMS["kodachrome_64"]
    total, caps = film["total"], film["caps"]
    ok = [i for i in items if not i["flags"] and i["rendition_url"] and not (i["year"] and i["year"] < film["min_year"])]
    rank = {"portrait": 0, "flora": 1, "sky": 2, "landscape": 3}
    ok.sort(key=lambda i: min([rank.get(s, 9) for s in i["subjects"]] or [9]))
    landscape_cap = int(caps.get("landscape_fraction", 1.0) * total)
    chosen, vehicles, city, landscape = [], 0, 0, 0
    per_author: dict[str, int] = {}
    for i in ok:
        if len(chosen) >= total:
            break
        if "per_author" in caps and per_author.get(i.get("author") or "", 0) >= caps["per_author"]:
            continue   # one photographer's rolls (one camera, one scanner) must not be the corpus
        if "vehicle" in i["subjects"] and "vehicle" in caps:
            if vehicles >= caps["vehicle"]:
                continue
            vehicles += 1
        elif i["subjects"] == ["city"] and "city_only" in caps:
            if city >= caps["city_only"]:
                continue
            city += 1
        if "landscape" in i["subjects"]:
            if landscape >= landscape_cap:
                continue
            landscape += 1
        per_author[i.get("author") or ""] = per_author.get(i.get("author") or "", 0) + 1
        chosen.append(i)
    return chosen


BOX_ISO = {"tri_x_400": 400, "tmax_100": 100, "hp5_plus": 400}
# Research runs take at most about 5-6 minutes each: a monochrome corpus run measures at most
# MONO_PER_SOURCE items per source and stops fetching after RUN_BUDGET_S seconds.
MONO_PER_SOURCE = 150
RUN_BUDGET_S = 330.0
DEFAULT_MONO_OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs", "film-look-development")


def mono_tags(item: dict, stock: str) -> dict:
    """pushed / filter_tag of a register item, from its recorded value or else its free text."""
    text = _text(item)
    return {"pushed": item["pushed"] if "pushed" in item else is_pushed(text, BOX_ISO[stock]),
            "filter_tag": item["filter_tag"] if "filter_tag" in item else bool(FILTER_TAG.search(text))}


def run_corpus_mono(register_path: str, work: str, out_path: str, stock: str) -> None:
    """Monochrome corpus run: per-image tone metrics, the main aggregate (box-speed, no strong filter,
    neutral), a separate pushed aggregate, and the counts of what was left out and why. The run's
    deadline is cleared afterwards, even on error."""
    global _DEADLINE
    try:
        _run_corpus_mono(register_path, work, out_path, stock)
    finally:
        _DEADLINE = None


def _run_corpus_mono(register_path: str, work: str, out_path: str, stock: str) -> None:
    from PIL import Image

    reg = json.load(open(register_path, encoding="utf-8"))
    os.makedirs(os.path.join(work, "crops"), exist_ok=True)
    recs, kept, failed = [], 0, 0
    global _DEADLINE
    start, per_source, budget_stop = time.monotonic(), {}, False
    _DEADLINE = start + RUN_BUDGET_S
    for item in select(reg["items"], FILMS[stock]):
        src = item.get("source", "commons")
        if per_source.get(src, 0) >= MONO_PER_SOURCE:
            continue
        if time.monotonic() - start > RUN_BUDGET_S:
            budget_stop = True
            break
        per_source[src] = per_source.get(src, 0) + 1
        try:
            img = Image.open(io.BytesIO(_fetch(item["rendition_url"]))).convert("RGB")
        except Exception as exc:  # noqa: BLE001 - one bad file does not stop the corpus
            print("skip", item["title"], exc)
            failed += 1
            continue
        m = measure_mono(np.asarray(img))
        recs.append({"title": item["title"], "source": item.get("source", "commons"), "subjects": item["subjects"],
                     "metrics": m, "mono": is_mono(m), **mono_tags(item, stock)})
        if kept < 12 and recs[-1]["mono"]:
            img.thumbnail((256, 256))
            img.save(os.path.join(work, "crops", f"ref_{kept:02d}.jpg"), quality=85)
            kept += 1
        time.sleep(0.4 if re.search(r"staticflickr\.com|cdn\.assets\.lomography\.com", item["rendition_url"] or "") else 1.5)
    neutral = [r_ for r_ in recs if r_["mono"]]
    main = [r_ for r_ in neutral if not r_["pushed"] and not r_["filter_tag"]]
    pushed = [r_ for r_ in neutral if r_["pushed"] and not r_["filter_tag"]]
    sources = sorted({r_["source"] for r_ in main})
    out = {
        "register": os.path.basename(register_path), "stock": stock, "mono": True,
        "residual_chroma_max": MONO_RESIDUAL_MAX, "band_edges": list(MONO_BAND_EDGES),
        "measured": len(recs), "failed": failed, "stopped_at_time_budget": budget_stop,
        "elapsed_s": round(time.monotonic() - start, 1),
        "dropped_not_mono": len(recs) - len(neutral),
        "filter_tagged": sum(1 for r_ in neutral if r_["filter_tag"]),
        "counts": {"main": len(main), "pushed": len(pushed)},
        "aggregate": aggregate_mono(main),
        "aggregate_pushed": aggregate_mono(pushed) if len(pushed) >= 3 else None,
        "by_source": {s: aggregate_mono([r_ for r_ in main if r_["source"] == s])
                      for s in sources if sum(1 for r_ in main if r_["source"] == s) >= 5},
        "items": [{"title": r_["title"], "source": r_["source"], "subjects": r_["subjects"], "pushed": r_["pushed"],
                   "filter_tag": r_["filter_tag"], "mono": r_["mono"], **r_["metrics"]} for r_ in recs],
    }
    with open(out_path, "w", encoding="utf-8") as f:
        json.dump(out, f, indent=1)
    print(f"measured {len(recs)} items ({len(main)} main, {len(pushed)} pushed, {out['filter_tagged']} filter-tagged, "
          f"{out['dropped_not_mono']} not monochrome), failed: {failed} -> {out_path}")


def run_corpus(register_path: str, work: str, out_path: str, stock: str = "kodachrome_64") -> None:
    if FILMS[stock].get("mono"):
        return run_corpus_mono(register_path, work, out_path, stock)
    from PIL import Image

    reg = json.load(open(register_path, encoding="utf-8"))
    os.makedirs(os.path.join(work, "crops"), exist_ok=True)
    results, kept, failed = [], 0, 0
    for item in select(reg["items"], FILMS[stock]):
        try:
            data = _fetch(item["rendition_url"])
            img = Image.open(io.BytesIO(data)).convert("RGB")
        except Exception as exc:  # noqa: BLE001 - one bad file does not stop the corpus
            print("skip", item["title"], exc)
            failed += 1
            continue
        rgb = np.asarray(img)
        m = measure(rgb)
        era = f"{(item['year'] // 10) * 10}s" if item["year"] else "unknown"
        source = item.get("source", "commons")
        results.append({"title": item["title"], "source": source, "era": era, "subjects": item["subjects"], "metrics": m})
        if kept < 12:
            img.thumbnail((256, 256))
            img.save(os.path.join(work, "crops", f"ref_{kept:02d}.jpg"), quality=85)
            kept += 1
        time.sleep(0.4 if re.search(r"staticflickr\.com|cdn\.assets\.lomography\.com", item["rendition_url"] or "") else 1.5)
    metrics = [r["metrics"] for r in results]
    eras = sorted({r["era"] for r in results})
    sources = sorted({r["source"] for r in results})
    out = {
        "register": os.path.basename(register_path),
        "stock": stock,
        "measured": len(results),
        "failed": failed,
        "excluded_flagged": sum(1 for i in reg["items"] if i["flags"]),
        "aggregate": aggregate(metrics),
        "by_source": {s: aggregate([r["metrics"] for r in results if r["source"] == s])
                      for s in sources if sum(1 for r in results if r["source"] == s) >= 5},
        "by_era": {e: aggregate([r["metrics"] for r in results if r["era"] == e])
                   for e in eras if sum(1 for r in results if r["era"] == e) >= 5},
        "items": [{"title": r["title"], "source": r["source"], "era": r["era"], "subjects": r["subjects"],
                   "shadow_depth_l": r["metrics"]["shadow_depth_l"],
                   "family_c50": {k: v["c50"] for k, v in r["metrics"]["families"].items() if v["share"] >= 0.01}}
                  for r in results],
    }
    with open(out_path, "w", encoding="utf-8") as f:
        json.dump(out, f, indent=1)
    print(f"measured {len(results)} items, failed: {failed} -> {out_path}")


def measure_files(paths: list[str]) -> None:
    from PIL import Image

    print(json.dumps({p: measure(np.asarray(Image.open(p).convert("RGB"))) for p in paths}, indent=1))


if __name__ == "__main__":
    if "--self-test" in sys.argv:
        self_test()
    elif len(sys.argv) >= 5 and sys.argv[1] == "register" and sys.argv[2] == "--stock":
        build_register(sys.argv[4], sys.argv[3])
    elif len(sys.argv) >= 3 and sys.argv[1] == "register":
        build_register(sys.argv[2])
    elif len(sys.argv) >= 7 and sys.argv[1] == "corpus" and sys.argv[2] == "--stock":
        run_corpus(sys.argv[4], sys.argv[5], sys.argv[6], sys.argv[3])
    elif len(sys.argv) >= 5 and sys.argv[1] == "corpus":
        run_corpus(sys.argv[2], sys.argv[3], sys.argv[4])
    elif len(sys.argv) >= 7 and sys.argv[1] == "measure" and "--mono" in sys.argv and sys.argv[2] == "--stock":
        # measure --stock STOCK --mono REGISTER.json WORK_DIR [OUT.json]
        args = [a for a in sys.argv[3:] if a != "--mono"]
        stock = args[0]
        default_out = os.path.normpath(os.path.join(DEFAULT_MONO_OUT, f"{stock}-reference-metrics.json"))
        run_corpus_mono(args[1], args[2], args[3] if len(args) > 3 else default_out, stock)
    elif len(sys.argv) >= 4 and sys.argv[1] == "measure" and sys.argv[2] == "--mono":
        from PIL import Image   # measure --mono IMAGE ...: tone metrics of local renders
        print(json.dumps({p: measure_mono(np.asarray(Image.open(p).convert("RGB"))) for p in sys.argv[3:]}, indent=1))
    elif len(sys.argv) >= 3 and sys.argv[1] == "measure":
        measure_files(sys.argv[2:])
    else:
        print(__doc__)
