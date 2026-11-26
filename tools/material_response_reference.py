"""Exposure/color atlas of the existing processed E100 optical material.

Synthetic records are authored controls, not recovered spectra or stock calibration.
"""

import argparse
from collections import Counter
import json
import logging
from pathlib import Path
import sys
import time

import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import optical_readout_reference as optical
from tools import research_storage
from tools.clipped_highlight_reference import digest, panel
from tools.film_gamut_reference import GamutRuntime
from tools.halation_reference import save_json
from tools.scene_film_pipeline_reference import write_image

LOG = logging.getLogger("material-response-reference")
SCHEMA = "dfee.material-response-reference.v1"
SOURCE_VECTORS = REPO / "cpp_engine/tests/fixtures/optical_source_vectors_v1.json"


def record_grid():
    ev = np.arange(-10., 10.01, .5)
    angles = np.arange(24)*2*np.pi/24
    ratios = [np.ones((1, 3))]
    for chroma in (.25, .5, .75, .95):
        ratios.append(1+chroma*np.cos(angles[:, None]+np.array([0., -2*np.pi/3, 2*np.pi/3])))
    ratios = np.concatenate(ratios)
    return ev, ratios, (2.**ev[:, None, None]*ratios[None]).reshape(-1, 3)


def evaluate(profile, exposure):
    exposure = np.asarray(exposure, float)
    if (exposure.ndim != 2 or exposure.shape[1] != 3 or not len(exposure)
            or not np.isfinite(exposure).all() or np.any(exposure < 0)):
        raise ValueError("Expected nonnegative finite synthetic exposure rows")
    log_h = np.full(exposure.shape, np.nan)
    positive = (exposure > 0).all(axis=1)
    log_h[positive] = np.log10(exposure[positive])
    below = positive & (log_h < profile.exposure[0]).any(axis=1)
    above = positive & (log_h > profile.exposure[-1]).any(axis=1)
    valid = positive & ~below & ~above
    status = np.full(len(exposure), "supported", dtype=object)
    status[~positive] = "zero_record_limit_unqualified"
    status[below] = "below_processed_curve_support"
    status[above] = "above_processed_curve_support"
    status[below & above] = "mixed_outside_processed_curve_support"
    amounts = np.full(exposure.shape, np.nan)
    xyz = np.full(exposure.shape, np.nan)
    if valid.any():
        state = profile.develop(log_h[valid])
        amounts[valid] = state.values
        xyz[valid] = profile.scan(state)
    return amounts, xyz, valid, status


def d50_white(runtime):
    light = runtime.illuminant("D50")
    white = light @ runtime.cmf
    return white/white[1]


def lab_coordinates(runtime, xyz):
    xyz = np.asarray(xyz, float)
    if xyz.ndim != 2 or xyz.shape[1] != 3 or not len(xyz) or not np.isfinite(xyz).all() or np.any(xyz < 0):
        raise ValueError("Expected finite nonnegative restricted material XYZ")
    white = d50_white(runtime)
    return runtime.colour.XYZ_to_Lab(xyz, illuminant=white[:2]/white.sum())


def hue_difference(angle, reference):
    return (np.asarray(angle)-np.asarray(reference)+180.) % 360.-180.


def summary(values):
    values = np.asarray(values, float)
    values = values[np.isfinite(values)]
    return ({"count": len(values), "min": float(values.min()), "median": float(np.median(values)),
             "p95": float(np.percentile(values, 95)), "max": float(values.max())} if len(values) else None)


def separation(runtime, lab, valid, reference_index):
    records = []
    for ring in range(4):
        indices = np.arange(1+24*ring, 1+24*(ring+1))
        neighbors = np.roll(indices, -1)
        distances = runtime.colour.delta_E(lab[:, indices], lab[:, neighbors], method="CIE 1976")
        available = valid[:, indices] & valid[:, neighbors]
        reference = distances[reference_index]
        usable = available & available[reference_index][None] & (reference[None] > 1e-6)
        ratio = np.full(distances.shape, np.nan)
        np.divide(distances, reference[None], out=ratio, where=usable)
        records.append({"record_chroma": (.25, .5, .75, .95)[ring],
                        "distance_by_EV": [summary(row[mask]) for row, mask in zip(distances, available)],
                        "relative_to_zero_EV": [summary(row) for row in ratio],
                        "pairs_below_10pct_of_reference": ((ratio < .1) & usable).sum(axis=1).tolist(),
                        "metric": "CIE1976_neighbor_distance_not_measured_color_discrimination"})
    return records


