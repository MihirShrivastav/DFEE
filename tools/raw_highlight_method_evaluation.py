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
QUALIFICATION_METHODS = ("technical_control", "late_rebuild", "early_control", "early_rebuild")
QUALIFICATION_LABELS = ("Technical", "WB after demosaic + rebuild", "WB before demosaic, no rebuild",
                        "WB before demosaic + rebuild")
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


def validate_qualification(metadata):
    if (metadata.get("schema") != "dfee.highlight-qualification-input.v1"
            or metadata.get("status") != "complete" or metadata.get("app_changed") is not False
            or metadata.get("scene_ev") != 0):
        raise ValueError("Unexpected qualification contract")
    if set(metadata["methods"]) != set(QUALIFICATION_METHODS):
        raise ValueError("Unexpected qualification method set")
    for method in QUALIFICATION_METHODS:
        if metadata["methods"][method]["artifacts"] != {
                role: f"{method}_{role}.pfm" for role in ("overview", "highlight", "changed_non_ceiling")}:
            raise ValueError("Unexpected qualification artifacts")
    control, rebuild = metadata["control_decode"], metadata["rebuild_decode"]
    if control["postprocess_maximum"] != rebuild["postprocess_maximum"]:
        raise ValueError("Reconstruction changed the normalization denominator")
    for decoded, enabled in ((control, False), (rebuild, True)):
        reference = decoded["highlight_reference"]
        if (reference["rebuild"] is not enabled or reference["wb_before_demosaic"] is not True
                or reference["returned_camera_wb_undone"] is not True
                or reference["output_lut_identity"] is not True or decoded["source_wb_already_applied"]):
            raise ValueError("Unqualified WB or output encoding")
        gains = 1 / np.asarray(reference["camera_white"], dtype=np.float64)
        gains /= gains.max()
        np.testing.assert_allclose(decoded["postprocess_pre_mul"][:3], gains, atol=1e-7, rtol=1e-7)
        if decoded["settings"]["highlight"] != (5 if enabled else 1):
            raise ValueError("Unexpected LibRaw mode")
    control_settings, rebuild_settings = dict(control["settings"]), dict(rebuild["settings"])
    control_settings.pop("highlight")
    rebuild_settings.pop("highlight")
    if control_settings != rebuild_settings:
        raise ValueError("Control and rebuild decode settings differ")


def comparison(fields, view, labels=LABELS):
    if len(fields) != len(labels) or any(field.shape != fields[0].shape for field in fields):
        raise ValueError("Method geometry mismatch")
    hashes = [baseline.array_sha256(field) for field in fields]
    rows = [np.concatenate([panel(view.render(field, ev), f"{label} {ev:+d} EV")
                            for field, label in zip(fields, labels)], axis=1)
            for ev in (-2, 0, 2)]
    if hashes != [baseline.array_sha256(field) for field in fields]:
        raise ValueError("Viewing changed underlying scene samples")
    return np.concatenate(rows, axis=0)


def case(raw, output, view, qualify=False):
    output.mkdir()
    source_hash = digest(raw)
    command = [str(EXE), str(REPO), str(raw.resolve()), str(output / "native"),
               "--qualify" if qualify else "--methods"]
    started = time.perf_counter()
    subprocess.run(command, cwd=REPO, check=True)
    native = output / "native"
    metadata = json.loads((native / "report.json").read_text())
    (validate_qualification if qualify else validate_native)(metadata)
    methods = QUALIFICATION_METHODS if qualify else METHODS
    labels = QUALIFICATION_LABELS if qualify else LABELS
    roles = ("overview", "highlight", "changed_non_ceiling") if qualify else ("overview", "crop")
    comparisons, retention = [], []
    for kind in roles:
        files = [metadata["methods"][method]["artifacts"][kind] if qualify else
                 metadata["methods"][method][kind] for method in methods]
        fields = [load_crop(native, name) for name in files]
        if kind != "overview" and list(fields[0].shape) != [384, 384, 3]:
            raise ValueError("Expected native-scale 384-square crop")
        comparisons.append(baseline.write_png(output / f"{kind}.png", comparison(fields, view, labels)))
        for name in files:
            retention.append({"file": f"native/{name}", "sha256": digest(native / name),
                              "bytes": (native / name).stat().st_size, "pruned": False})
    if digest(raw) != source_hash:
        raise ValueError("Source changed during evaluation")
    profile = metadata["context"]["profile"].get("source_file")
    report = {"schema": "dfee.raw-highlight-qualification.v1" if qualify else
              "dfee.raw-highlight-method-evaluation.v1", "status": "complete",
              "source": str(raw.resolve()), "source_sha256": source_hash, "source_changed": False,
              "profile_sha256": digest(Path(profile)) if profile else None,
              "command": command, "native": metadata, "view": view.provenance,
              "comparisons": comparisons, "retention": retention,
              "elapsed_seconds": time.perf_counter() - started,
              "crop_scale": "one source pixel per output pixel",
              "overview": "AREA reduction in linear ProPhoto before identical viewing",
              "review_status": "requires_manual_review", "app_rendering_changed": False,
              "limits": ["Actual shared decoder ordering comparison" if qualify else
                         "Kernel-level screen, not end-to-end LibRaw mode evaluation",
                         "Decoded ceilings are not calibrated sensor saturation masks",
                         "Rebuild estimates are not recovered source radiance"]}
    save_json(output / "report.json", report)
    # Delete only verified, direct-child, regenerable float intermediates.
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
    parser.add_argument("--qualify", action="store_true", help="Compare actual WB/decode ordering with reconstruction on/off")
    args = parser.parse_args()
    output = research_storage.validate_output(REPO, args.output)
    if not EXE.is_file() or any(not raw.is_file() for raw in args.raw):
        raise ValueError("Missing executable or RAW source")
    view = baseline.AcesView()
    output.mkdir()
    report = {"schema": "dfee.highlight-qualification-session.v1" if args.qualify else
              "dfee.highlight-method-session.v1", "status": "running",
              "native_executable_sha256": digest(EXE), "cases": [], "app_changed": False}
    save_json(output / "report.json", report)
    try:
        subprocess.run([str(EXE), "--qualify-self-test" if args.qualify else "--methods-self-test",
                        str(output / "synthetic")], check=True, cwd=REPO)
        for index, raw in enumerate(args.raw, 1):
            name = f"case_{index:02d}"
            LOG.info("Evaluating %s", raw.name)
            result = case(raw, output / name, view, args.qualify)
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
