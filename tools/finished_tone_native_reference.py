"""Generate/verify compact native tonal controls under the research storage guard."""

import argparse
import json
from pathlib import Path
import subprocess
import sys

if str(Path(__file__).resolve().parents[1]) not in sys.path:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from tools import finished_tone_reference as reference
from tools import float_raw_reference as raw
from tools import research_storage
from tools.clipped_highlight_reference import digest
from tools.halation_reference import save_json


def run(output):
    output = research_storage.validate_output(reference.REPO, output)
    output.mkdir()
    source = output / "controls"
    native_hash = digest(raw.EXE)
    subprocess.run([str(raw.EXE), "--self-test", str(source)], check=True, capture_output=True)
    original = source / "report.json"
    report = json.loads(original.read_text())
    compact = {"schema": report["schema"], "status": report["status"],
        "native_sha256": native_hash, "original_report_sha256": digest(original),
        "curve01_controls": {k: report["curve01_controls"][k] for k in
            ("identity", "curve01-gentle", "curve01-standard", "curve01-firm")},
        "finished_tone_controls": report["finished_tone_controls"]}
    path = output / "native-controls.json"
    save_json(path, compact)
    reference.run(output / "verification", path)
    verified = json.loads((output / "verification/report.json").read_text())
    if (not isinstance(verified["proposal_native_verification"], dict)
            or verified["proposal_native_verification"].get("passed") is not True
            or not verified["results"]["proposal"]["target_passed"]):
        raise ValueError("Native candidate/target qualification failed")
    if digest(raw.EXE) != native_hash or research_storage.is_link(original):
        raise ValueError("Producer changed or linked output")
    original.unlink()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    run(args.output)