def continuity_controls(profile):
    axis = np.linspace(-2.5, 2.5, 513)
    samples = np.repeat(axis[:, None], 3, axis=1)
    actual = profile.develop(samples).values
    expected = np.column_stack([np.interp(axis, profile.exposure,
                                          profile.curves[:, c]-profile.minimum[c]) for c in range(3)])
    seam = np.array([0., 2*np.pi])[:, None]
    ratio = 1+.75*np.cos(seam+np.array([0., -2*np.pi/3, 2*np.pi/3]))
    seam_amounts = profile.develop(np.log10(ratio)).values
    base = np.array([[-1., -.3, .7]])
    baseline = profile.develop(base).values
    cross_error = 0.
    for channel in range(3):
        moved = base.copy()
        moved[0, channel] += 1e-5
        delta = profile.develop(moved).values-baseline
        cross_error = max(cross_error, float(np.max(np.abs(np.delete(delta, channel, axis=1)))))
    # Check both sides of every interior interpolation knot, without changing interpolation.
    knots = profile.exposure[1:-1]
    left = profile.develop(np.repeat((knots-1e-9)[:, None], 3, axis=1)).values
    right = profile.develop(np.repeat((knots+1e-9)[:, None], 3, axis=1)).values
    return {"interpolation_max_abs": float(np.max(np.abs(actual-expected))),
            "hue_seam_max_abs_amount": float(np.max(np.abs(seam_amounts[0]-seam_amounts[1]))),
            "independent_records_cross_change_max_abs": cross_error,
            "knot_two_sided_max_abs_amount": float(np.max(np.abs(right-left))),
            "positive_curve_increments": int((np.diff(profile.curves, axis=0) > 1e-10).sum()),
            "claim": "numerical_independent_profile_control_not_datasheet_fit_or_chemical_coupling"}


def direction_audit(profile):
    source = json.loads(SOURCE_VECTORS.read_text())["stocks"]["e100"]
    channels = []
    for c, record in enumerate(source["records"]):
        differences = np.diff(profile.curves[:, c])
        maximum = int(np.argmax(differences))
        original = np.asarray(record["knots"], float)
        channels.append({"record": record["label"],
            "processed_positive_steps": int((differences > 1e-10).sum()),
            "processed_positive_steps_above_1e_5": int((differences > 1e-5).sum()),
            "max_positive_step_processed_units": float(differences[maximum]),
            "max_step_processed_logH_interval": profile.exposure[maximum:maximum+2].tolist(),
            "published_vector_positive_steps": int((np.diff(original[:, 1]) > 1e-8).sum())})
    ev = np.linspace(-8, 10, 577)
    _, xyz, valid, _ = evaluate(profile, np.repeat((2.**ev)[:, None], 3, axis=1))
    if not valid.all():
        raise ValueError("Dense neutral diagnosis outside processed support")
    y = xyz[:, 1]
    return {"channels": channels, "published_vector_fixture_sha256": digest(SOURCE_VECTORS),
            "comparison_scope": "direction_only_Status_A_vectors_not_relabelled_as_optical_amounts",
            "dense_neutral_EV_step": 1/32, "dense_neutral_EV_extent": [-8, 10],
            "neutral_Y_decreasing_steps_above_1e_5": int((np.diff(y) < -1e-5).sum()),
            "max_neutral_Y_drop_below_previous_peak": float(np.max(np.maximum.accumulate(y)-y)),
            "cause_verdict": "reversals_exist_in_pinned_processed_curve_arrays_before_JIT_optics_or_display",
            "unresolved": "upstream_profile_generation_and_effective_basis_provenance_not_recovered_here"}


def json_finite(value):
    if isinstance(value, np.ndarray):
        return json_finite(value.tolist())
    if isinstance(value, list):
        return [json_finite(v) for v in value]
    if isinstance(value, dict):
        return {k: json_finite(v) for k, v in value.items()}
    if isinstance(value, float) and not np.isfinite(value):
        return None
    return value


