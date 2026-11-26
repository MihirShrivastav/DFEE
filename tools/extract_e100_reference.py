"""Audit the pinned E100 chart; retain a small crop and vector coordinates only."""

import argparse
import hashlib
import json
from pathlib import Path
import urllib.request
import bisect

import fitz

URL = "https://www.kodakprofessional.com/sites/default/files/wysiwyg/pro/resources/e4000_ektachrome_100.pdf"
SHA256 = "d6e6fa1497c4fc16010997b1a8510d9df3b4692e34c48599c8a4338d5768fab6"


def sample_polyline(points, x):
    if any(b[0] <= a[0] for a, b in zip(points, points[1:])):
        raise ValueError("Curve is not a strictly x-ordered polyline")
    if not points[0][0] <= x <= points[-1][0]:
        raise ValueError("Requested sample outside vector support")
    j = max(1, bisect.bisect_left([p[0] for p in points], x))
    a, b = points[j - 1], points[j]
    return a[1] + (b[1] - a[1]) * (x - a[0]) / (b[0] - a[0])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if args.output.exists():
        raise ValueError("Choose a new output directory")
    with urllib.request.urlopen(URL, timeout=45) as response:
        data = response.read(4 * 1024 * 1024 + 1)
    if len(data) > 4 * 1024 * 1024 or hashlib.sha256(data).hexdigest() != SHA256:
        raise ValueError("E100 PDF hash/size mismatch")
    document = fitz.open(stream=data, filetype="pdf")
    page = document[2]
    drawings = page.get_drawings()
    # Printed axis ticks, not text bounding-box centers. Page coordinates grow down.
    x0, x3 = drawings[54]["rect"].x0, drawings[62]["rect"].x0
    y0, y4 = drawings[59]["rect"].y0, drawings[63]["rect"].y0
    if abs(x0 - 368.719) > .002 or abs(x3 - 507.613) > .002:
        raise ValueError("Unexpected chart registration")
    report = {"source_url": URL, "source_sha256": SHA256, "page": 3,
              "paths": {}, "text": [], "sampled_curves": {},
              "axes": {"x_at_log_h_minus3": x0, "x_at_log_h_0": x3,
                       "y_at_density_0": y0, "y_at_density_4": y4},
              "sampling": "linear interpolation along original vector polylines; rounded to 4 decimals",
              "reference_log_h": -1.4, "reference_evidence": "authored coordinate reference, not ISO calibration"}
    for index in (64, 65, 66):
        path = drawings[index]
        report["paths"][index] = {
            "bounds": list(path["rect"]),
            "items": [[item[0], *[list(point) if isinstance(point, fitz.Point)
                                     else point for point in item[1:]]]
                      for item in path["items"]],
        }
        if any(item[0] != "l" for item in path["items"]):
            raise ValueError("Expected original straight-segment curve")
        points = [list(path["items"][0][1])] + [list(item[2]) for item in path["items"]]
        record = {64: "red", 65: "green", 66: "blue"}[index]
        samples = []
        for k in range(15):
            log_h = round(-2.8 + .2 * k, 1)
            x = x0 + (log_h + 3) * (x3 - x0) / 3
            density = (y0 - sample_polyline(points, x)) * 4 / (y0 - y4)
            samples.append([log_h, round(density, 4)])
        if any(b[1] > a[1] for a, b in zip(samples, samples[1:])):
            raise ValueError("Reversal samples must not rise in density")
        report["sampled_curves"][record] = samples
    for block in page.get_text("dict")["blocks"]:
        for line in block.get("lines", []):
            for span in line["spans"]:
                if span["bbox"][1] > 330 and span["bbox"][0] > 315:
                    report["text"].append({"text": span["text"], "bbox": span["bbox"]})
    args.output.mkdir(parents=True)
    (args.output / "source-audit.json").write_text(json.dumps(report, indent=2) + "\n", encoding="ascii")
    page.get_pixmap(matrix=fitz.Matrix(3, 3), clip=fitz.Rect(325, 325, 550, 590)).save(
        args.output / "e100-chart.png")
    print(json.dumps({"sha256": SHA256, "axes": report["axes"],
                      "sampled_curves": report["sampled_curves"]}))


if __name__ == "__main__":
    main()
