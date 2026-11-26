"""Small visual source index, not film input; use the research storage guard."""

import argparse
from pathlib import Path
import sys

import cv2
import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import research_storage
from tools.halation_reference import save_json


def run(output):
    output = research_storage.validate_output(REPO, output)
    files = sorted(Path("E:/new_raws").glob("*.tif"))
    output.mkdir()
    sheet = np.full((((len(files) + 4) // 5) * 190, 5 * 260, 3), 28, np.uint8)
    entries = []
    for i, path in enumerate(files):
        image = cv2.imread(str(path), cv2.IMREAD_REDUCED_COLOR_8)
        if image is None:
            raise ValueError(f"Cannot inspect {path.name}")
        h, w = image.shape[:2]
        scale = min(250 / w, 155 / h)
        thumb = cv2.resize(image, (max(1, round(w * scale)), max(1, round(h * scale))), interpolation=cv2.INTER_AREA)
        x, y = i % 5 * 260, i // 5 * 190
        sheet[y:y + thumb.shape[0], x:x + thumb.shape[1]] = thumb
        label = f"{i}: {path.stem}"
        cv2.putText(sheet, label[:34], (x + 3, y + 177), cv2.FONT_HERSHEY_SIMPLEX, .35, (230, 230, 230), 1, cv2.LINE_AA)
        entries.append({"index": i, "source": str(path)})
    if not cv2.imwrite(str(output / "contact.png"), sheet):
        raise RuntimeError("Contact image write failed")
    save_json(output / "report.json", {"purpose": "source_identification_only_not_technical_or_color_reference", "entries": entries})


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    run(parser.parse_args().output)
