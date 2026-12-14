"""Reference register from a Lomography film gallery, in the format of reversal_reference_metrics.

usage:
    python tools/lomography_reference_register.py --self-test
    python tools/lomography_reference_register.py STOCK FILM_SLUG OUT_REGISTER.json [MAX_PHOTOS]

Example:
    python tools/lomography_reference_register.py ektachrome_100 871911977-kodak-ektachrome-e100 \
        test-outputs/e100-lomo/register.json 150

Samples the film's "Recent" listing (not the curated "Selected" one, which favours striking and
processed frames), then each photo page: photographer, upload date, year, camera, lens, albums,
tags, description and the 800 px rendition. The Lomography film field is the film claim, so the
stock's film_re is not applied; its exclude_re and the Lomography exclusions below are applied to
the free text (description, tags, albums). Paths stay inside what lomography.com/robots.txt
allows (/films/.../photos), one request at a time with a short pause.

Lomography photos are not Creative Commons. They are fetched to be measured. The register keeps
links and metadata, the corpus keeps metrics and at most 12 small working crops, and no image is
committed.
"""
from __future__ import annotations

import html
import json
import re
import sys
import time

sys.path.insert(0, __file__.rsplit("tools", 1)[0] + "tools")
import reversal_reference_metrics as r  # noqa: E402

BASE = "https://www.lomography.com"
PAUSE = 0.3   # one request at a time; keeps a 150-photo register to about two minutes
LISTING_PAGES = 25   # spread the sample over the whole listing, a few photos per page
# Processes and treatments that change the film's own rendering.
LOMO_EXCLUDE = re.compile(r"double\s*-?\s*exp|multi(ple)?\s*-?\s*exp|\bdx\b|\bpush(ed)?\b|\bpull(ed)?\b|[+-]\s*\d\s*stops?"
                          r"|film\s*-?\s*soup|souped|infrared|\bir\b|split\s*-?\s*zer|sprocket|light\s*-?\s*leak|bleach"
                          r"|caffenol|\becn\b|\bcolorkiller\b|\bpurple\b.*\blomo|lomochrome|turquoise|metropolis", re.I)


def _field(page: str, label: str) -> str | None:
    """The value after a 'Label:' entry in the photo-detail list (link text or plain text)."""
    m = re.search(re.escape(label) + r":\s*</[^>]+>\s*(?:<[^>]+>\s*)*([^<]+)", page)
    return html.unescape(m.group(1)).strip() if m else None


def parse_photo(page: str) -> dict:
    meta = lambda p: (re.search(r'<meta property="og:' + p + r'" content="([^"]*)"', page) or [None, None])[1]  # noqa: E731
    tags = sorted({t.replace("-", " ") for t in re.findall(r'href="/tags/\d+-([^"/]+)/photos"', page)})
    albums = _field(page, "Albums")
    desc = html.unescape(meta("description") or "")
    year = _field(page, "Year")
    uploaded = _field(page, "Uploaded")
    return {
        "source": "lomography",
        "title": html.unescape(meta("title") or ""),
        "source_url": meta("url"),
        "rendition_url": html.unescape(meta("image") or "") or None,
        "licence": "Lomography member upload, all rights reserved (measured only, not redistributed)",
        "author": _field(page, "Photographer"),
        "date": uploaded,
        "year": int(year) if year and year.isdigit() else r._year(uploaded or ""),
        "description": desc,
        "tags": tags + ([albums] if albums else []),
        "camera": _field(page, "Camera"),
        "lens": _field(page, "Lens"),
        "film_field": _field(page, "Film"),
        "flickr_id": None,
    }


def listing_ids(page: str, slug: str) -> list[str]:
    seen, out = set(), []
    for pid in re.findall(r'href="/films/' + re.escape(slug) + r'/photos/(\d+)\?order=recent"', page):
        if pid not in seen:
            seen.add(pid)
            out.append(pid)
    return out


