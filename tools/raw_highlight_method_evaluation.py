"""Offline screen of installed LibRaw highlight kernels, not app integration."""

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
from tools.raw_highlight_comparison import EXE

METHODS = ("quantized_control", "libraw_blend_2", "libraw_rebuild_5")
LABELS = ("Matched control", "LibRaw blend 2", "LibRaw rebuild 5")
LOG = logging.getLogger("highlight-methods")


def validate_native(metadata):
    if (metadata.get("schema") != "dfee.libraw-highlight-kernel-input.v1"
            or metadata.get("status") != "complete"
            or metadata.get("end_to_end_libraw_mode_comparison") is not False
            or metadata.get("app_changed") is not False):
        raise ValueError("Unexpected method-evaluation contract")
    if set(metadata["methods"]) != set(METHODS):
        raise ValueError("Unexpected method set")
    for method in METHODS:
        for kind in ("crop", "overview"):
            if metadata["methods"][method][kind] != f"{method}_{kind}.pfm":
                raise ValueError("Unexpected generated filename")
    if metadata["methods"][METHODS[0]]["camera_max_abs_delta_from_matched_control"] != 0:
        raise ValueError("Matched control changed")


def comparison(fields, view):
    if len(fields) != 3 or any(field.shape != fields[0].shape for field in fields):
        raise ValueError("Method geometry mismatch")
    hashes = [baseline.array_sha256(field) for field in fields]
    rows = [np.concatenate([panel(view.render(field, ev), f"{label} {ev:+d} EV")
                            for field, label in zip(fields, LABELS)], axis=1)
            for ev in (-2, 0, 2)]
    if hashes != [baseline.array_sha256(field) for field in fields]:
        raise ValueError("Viewing changed underlying scene samples")
    return np.concatenate(rows, axis=0)


def case(raw, output, view):
    output.mkdir()
    source_hash = digest(raw)
    command = [str(EXE), str(REPO), str(raw.resolve()), str(output / "native"), "--methods"]
    started = time.perf_counter()
    subprocess.run(command, cwd=REPO, check=True)
    native = output / "native"
    metadata = json.loads((native / "report.json").read_text())
    validate_native(metadata)
    comparisons, retention = [], []
    for kind in ("overview", "crop"):
        fields = [load_crop(native, metadata["methods"][method][kind]) for method in METHODS]
        if kind == "crop" and list(fields[0].shape) != [384, 384, 3]:
            raise ValueError("Expected native-scale 384-square crop")
        comparisons.append(baseline.write_png(output / f"{kind}.png", comparison(fields, view)))
        for method in METHODS:
            name = metadata["methods"][method][kind]
            retention.append({"file": f"native/{name}", "sha256": digest(native / name),
                              "bytes": (native / name).stat().st_size, "pruned": False})
    if digest(raw) != source_hash:
        raise ValueError("Source changed during evaluation")
    profile = metadata["context"]["profile"].get("source_file")
    report = {"schema": "dfee.raw-highlight-method-evaluation.v1", "status": "complete",
              "source": str(raw.resolve()), "source_sha256": source_hash, "source_changed": False,
              "profile_sha256": digest(Path(profile)) if profile else None,
              "command": command, "native": metadata, "view": view.provenance,
              "comparisons": comparisons, "retention": retention,
              "elapsed_seconds": time.perf_counter() - started,
              "crop_scale": "one source pixel per output pixel",
              "overview": "AREA reduction in linear ProPhoto before identical viewing",
              "review_status": "requires_manual_review", "app_rendering_changed": False,
              "limits": ["Kernel-level screen, not end-to-end LibRaw mode evaluation",
                         "Decoded ceilings are not calibrated sensor saturation masks",
                         "Rebuild estimates are not recovered source radiance"]}
    save_json(output / "report.json", report)
    # Delete only our six verified, direct-child, regenerable float intermediates.
    for item in retention:
        path = output / item["file"]
        if path.parent != native or research_storage.is_link(path) or digest(path) != item["sha256"]:
            raise ValueError("Unsafe or changed generated intermediate")
    for item in retention:
        (output / item["file"]).unlink()
        item["pruned"] = True
    save_json(output / "report.json", report)
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--raw", nargs="+", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    output = research_storage.validate_output(REPO, args.output)
    if not EXE.is_file() or any(not raw.is_file() for raw in args.raw):
        raise ValueError("Missing executable or RAW source")
    view = baseline.AcesView()
    output.mkdir()
    report = {"schema": "dfee.highlight-method-session.v1", "status": "running",
              "native_executable_sha256": digest(EXE), "cases": [], "app_changed": False}
    save_json(output / "report.json", report)
    try:
        subprocess.run([str(EXE), "--methods-self-test", str(output / "synthetic")], check=True, cwd=REPO)
        for index, raw in enumerate(args.raw, 1):
            name = f"case_{index:02d}"
            LOG.info("Evaluating %s", raw.name)
            result = case(raw, output / name, view)
            report["cases"].append({"source": raw.name, "report": f"{name}/report.json",
                                    "status": result["status"]})
            save_json(output / "report.json", report)
        report["status"] = "complete"
    except Exception as error:
        report.update(status="failed", error=str(error))
        raise
    finally:
        save_json(output / "report.json", report)


if __name__ == "__main__":
    logging.basicConfig(level=logging.INFO, format="%(name)s: %(message)s")
    main()