def run(output):
    output = research_storage.validate_output(REPO, output)
    started = time.perf_counter()
    runtime = optical.OpticalRuntime()
    profile = optical.OpticalProfile("kodak_ektachrome_100", runtime)
    gamut = GamutRuntime(runtime)
    producer = digest(Path(__file__))
    ev, ratios, exposures = record_grid()
    LOG.info("Evaluating %d authored optical-record controls", len(exposures))
    amounts, xyz, valid, status = evaluate(profile, exposures)
    lab, display_lab = np.full(xyz.shape, np.nan), np.full(xyz.shape, np.nan)
    display = np.full(xyz.shape, [.8, 0., .8])
    lab[valid] = lab_coordinates(runtime, xyz[valid])
    mapped, display_stats = gamut.output_rgb(xyz[valid], "oklch")
    display[valid] = gamut.encode(mapped)
    white = d50_white(runtime)
    display_xyz = runtime.colour.RGB_to_XYZ(np.clip(mapped, 0, 1), "sRGB",
        illuminant=white[:2]/white.sum(), chromatic_adaptation_transform="Bradford", apply_cctf_decoding=False)
    display_lab[valid] = lab_coordinates(runtime, display_xyz)
    shape = (len(ev), len(ratios), 3)
    lab, display_lab, xyz, amounts = [a.reshape(shape) for a in (lab, display_lab, xyz, amounts)]
    valid = valid.reshape(len(ev), len(ratios))
    middle = int(np.flatnonzero(ev == 0)[0])
    chroma = np.hypot(lab[..., 1], lab[..., 2])
    hue = np.degrees(np.arctan2(lab[..., 2], lab[..., 1]))
    hue_valid = valid & (chroma > 1.) & (lab[..., 0] > 1.)
    hue_pairs = hue_valid & hue_valid[middle][None]
    hue_change = np.full(hue.shape, np.nan)
    hue_change[hue_pairs] = hue_difference(hue, hue[middle][None])[hue_pairs]
    numerical = continuity_controls(profile)
    if (numerical["interpolation_max_abs"] > 1e-12 or numerical["hue_seam_max_abs_amount"] > 1e-12
            or numerical["independent_records_cross_change_max_abs"] != 0
            or numerical["knot_two_sided_max_abs_amount"] > 1e-6):
        raise AssertionError("Independent material numerical controls failed")
    report = {"schema": SCHEMA, "runner_sha256": producer, "sources": runtime.sources,
        "material_basis": profile.basis, "profile_info": profile.profile["info"],
        "controls": numerical, "direction_audit": direction_audit(profile),
        "exposure_EV": ev.tolist(), "record_ratios": ratios.tolist(),
        "domain_status": dict(Counter(status)), "valid_per_EV": valid.sum(axis=1).tolist(),
        "input_class": "authored_effective_record_directions_not_perceptual_hues_or_measured_spectra",
        "reference": "unit_record_exposure_at_0_EV_no_camera_mapping_or_per_EV_rebalance",
        "Lab_white_XYZ": white.tolist(), "metric_library": "colour-science "+runtime.colour.__version__,
        "material_optical_amounts": amounts, "material_XYZ_restricted": xyz, "material_Lab_D50": lab,
        "neutral": {"Lab": lab[:, 0], "Y": xyz[:, 0, 1], "chroma": chroma[:, 0],
                    "ab_drift_from_zero_EV": lab[:, 0, 1:]-lab[middle, 0, 1:]},
        "hue": {"minimum_L_star": 1., "minimum_C_ab": 1.,
                "excluded_per_EV": (~hue_valid).sum(axis=1).tolist(),
                "absolute_change_degrees_from_zero_EV": [summary(np.abs(row)) for row in hue_change]},
        "neighbor_separation_material": separation(runtime, lab, valid, middle),
        "neighbor_separation_final_display": separation(runtime, display_lab, valid, middle),
        "display": display_stats, "spectral_scope": profile.audit(),
        "decision": "accept_atlas_tool_revise_inherited_plateau_response_before_stock_promotion",
        "app_changed": False, "RAW_rerender": "not_needed_material_pipeline_unchanged",
        "limits": ["restricted_spectral_support", "uncalibrated_relative_exposure",
                   "E100_sensitivity_provenance_unresolved", "no_measured_off_neutral_stock_targets",
                   "CIE1976_distances_are_diagnostics_not_visibility_or_accuracy_thresholds"]}
    images = []
    display = display.reshape(shape)
    for level in (-6, -3, 0, 3, 6):
        i = int(np.flatnonzero(ev == level)[0])
        # One neutral plus a fixed 24-direction ring; no row-wise normalization.
        indices = np.r_[0, np.arange(49, 73)]
        swatches = np.repeat(np.repeat(display[i, indices][None], 48, axis=0), 32, axis=1)
        images.append(panel(swatches, f"E100 optical records | {level:+d} EV | neutral then c=.75 ring | fixed readout"))
    if digest(Path(__file__)) != producer or optical.dependency.verify() != runtime.sources:
        raise ValueError("Response producer changed during execution")
    if digest(SOURCE_VECTORS) != report["direction_audit"]["published_vector_fixture_sha256"]:
        raise ValueError("Published direction fixture changed during diagnosis")
    output.mkdir()
    write_image(output / "exposure-record-atlas.png", np.concatenate(images))
    report["seconds"] = time.perf_counter()-started
    save_json(output / "report.json", json_finite(report))
    LOG.info("Response atlas complete: %s", report["domain_status"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    run(args.output)
