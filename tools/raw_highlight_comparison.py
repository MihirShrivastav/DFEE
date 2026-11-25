"""Compare unchanged RAW developers on explicit source files, without film effects."""

import argparse
import json
import logging
from pathlib import Path
import subprocess
import sys
import time

import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import raw_baseline_reference as baseline
from tools import research_storage
from tools.clipped_highlight_reference import digest, load_crop, panel
from tools.halation_reference import save_json

EXE = REPO / "cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_highlight_comparison.exe"
LOG = logging.getLogger("raw-highlight-comparison")


def validate_native(report):
    if report.get("schema") != "dfee.highlight-comparison-input.v1" or report.get("status") != "complete":
        raise ValueError("Incomplete highlight comparison input")
    if report.get("film_applied") is not False or report.get("scene_ev") != 0:
        raise ValueError("Unexpected processing in no-film comparison")
    if report.get("adobe_storage") != "already_srgb_encoded_no_second_encoding":
        raise ValueError("Unknown Adobe comparison encoding")
    for i, crop in enumerate(report["crops"]):
        if crop["technical"] != f"crop_{i}_technical.pfm" or crop["adobe"] != f"crop_{i}_adobe.pfm":
            raise ValueError("Unexpected native crop filenames")
    return baseline.matrix3(report["context"]["camera_to_working_matrix"])


def comparison(scene, adobe, view):
    baseline.rgb_array(adobe)
    if scene.shape != adobe.shape:
        raise ValueError("Comparison developers disagree on geometry")
    rows = []
    for ev in (-2, 0, 2):
        rows.append(np.concatenate([
            panel(baseline.legacy_view(scene, ev), f"Clipped technical sRGB {ev:+d} EV"),
            panel(view.render(scene, ev), f"Technical ACES {ev:+d} EV"),
            panel(adobe, "Adobe-compatible (fixed original exposure)")], axis=1))
    return np.concatenate(rows, axis=0)


def case(raw, output, view):
    output.mkdir()
    source_hash = digest(raw)
    command = [str(EXE), str(REPO), str(raw.resolve()), str(output / "native")]
    started = time.perf_counter()
    subprocess.run(command, cwd=REPO, check=True)
    native = output / "native"
    metadata = json.loads((native / "report.json").read_text())
    matrix = validate_native(metadata)
    files = ["technical_overview.pfm", "adobe_overview.pfm"]
    comparisons = [baseline.write_png(output / "overview.png", comparison(
        load_crop(native, files[0]), load_crop(native, files[1]), view))]
    points = []
    for i, crop in enumerate(metadata["crops"]):
        np.testing.assert_allclose(matrix @ np.asarray(crop["camera_rgb"]), crop["technical_prophoto"],
                                   atol=5e-7, rtol=3e-7)
        scene = load_crop(native, crop["technical"])
        adobe = load_crop(native, crop["adobe"])
        if list(scene.shape) != [384, 384, 3]:
            raise ValueError("Expected native-scale 384-square crop")
        comparisons.append(baseline.write_png(output / f"highlight_{i}.png", comparison(scene, adobe, view)))
        files.extend((crop["technical"], crop["adobe"]))
        points.append({"point_xy": crop["point_xy"], "camera_rgb": crop["camera_rgb"],
                       "technical_prophoto": crop["technical_prophoto"],
                       "aces_encoded_rgb_by_ev": {str(ev): view.render(np.array(crop["technical_prophoto"])
                                                          .reshape(1,1,3), ev)[0,0].tolist()
                                                   for ev in (-2,0,2)},
                       "adobe_encoded_rgb": crop["adobe_encoded_rgb"]})
    retention = [{"file": "native/" + name, "bytes": (native / name).stat().st_size,
                  "sha256": digest(native / name), "pruned": False} for name in files]
    profile_file = metadata["context"]["profile"].get("source_file")
    report = {"schema": "dfee.raw-highlight-comparison.v1", "status": "complete",
              "source": str(raw.resolve()), "source_sha256": source_hash,
              "command": command, "native_report_sha256": digest(native / "report.json"),
              "profile_sha256": digest(Path(profile_file)) if profile_file else None,
              "native": metadata, "view": view.provenance, "point_trace": points,
              "comparisons": comparisons, "retention": retention,
              "native_crop_scale": "one source pixel per output pixel; no resize",
              "overview": "AREA reduced in each respective linear/encoded developer domain; not parity evidence",
              "review_status": "requires_separate_manual_review", "elapsed_seconds": time.perf_counter()-started,
              "source_changed": False, "app_rendering_changed": False, "correction_applied": False}
    if digest(raw) != source_hash:
        raise ValueError("Source changed during comparison")
    save_json(output / "report.json", report)
    for item in retention:
        path = output / item["file"]
        if path.parent != native or research_storage.is_link(path) or digest(path) != item["sha256"]:
            raise ValueError("Unsafe or changed generated evidence")
    for item in retention:
        (output / item["file"]).unlink()
        item["pruned"] = True
    save_json(output / "report.json", report)
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--raw", type=Path, nargs="+", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    output = research_storage.validate_output(REPO, args.output)
    if not EXE.is_file() or any(not raw.is_file() for raw in args.raw):
        raise ValueError("Missing active comparison executable or RAW source")
    view = baseline.AcesView()
    output.mkdir()
    report = {"schema": "dfee.raw-highlight-comparison-session.v1", "status": "running",
              "native_executable_sha256": digest(EXE), "cases": [], "app_rendering_changed": False}
    save_json(output / "report.json", report)
    try:
        for i, raw in enumerate(args.raw):
            name = f"case_{i+1:02d}"
            LOG.info("Evaluating %s", raw.name)
            result = case(raw, output / name, view)
            report["cases"].append({"source": raw.name, "report": f"{name}/report.json", "status": result["status"]})
            save_json(output / "report.json", report)
        report["status"] = "complete"
        report["review_status"] = "consult_separate_manual_findings"
    except Exception as error:
        report.update(status="failed", error=str(error))
        raise
    finally:
        save_json(output / "report.json", report)


if __name__ == "__main__":
    logging.basicConfig(level=logging.INFO, format="%(name)s: %(message)s")
    main()