def build(stock: str, slug: str, out_path: str, max_photos: int = 150) -> None:
    film = r.FILMS[stock]
    film_name = slug.split("-", 1)[1].replace("-", " ")   # "871911977-kodak-ektachrome-e100" -> "kodak ektachrome e100"
    items, excluded, wrong_film = [], 0, 0
    # The newest uploads come in whole rolls from a few members, so the sample is spread over the
    # whole "Recent" listing: LISTING_PAGES evenly spaced pages, a few photos from each.
    first = r._fetch(f"{BASE}/films/{slug}/photos?order=recent").decode("utf-8", "replace")
    per_page = max(1, len(listing_ids(first, slug)))
    total = re.search(r"over\s*(?:<[^>]+>\s*)*([\d,]+)\s*(?:<[^>]+>\s*)*photos", first)
    n_pages = max(1, -(-int(total.group(1).replace(",", "")) // per_page)) if total else 1
    pages = sorted({1 + round(k * (n_pages - 1) / max(1, LISTING_PAGES - 1)) for k in range(LISTING_PAGES)})
    take = -(-max_photos // len(pages))
    ids: list[str] = []
    for page_no in pages:
        try:   # the photo count is approximate, so the last estimated page may not exist
            page = first if page_no == 1 else r._fetch(f"{BASE}/films/{slug}/photos?order=recent&page={page_no}").decode("utf-8", "replace")
        except Exception as exc:  # noqa: BLE001
            print("listing page", page_no, exc)
            continue
        on_page = listing_ids(page, slug)
        step = max(1, len(on_page) // take)
        ids += [i for i in on_page[::step][:take] if i not in ids]
        time.sleep(PAUSE)
    print(f"{n_pages} listing pages of {per_page}; sampled pages {pages[0]}..{pages[-1]} ({len(pages)})")
    for pid in ids[:max_photos]:
        try:
            item = parse_photo(r._fetch(f"{BASE}/films/{slug}/photos/{pid}?order=recent").decode("utf-8", "replace"))
        except Exception as exc:  # noqa: BLE001 - one bad page does not stop the register
            print("skip", pid, exc)
            continue
        finally:
            time.sleep(PAUSE)
        if (item["film_field"] or "").lower() != film_name:
            wrong_film += 1
            continue
        # Uncaptioned photos get "Camera · Film · Lens · Country" as their description; film
        # cameras such as "Canon EOS 5" must not trip the digital-camera exclusions.
        desc = item["description"]
        for known in (item["camera"], item["lens"], item["film_field"]):
            if known:
                desc = desc.replace(known, " ")
        free = " ".join([desc, " ".join(item["tags"])])
        if (film["exclude_re"] is not None and film["exclude_re"].search(free)) or LOMO_EXCLUDE.search(free):
            excluded += 1
            continue
        item["claimed_film"] = film["claimed_film"]
        item["claim_text"] = f"Lomography film field: {item['film_field']}"
        text = " ".join([item["title"], free])
        item["subjects"] = r._subjects(text)
        item["flags"] = [f for f, pat in (("possibly_edited", r.EDITED), ("possibly_faded", r.FADED)) if pat.search(free)]
        items.append(item)
    out = {"stock": stock, "sources": {"lomography": [f"{BASE}/films/{slug}/photos?order=recent"]},
           "built": time.strftime("%Y-%m-%d"), "count": len(items),
           "dropped": {"excluded": excluded, "wrong_film": wrong_film}, "by_source": {"lomography": len(items)},
           "items": items}
    with open(out_path, "w", encoding="utf-8") as f:
        json.dump(out, f, indent=1, ensure_ascii=False)
    print(f"lomography register: {len(items)} items from {len(ids[:max_photos])} pages "
          f"({excluded} excluded, {wrong_film} wrong film) -> {out_path}")


def self_test() -> None:
    page = ('<meta property="og:title" content="Photo by someone">'
            '<meta property="og:description" content="Canon A-1 · Kodak Ektachrome E100 · United States">'
            '<meta property="og:url" content="https://www.lomography.com/photos/1">'
            '<meta property="og:image" content="https://cdn.assets.lomography.com/a/b/800x1200x1.jpg?auth=x&amp;y=1">'
            '<dt>Photographer:</dt> <dd><a href="/homes/someone">someone</a></dd>'
            '<dt>Uploaded:</dt> <dd>2026-12-04</dd><dt>Camera:</dt> <dd><a href="/cameras/1-canon-a-1/photos">Canon A-1</a></dd>'
            '<dt>Film:</dt> <dd><a href="/films/871911977-kodak-ektachrome-e100/photos">Kodak Ektachrome E100</a></dd>'
            '<dt>Year:</dt> <dd><a href="/dates/187-2026/photos">2026</a></dd>'
            '<a href="/tags/918-color/photos">color</a><a href="/tags/373-slide/photos">slide</a>')
    p = parse_photo(page)
    assert p["author"] == "someone" and p["year"] == 2026 and p["camera"] == "Canon A-1", p
    assert p["film_field"] == "Kodak Ektachrome E100" and p["tags"] == ["color", "slide"], p
    assert p["rendition_url"].endswith("auth=x&y=1"), p
    assert listing_ids('href="/films/s/photos/5?order=recent" href="/films/s/photos/5?order=recent" '
                       'href="/films/s/photos/7?order=recent"', "s") == ["5", "7"]
    for t in ("double exposure", "pushed +1", "film soup", "redscale", "xpro", "lomochrome purple"):
        free = t
        assert LOMO_EXCLUDE.search(free) or r.FILMS["ektachrome_100"]["exclude_re"].search(free), t
    assert not LOMO_EXCLUDE.search("color slide beach summer")
    print("self-test passed")


if __name__ == "__main__":
    if "--self-test" in sys.argv:
        self_test()
    elif len(sys.argv) >= 4:
        build(sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4]) if len(sys.argv) > 4 else 150)
    else:
        print(__doc__)
