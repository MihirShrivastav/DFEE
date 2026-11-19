"""Numerical/provenance contract for the offline RAW-context auditor."""

import copy
import importlib.util
import json
from pathlib import Path
import sys

import pytest

EXPERIMENTS = Path(__file__).resolve().parents[1] / "experiments"
sys.path.insert(0, str(EXPERIMENTS))
SPEC = importlib.util.spec_from_file_location("raw_context_audit", EXPERIMENTS / "raw_context_audit.py")
audit = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(audit)


@pytest.fixture
def report(tmp_path):
    profile = {key: [1., 0., 0., 0., 1., 0., 0., 0., 1.] for key in ("color1", "color2", "forward1", "forward2")}
    source = tmp_path / "profile.bin"
    source.write_bytes(b"exact parsed bytes")
    profile.update(illuminants=[23, 23], has_color2=False, has_forward1=True, has_forward2=False,
                   source_file=str(source), source_fnv1a64=audit.fnv1a64(source.read_bytes()), source_bytes=source.stat().st_size)
    return {"raw_context": {"schema_version": 1, "kind": "research_raw_context_v1", "profile": profile,
        "camera_to_working_matrix": [1., 0., 0., 0., 1., 0., 0., 0., 1.], "selected_camera_neutral": [1., 1., 1.],
        "inferred_white_xy": [.3457, .3585], "sensor_headroom_known": False, "white_is_measured_spd": False,
        "matrix_condition_number_2": 1., "inverse_matrix_residual_max": 0.,
        "decoded_camera_inverse_max_abs_error": 1e-8, "camera": {"model": "synthetic"}}}


def write_report(tmp_path, data):
    path = tmp_path / "context.json"
    path.write_text(json.dumps(data), encoding="utf-8")
    return path


def test_exact_source_and_numeric_profile_provenance(tmp_path, report):
    path = write_report(tmp_path, report)
    first = audit.audit_report(path)
    assert len(first["profile_source_sha256"]) == 64
    altered = copy.deepcopy(report)
    altered["raw_context"]["profile"]["color1"][0] = 1.01
    second = audit.audit_report(write_report(tmp_path, altered))
    assert first["profile_numeric_sha256"] != second["profile_numeric_sha256"]
    assert first["profile_source_sha256"] == second["profile_source_sha256"]
    source = Path(report["raw_context"]["profile"]["source_file"])
    source.write_bytes(b"replaced file")
    with pytest.raises(ValueError, match="Profile changed"):
        audit.audit_report(path)


@pytest.mark.parametrize("key,value", [("schema_version", 99), ("matrix_condition_number_2", 3),
    ("decoded_camera_inverse_max_abs_error", .1), ("selected_camera_neutral", [0, 1, 1]),
    ("inferred_white_xy", [float("nan"), .3]), ("sensor_headroom_known", True)])
def test_rejects_invalid_or_invented_context(tmp_path, report, key, value):
    report["raw_context"][key] = value
    with pytest.raises(ValueError):
        audit.audit_report(write_report(tmp_path, report))
