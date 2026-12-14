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
    print("self-test passed")


# ---- Register (Wikimedia Commons) ----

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
    while offset is not None and len(titles) < 600:
        d = _api({"action": "query", "list": "search", "srsearch": query, "srnamespace": 6,
                  "srlimit": 100, "sroffset": offset})
        if "query" not in d:   # Commons may refuse deep offsets; keep what was listed
            print("search stopped:", d.get("error", {}).get("code", d))
            break
        titles += [x["title"] for x in d["query"]["search"]]
        offset = d.get("continue", {}).get("sroffset")
        time.sleep(2.0)
    items = []
    for i in range(0, len(titles), 40):
        d = _api({"action": "query", "titles": "|".join(titles[i:i + 40]), "prop": "imageinfo|categories",
                  "iiprop": "url|extmetadata|size|mime", "iiurlwidth": 800, "cllimit": "max"})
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
    film = FILMS[stock]
    found = []
    for q in film["commons_queries"]:
        found += commons_items(q)
    for q in film["openverse_queries"]:
        found += openverse_items(q)
    kept = [i for i in found if eligible(i, film)]
    unique = dedupe(kept)
    items = []
    for i in unique:
        text = _text(i)
        i["claimed_film"] = film["claimed_film"]
        i["claim_text"] = film["film_re"].search(text).group(0)
        i["subjects"] = _subjects(text)
        i["flags"] = [f for f, pat in (("possibly_edited", EDITED), ("possibly_faded", FADED)) if pat.search(text)]
        i.pop("categories", None)
        items.append(i)
    with open(out_path, "w", encoding="utf-8") as f:
        json.dump({"stock": stock, "sources": {"commons": film["commons_queries"], "openverse": film["openverse_queries"]},
                   "built": time.strftime("%Y-%m-%d"), "count": len(items),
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


def run_corpus(register_path: str, work: str, out_path: str, stock: str = "kodachrome_64") -> None:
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
    elif len(sys.argv) >= 3 and sys.argv[1] == "measure":
        measure_files(sys.argv[2:])
    else:
        print(__doc__)
