"""Read-only extraction of the neutral curves in Kodak E-4050 (January 2025).

Requires PyMuPDF. Prints JSON; never edits profiles or downloads third-party data.
Usage: python extract_portra_density.py path/to/e4050.pdf
"""

import argparse
import hashlib
import json
from pathlib import Path

import fitz


EXPECTED_SHA256 = "70b15171673c5d01505f58ace448995ad72acbe5e401d1966563a61ac0712838"
GRID = [-3.44, -3, -2.5, -2, -1.5, -1.44, -1, -0.5, 0, 0.56]


def extract(path: Path) -> dict:
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    if digest != EXPECTED_SHA256:
        raise ValueError("PDF differs from the reviewed source; inspect its axes/curves before updating extraction")
    with fitz.open(path) as document:
        drawings = document[3].get_drawings()
    paths = [item for item in drawings if 95 < item["rect"].x0 and item["rect"].x1 < 255
             and 140 < item["rect"].y0 and item["rect"].y1 < 280 and item["rect"].width > 80]
    paths.sort(key=lambda item: item["rect"].y0, reverse=True)
    if len(paths) != 3 or any(segment[0] != "l" for item in paths for segment in item["items"]):
        raise ValueError("Expected exactly three line-segment characteristic curves")
    # Verified against the rendered page: X=-4..1, Y=0..4 density.
    left, right, top, bottom = 81.163, 265.612, 102.853, 287.368
    curves = {}
    for name, item in zip(("red", "green", "blue"), paths):
        points = [item["items"][0][1]] + [segment[2] for segment in item["items"]]
        samples = []
        for log_h in GRID:
            x = left + (log_h + 4) * (right - left) / 5
            index = next((i for i in range(len(points) - 1) if points[i].x <= x <= points[i + 1].x), None)
            if index is None:
                if x < points[0].x - 0.05 or x > points[-1].x + 0.05:
                    raise ValueError("Requested sample is outside the plotted curve")
                index = 0 if x < points[0].x else len(points) - 2
            a, b = points[index:index + 2]
            fraction = min(1, max(0, (x - a.x) / (b.x - a.x)))
            y = a.y + fraction * (b.y - a.y)
            samples.append([log_h, round((bottom - y) * 4 / (bottom - top), 4)])
        curves[name] = samples
    return {"source_sha256": digest, "page": 4, "densitometry": "Status M", "curves": curves}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pdf", type=Path)
    args = parser.parse_args()
    print(json.dumps(extract(args.pdf), indent=2))
