"""Explicit offline readout placement; never automatically retunes a stock."""

import math

import numpy as np

from tools import raw_baseline_reference as baseline

SCHEMA = "dfee.readout-placement.v1"
METER_SCHEMA = "dfee.area-meter.v1"


def finite_number(value, name):
    if isinstance(value, (bool, np.bool_, str, complex)) or not np.isscalar(value) or not math.isfinite(value):
        raise ValueError(f"{name} must be a finite number")
    return float(value)


def binding(scene):
    result = {k: scene[k] for k in ("source_identity", "pixel_revision")}
    if any(not isinstance(v, str) or not v for v in result.values()):
        raise ValueError("Missing scene identity/revision")
    result["scene_ev"] = baseline.validate_ev(finite_number(
        scene["technical_context"]["explicit_exposure_ev"], "scene EV"))
    return result


def normalized_region(region):
    if not isinstance(region, (tuple, list)) or len(region) != 4:
        raise ValueError("Expected normalized left,top,right,bottom")
    left, top, right, bottom = [finite_number(v, "Region coordinate") for v in region]
    if not (0 <= left < right <= 1 and 0 <= top < bottom <= 1):
        raise ValueError("Meter region must be nonempty and inside the full frame")
    return left, top, right, bottom


def area_meter(technical, scene, region, target_y):
    """Integrate rectangular pixel supports on the supplied oriented technical grid.

    Region uses normalized full-frame pixel-edge coordinates. Fractional edge pixels
    contribute their exact overlapping area; no resampling or positive-Y filtering.
    """
    image = baseline.rgb_array(technical)
    identity = binding(scene)
    target = finite_number(target_y, "Target Y")
    if target <= 0:
        raise ValueError("Target Y must be positive")
    left, top, right, bottom = normalized_region(region)
    h, w = image.shape[:2]
    x0, x1, y0, y1 = left * w, right * w, top * h, bottom * h
    ix0, ix1, iy0, iy1 = math.floor(x0), math.ceil(x1), math.floor(y0), math.ceil(y1)
    xs, ys = np.arange(ix0, ix1), np.arange(iy0, iy1)
    weights = (np.minimum(ys + 1, y1) - np.maximum(ys, y0))[:, None] * (
        np.minimum(xs + 1, x1) - np.maximum(xs, x0))[None, :]
    y = np.asarray(image[iy0:iy1, ix0:ix1], dtype=np.float64) @ baseline.PROPHOTO_TO_PCS[1]
    area = float(weights.sum())
    if area <= 0:
        raise ValueError("Meter region is smaller than representable grid support")
    mean = float(np.sum(y * weights) / area)
    if not math.isfinite(mean) or mean <= 0:
        raise ValueError("Meter region must have positive finite signed mean luminance")
    ev = baseline.validate_ev(math.log2(target) - math.log2(mean))
    warnings = ["authored_target_not_measured_reflectance",
                "capture_reliability_summary_only_highlight_region_requires_review",
                "proxy_grid_not_full_resolution_measurement"]
    if np.any(y <= 0):
        warnings.append("region_contains_nonpositive_luminance_included_in_mean")
    return {"schema": METER_SCHEMA, **identity, "region_normalized": [left, top, right, bottom],
        "measurement_grid_wh": [w, h], "working_space": "linear_prophoto_d50",
        "mean_signed_y": mean, "target_y": target, "suggested_readout_ev": ev,
        "area_in_grid_pixels": area, "nonpositive_area_fraction": float(weights[y <= 0].sum() / area),
        "technical_samples_sha256": baseline.array_sha256(image), "warnings": warnings,
        "method": "linear_signed_Y_rectangular_pixel_support_mean_v1",
        "stock_consulted": False, "automatic_application": False}


