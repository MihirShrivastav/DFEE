"""Kodachrome reference corpus: provenance register and colour metrics.

The same measure() is used for reference scans and for FilmLab renders, so the two can be
compared family by family (docs/superpowers/specs/2026-12-12-reversal-pipeline-design.md).
References are studied and measured only: no reference image is committed or shipped.

Commands (python with numpy and Pillow; run from a scratch directory, the downloads are
untrusted data):
    python tools/reversal_reference_metrics.py --self-test
    python tools/reversal_reference_metrics.py register OUT_REGISTER.json
        Builds the provenance register from Wikimedia Commons files whose title,
        description or categories name Kodachrome 64 (licence, author, date, source URL).
    python tools/reversal_reference_metrics.py corpus REGISTER.json WORK_DIR OUT_METRICS.json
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


K64 = re.compile(r"kodachrome\s*64|\bK-?64\b|\bPKR\b|\bKR\s?64\b", re.I)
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


def build_register(out_path: str) -> None:
    titles: list[str] = []
    offset = 0
    while offset is not None and len(titles) < 600:
        d = _api({"action": "query", "list": "search", "srsearch": '"Kodachrome 64"', "srnamespace": 6,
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
            desc = _strip(meta.get("ImageDescription", {}).get("value", ""))
            cats = " ".join(c["title"] for c in page.get("categories", []))
            text = " ".join((page["title"], desc, cats))
            if not K64.search(text):
                continue
            date = _strip(meta.get("DateTimeOriginal", {}).get("value", ""))
            year = re.search(r"(19[3-9]\d|20[0-2]\d)", date)
            items.append({
                "title": page["title"],
                "source_url": info.get("descriptionurl"),
                "rendition_url": info.get("thumburl"),
                "licence": _strip(meta.get("LicenseShortName", {}).get("value", "")),
                "author": _strip(meta.get("Artist", {}).get("value", ""))[:120],
                "date": date[:40],
                "year": int(year.group(1)) if year else None,
                "claimed_film": "Kodachrome 64",
                "claim_text": K64.search(text).group(0),
                "subjects": [k for k, pat in SUBJECTS.items() if re.search(pat, text, re.I)],
                "flags": [f for f, pat in (("possibly_edited", EDITED), ("possibly_faded", FADED)) if pat.search(text)],
                "description": desc[:240],
            })
        time.sleep(2.0)
    with open(out_path, "w", encoding="utf-8") as f:
        json.dump({"source": "Wikimedia Commons search \"Kodachrome 64\" (file namespace)",
                   "built": time.strftime("%Y-%m-%d"), "count": len(items), "items": items}, f, indent=1)
    print(f"register: {len(items)} items -> {out_path}")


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


def select(items: list[dict], total: int = 100) -> list[dict]:
    """A subject-balanced sample: Commons' Kodachrome 64 files are mostly railways and streets.
    Flagged (edited/faded) items, items without a rendition, and items dated before 1974 (when
    Kodachrome 64 was introduced) are left out; then portraits, flora, sky and landscape come
    first, vehicles are capped at 25 and city-only views at 30. Deterministic (register order)."""
    ok = [i for i in items if not i["flags"] and i["rendition_url"] and not (i["year"] and i["year"] < 1974)]
    rank = {"portrait": 0, "flora": 1, "sky": 2, "landscape": 3}
    ok.sort(key=lambda i: min([rank.get(s, 9) for s in i["subjects"]] or [9]))
    chosen, vehicles, city = [], 0, 0
    for i in ok:
        if len(chosen) >= total:
            break
        if "vehicle" in i["subjects"]:
            if vehicles >= 25:
                continue
            vehicles += 1
        elif i["subjects"] == ["city"]:
            if city >= 30:
                continue
            city += 1
        chosen.append(i)
    return chosen


def run_corpus(register_path: str, work: str, out_path: str) -> None:
    from PIL import Image

    reg = json.load(open(register_path, encoding="utf-8"))
    os.makedirs(os.path.join(work, "crops"), exist_ok=True)
    results, kept = [], 0
    for item in select(reg["items"]):
        try:
            data = _fetch(item["rendition_url"])
            img = Image.open(io.BytesIO(data)).convert("RGB")
        except Exception as exc:  # noqa: BLE001 - one bad file does not stop the corpus
            print("skip", item["title"], exc)
            continue
        rgb = np.asarray(img)
        m = measure(rgb)
        era = f"{(item['year'] // 10) * 10}s" if item["year"] else "unknown"
        results.append({"title": item["title"], "era": era, "subjects": item["subjects"], "metrics": m})
        if kept < 12:
            img.thumbnail((256, 256))
            img.save(os.path.join(work, "crops", f"ref_{kept:02d}.jpg"), quality=85)
            kept += 1
        time.sleep(1.5)
    metrics = [r["metrics"] for r in results]
    eras = sorted({r["era"] for r in results})
    out = {
        "register": os.path.basename(register_path),
        "measured": len(results),
        "excluded_flagged": sum(1 for i in reg["items"] if i["flags"]),
        "aggregate": aggregate(metrics),
        "by_era": {e: aggregate([r["metrics"] for r in results if r["era"] == e])
                   for e in eras if sum(1 for r in results if r["era"] == e) >= 5},
        "items": [{"title": r["title"], "era": r["era"], "subjects": r["subjects"],
                   "shadow_depth_l": r["metrics"]["shadow_depth_l"],
                   "family_c50": {k: v["c50"] for k, v in r["metrics"]["families"].items() if v["share"] >= 0.01}}
                  for r in results],
    }
    with open(out_path, "w", encoding="utf-8") as f:
        json.dump(out, f, indent=1)
    print(f"measured {len(results)} items -> {out_path}")


def measure_files(paths: list[str]) -> None:
    from PIL import Image

    print(json.dumps({p: measure(np.asarray(Image.open(p).convert("RGB"))) for p in paths}, indent=1))


if __name__ == "__main__":
    if "--self-test" in sys.argv:
        self_test()
    elif len(sys.argv) >= 3 and sys.argv[1] == "register":
        build_register(sys.argv[2])
    elif len(sys.argv) >= 5 and sys.argv[1] == "corpus":
        run_corpus(sys.argv[2], sys.argv[3], sys.argv[4])
    elif len(sys.argv) >= 3 and sys.argv[1] == "measure":
        measure_files(sys.argv[2:])
    else:
        print(__doc__)
