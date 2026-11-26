"""Bounded, authored E100 curve candidate using SciPy PAVA, not new chemistry."""

import argparse
import copy
import hashlib
import json
from pathlib import Path
import sys

import numpy as np
from scipy.optimize import isotonic_regression

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import optical_readout_reference as optical
from tools import research_storage
from tools.clipped_highlight_reference import digest
from tools.halation_reference import save_json

POLICY = "dfee.e100-anchor-isotonic.v1"
MAX_CHANGE = .02


def corrected_e100(profile, enabled=True):
    if type(enabled) is not bool:
        raise ValueError("Correction switch must be boolean")
    if not enabled:
        return profile
    if profile.name != "kodak_ektachrome_100" or np.any(profile.channel[profile.window] < 0):
        raise ValueError("Only the audited nonnegative E100 optical basis is qualified")
    grid = np.unique(np.r_[profile.exposure, 0.])
    source = np.column_stack([np.interp(grid, profile.exposure, profile.curves[:, c]) for c in range(3)])
    anchor = int(np.flatnonzero(grid == 0)[0])
    fitted = source.copy()
    for c in range(3):
        level = source[anchor, c]
        fitted[:anchor, c] = np.maximum(isotonic_regression(source[:anchor, c], increasing=False).x, level)
        fitted[anchor+1:, c] = np.minimum(isotonic_regression(source[anchor+1:, c], increasing=False).x, level)
    change = float(np.max(np.abs(fitted-source)))
    if change > MAX_CHANGE or np.any(np.diff(fitted, axis=0) > 1e-14):
        raise ValueError("Authored correction exceeds its declared bounded monotone scope")
    candidate = copy.copy(profile)
    candidate.exposure, candidate.curves = grid, fitted
    # Retain the original optical basis origin. Recomputing curve minima would
    # silently rebalance all amounts and invalidate the fixed-reference control.
    candidate.minimum = profile.minimum.copy()
    fingerprint = hashlib.sha256(profile.basis.encode()+grid.tobytes()+fitted.tobytes()+candidate.minimum.tobytes()).hexdigest()
    candidate.basis = POLICY+":"+fingerprint
    candidate.repair_metadata = {"policy": POLICY, "source_basis": profile.basis,
        "method": "SciPy isotonic_regression decreasing per side of fixed logH0 anchor",
        "evidence": "authored_numerical_quality_candidate_not_measured_chemistry",
        "weights": "equal_original_grid_samples_not_measurement_precision",
        "max_abs_curve_change": change, "allowed_max_abs_curve_change": MAX_CHANGE,
        "original_minimum_retained": True, "logH0_curve_preserved": True,
        "support_unchanged": True, "code_sha256": digest(Path(__file__))}
    return candidate


def run(output):
    from tools import material_response_reference as response
    output = research_storage.validate_output(REPO, output)
    runtime = optical.OpticalRuntime()
    original = optical.OpticalProfile("kodak_ektachrome_100", runtime)
    candidate = corrected_e100(original)
    ev, _, h = response.record_grid()
    old, old_xyz, valid, _ = response.evaluate(original, h)
    new, new_xyz, new_valid, _ = response.evaluate(candidate, h)
    np.testing.assert_array_equal(valid, new_valid)
    before = original.develop(np.zeros((1, 3))).values
    after = candidate.develop(np.zeros((1, 3))).values
    np.testing.assert_allclose(before, after, rtol=0, atol=1e-14)
    dense = np.repeat((2.**np.linspace(-8, 10, 577))[:, None], 3, axis=1)
    _, baseline_xyz, _, _ = response.evaluate(original, dense)
    _, repaired_xyz, _, _ = response.evaluate(candidate, dense)
    if np.min(np.diff(repaired_xyz[:, 1])) < -1e-12:
        raise AssertionError("Monotone E100 candidate has decreasing neutral luminance")
    output.mkdir()
    report = {"schema": "dfee.optical-curve-repair-reference.v1", "sources": runtime.sources,
        "candidate": candidate.repair_metadata, "candidate_basis": candidate.basis,
        "atlas_controls": len(h), "supported": int(valid.sum()), "EV": ev.tolist(),
        "original_positive_curve_steps": int((np.diff(original.curves, axis=0) > 1e-10).sum()),
        "candidate_positive_curve_steps": int((np.diff(candidate.curves, axis=0) > 1e-10).sum()),
        "neutral_reference_max_abs_amount_change": float(np.max(np.abs(before-after))),
        "atlas_max_abs_amount_change": float(np.nanmax(np.abs(new-old))),
        "atlas_max_abs_XYZ_change": float(np.nanmax(np.abs(new_xyz-old_xyz))),
        "original_dense_Y_decreasing_steps": int((np.diff(baseline_xyz[:, 1]) < -1e-5).sum()),
        "candidate_dense_Y_decreasing_steps": int((np.diff(repaired_xyz[:, 1]) < -1e-12).sum()),
        "original_neutral_Y": baseline_xyz[:, 1].tolist(), "candidate_neutral_Y": repaired_xyz[:, 1].tolist(),
        "decision": "accept_bounded_offline_candidate_keep_original_comparator_no_app_promotion",
        "app_changed": False}
    save_json(output / "report.json", report)
    print(json.dumps({k: report[k] for k in ("original_positive_curve_steps", "candidate_positive_curve_steps",
                                            "atlas_max_abs_XYZ_change", "candidate_dense_Y_decreasing_steps")}))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    run(parser.parse_args().output)
