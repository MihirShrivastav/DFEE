"""Compare grain visibility within previews and fitted exports, not pixel parity."""
import argparse
import hashlib
import json
from pathlib import Path
import statistics

from PIL import Image, ImageDraw


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def residual_stats(on, off, region):
    if on.size != off.size:
        raise ValueError("grain on/off dimensions differ")
    left, top, right, bottom = region
    if not (0 <= left < right <= on.width and 0 <= top < bottom <= on.height):
        raise ValueError("residual region outside image")
    a = on.convert("RGB").crop(region).tobytes()
    b = off.convert("RGB").crop(region).tobytes()
    values = [sum(w * (a[i+c]-b[i+c]) for c, w in enumerate((0.2126, 0.7152, 0.0722)))
              for i in range(0, len(a), 3)]
    return {"mean": statistics.fmean(values), "stddev": statistics.pstdev(values)}


def compare(before, after, output, regions):
    if output.exists():
        raise ValueError("comparison output must be new")
    for setting in ("off", "default", "size_100", "size_150"):
        if output.with_name(output.stem + "_" + setting + ".png").exists():
            raise ValueError("review image output must be new")
    reports = [json.loads((root / "report.json").read_text()) for root in (before, after)]
    if any(report["status"] != "complete" for report in reports):
        raise ValueError("both native reports must be complete")
    result = {"schema": "dfee.grain-preview-comparison.v1", "regions": regions,
              "units": "decoded RGB8 luma byte levels",
              "limitations": ["JPEG, draft processing, nonlinear grain and Lanczos versus box filtering differ.",
                              "Residuals are measured within each view, not cross-view pixel parity."],
              "reports": [digest(root / "report.json") for root in (before, after)], "settings": {}}
    preview_off = []
    fitted_off = []
    for root in (before, after):
        with Image.open(root / "preview_off.jpg") as image:
            preview_off.append(image.convert("RGB"))
        with Image.open(root / "raw_off.tif") as image:
            fitted_off.append(image.convert("RGB").resize(preview_off[-1].size, Image.Resampling.LANCZOS))
    for setting in ("off", "default", "size_100", "size_150"):
        exports = [root / f"raw_{setting}.tif" for root in (before, after)]
        row = {"export_hashes": [digest(path) for path in exports], "views": {},
               "preview_hashes": [digest(root / f"preview_{setting}.jpg") for root in (before, after)]}
        row["export_exact"] = row["export_hashes"][0] == row["export_hashes"][1]
        panels = []
        for index, root in enumerate((before, after)):
            with Image.open(root / f"preview_{setting}.jpg") as image:
                preview = image.convert("RGB")
            with Image.open(exports[index]) as image:
                fitted = image.convert("RGB").resize(preview.size, Image.Resampling.LANCZOS)
            key = "before" if index == 0 else "after"
            row["views"][key] = {
                name: {"preview": residual_stats(preview, preview_off[index], region),
                       "fitted_export": residual_stats(fitted, fitted_off[index], region)}
                for name, region in regions.items()}
            panels.extend(((key + " preview", preview), (key + " fitted export", fitted)))
        width, height = panels[0][1].size
        sheet = Image.new("RGB", (width * 4, height + 28), "#202020")
        draw = ImageDraw.Draw(sheet)
        for index, (label, image) in enumerate(panels):
            draw.text((index*width + 8, 8), label, fill="white")
            sheet.paste(image, (index*width, 28))
        sheet.save(output.with_name(output.stem + "_" + setting + ".png"))
        result["settings"][setting] = row
    with output.open("x", encoding="utf-8") as stream:
        json.dump(result, stream, indent=2, allow_nan=False)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--before", required=True, type=Path)
    parser.add_argument("--after", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--scene", required=True, choices=("portrait", "outdoor"))
    args = parser.parse_args()
    regions = ({"background": (538, 174, 632, 268)} if args.scene == "portrait" else
               {"hood": (390, 215, 470, 250), "road": (100, 300, 180, 360)})
    result = compare(args.before, args.after, args.output, regions)
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