def validate_proposal(proposal, scene):
    if proposal.get("schema") != METER_SCHEMA or any(proposal.get(k) != v for k, v in binding(scene).items()):
        raise ValueError("Meter proposal is not bound to this technical scene")
    left, top, right, bottom = normalized_region(proposal["region_normalized"])
    grid = proposal["measurement_grid_wh"]
    if not isinstance(grid, list) or len(grid) != 2 or any(type(v) is not int or v <= 0 for v in grid):
        raise ValueError("Invalid saved measurement geometry")
    area = finite_number(proposal["area_in_grid_pixels"], "Meter area")
    expected = (right - left) * grid[0] * (bottom - top) * grid[1]
    fraction = finite_number(proposal["nonpositive_area_fraction"], "Nonpositive fraction")
    if area <= 0 or not math.isclose(area, expected, rel_tol=1e-10) or not 0 <= fraction <= 1:
        raise ValueError("Invalid saved area statistics")
    sha = proposal["technical_samples_sha256"]
    if not isinstance(sha, str) or len(sha) != 64 or any(c not in "0123456789abcdef" for c in sha):
        raise ValueError("Invalid technical sample hash")
    if (proposal.get("working_space") != "linear_prophoto_d50"
            or proposal.get("method") != "linear_signed_Y_rectangular_pixel_support_mean_v1"
            or proposal.get("stock_consulted") is not False or proposal.get("automatic_application") is not False
            or not isinstance(proposal.get("warnings"), list) or not proposal["warnings"]):
        raise ValueError("Unsupported saved metering contract")
    mean = finite_number(proposal["mean_signed_y"], "Meter mean")
    target = finite_number(proposal["target_y"], "Meter target")
    if min(mean, target) <= 0:
        raise ValueError("Invalid saved meter mean/target")
    ev = baseline.validate_ev(finite_number(proposal["suggested_readout_ev"], "Meter EV"))
    if abs(ev - (math.log2(target) - math.log2(mean))) > 1e-10:
        raise ValueError("Meter proposal EV is inconsistent with its measurement")
    return ev


def placement(scene, manual_ev=None, proposal=None, accept_meter=False, review_ev=0.):
    """A manual override wins; the unmodified proposal remains provenance only."""
    if type(accept_meter) is not bool:
        raise ValueError("Meter acceptance must be explicit boolean")
    suggested = validate_proposal(proposal, scene) if proposal is not None else None
    if accept_meter and proposal is None:
        raise ValueError("Cannot accept a missing meter proposal")
    if manual_ev is not None:
        value, origin = manual_ev, "manual"
    elif accept_meter:
        value, origin = suggested, "accepted_area_meter"
    else:
        value, origin = review_ev, "authored_review_placement"
    ev = baseline.validate_ev(finite_number(value, "Readout EV"))
    return {"schema": SCHEMA, **binding(scene), "readout_ev": ev, "origin": origin,
        "automatic_recomputation": False, "stock_dependent": False,
        "meter_proposal": proposal, "meter_explicitly_accepted": accept_meter,
        "manual_override": manual_ev is not None, "camera_exposure_calibrated": False}


def validate_placement(ledger, scene):
    if ledger.get("schema") != SCHEMA or any(ledger.get(k) != v for k, v in binding(scene).items()):
        raise ValueError("Placement does not match the technical scene")
    if (ledger.get("automatic_recomputation") is not False or ledger.get("stock_dependent") is not False
            or ledger.get("camera_exposure_calibrated") is not False):
        raise ValueError("Unsupported automatic/stock-dependent placement")
    origin = ledger.get("origin")
    if origin not in ("manual", "accepted_area_meter", "authored_review_placement"):
        raise ValueError("Unknown placement origin")
    if type(ledger.get("manual_override")) is not bool or type(ledger.get("meter_explicitly_accepted")) is not bool:
        raise ValueError("Invalid placement flags")
    if ledger["manual_override"] != (origin == "manual"):
        raise ValueError("Inconsistent manual placement")
    if origin == "authored_review_placement" and ledger["meter_explicitly_accepted"]:
        raise ValueError("Inconsistent accepted-meter flag")
    proposal = ledger.get("meter_proposal")
    suggested = validate_proposal(proposal, scene) if proposal is not None else None
    ev = baseline.validate_ev(finite_number(ledger["readout_ev"], "Saved readout EV"))
    if ledger["meter_explicitly_accepted"] and proposal is None:
        raise ValueError("Missing accepted meter")
    if origin == "accepted_area_meter" and (not ledger["meter_explicitly_accepted"] or ev != suggested):
        raise ValueError("Accepted meter does not match saved scalar")
    return ev
