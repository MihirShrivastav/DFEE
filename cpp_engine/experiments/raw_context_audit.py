"""Audit native research RAW-context reports without decoding or changing pixels."""

import argparse
import hashlib
import json
import logging
from pathlib import Path

import numpy as np

from film_record_benchmark import event, read_json, write_new_json


def fnv1a64(content):
    value = 14695981039346656037
    for byte in content:
        value = ((value ^ byte) * 1099511628211) & ((1 << 64) - 1)
    return f"{value:016x}"


def audit_report(path):
    report = read_json(path)
    context = report["raw_context"]
    if context["schema_version"] != 1 or context["kind"] != "research_raw_context_v1":
        raise ValueError("Unsupported native RAW-context schema")
    matrix = np.asarray(context["camera_to_working_matrix"], dtype=float).reshape(3, 3)
    neutral = np.asarray(context["selected_camera_neutral"], dtype=float)
    white = np.asarray(context["inferred_white_xy"], dtype=float)
    if not np.isfinite(matrix).all() or neutral.shape != (3,) or not np.isfinite(neutral).all() or (neutral <= 0).any():
        raise ValueError("Malformed matrix or camera neutral")
    if white.shape != (2,) or not np.isfinite(white).all():
        raise ValueError("Malformed inferred white")
    if context["sensor_headroom_known"] or context["white_is_measured_spd"]:
        raise ValueError("This audit cannot certify sensor headroom or a measured SPD")
    condition = float(np.linalg.cond(matrix))
    if not np.isfinite(condition) or not np.isclose(condition, context["matrix_condition_number_2"], rtol=1e-8):
        raise ValueError("Native matrix conditioning does not match independent SVD")
    residual = float(np.max(np.abs(matrix @ np.linalg.inv(matrix) - np.eye(3))))
    errors = np.array([residual, context["inverse_matrix_residual_max"], context["decoded_camera_inverse_max_abs_error"]])
    if not np.isfinite(errors).all() or (errors < 0).any() or errors[0] > 1e-10 or errors[1] > 1e-10 or errors[2] > 1e-5:
        raise ValueError("Native inverse verification exceeds the declared decoded-camera error budget")
    profile = context["profile"]
    numeric = {key: profile[key] for key in ("color1", "color2", "forward1", "forward2", "illuminants",
                                            "has_color2", "has_forward1", "has_forward2")}
    for key in ("color1", "color2", "forward1", "forward2"):
        values = np.asarray(numeric[key], dtype=float)
        if values.shape != (9,) or not np.isfinite(values).all():
            raise ValueError("Malformed numeric profile provenance")
    canonical = json.dumps(numeric, sort_keys=True, separators=(",", ":"), allow_nan=False).encode("utf-8")
    source_sha256 = None
    if profile["source_file"]:
        content = Path(profile["source_file"]).read_bytes()
        if len(content) != profile["source_bytes"] or fnv1a64(content) != profile["source_fnv1a64"]:
            raise ValueError("Profile changed since native parsing; cannot attach SHA-256 provenance")
        source_sha256 = hashlib.sha256(content).hexdigest()
    raw_sha256 = None
    source_path = context.get("decode", {}).get("source_path")
    if source_path:
        with Path(source_path).open("rb") as stream:
            raw_sha256 = hashlib.file_digest(stream, "sha256").hexdigest()
    return {"input_report": str(Path(path).resolve()), "input_report_sha256": hashlib.sha256(Path(path).read_bytes()).hexdigest(),
            "camera": context["camera"], "matrix_condition_number_2": condition,
            "independent_inverse_matrix_residual_max": residual,
            "decoded_camera_inverse_max_abs_error": float(errors[2]),
            "profile_numeric_sha256": hashlib.sha256(canonical).hexdigest(),
            "profile_source_sha256": source_sha256, "raw_source_sha256_at_audit": raw_sha256,
            "raw_source_digest_scope": "audit_time_not_a_native_decode_time_digest", "raw_context": context}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reports", nargs="+", type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(message)s")
    try:
        if args.output.exists():
            raise ValueError("Choose a new output; existing files are never replaced")
        event("raw_context_audit_start", reports=len(args.reports))
        rows = []
        for path in args.reports:
            rows.append(audit_report(path))
            event("raw_context_verified", report=str(path))
        write_new_json(args.output, {"schema_version": 1, "audit": "raw_context_v1_not_radiometric_calibration",
                                     "sensor_headroom_known": False, "files": rows})
        event("raw_context_audit_complete", reports=len(rows))
        return 0
    except Exception as error:
        event("raw_context_audit_error", detail=str(error))
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
