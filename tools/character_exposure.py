"""Explicit exposure ownership for the offline character path, not camera calibration."""

from tools import exposure_placement as placement
from tools import raw_baseline_reference as baseline

SCHEMA = "dfee.character-exposure.v1"
VIEW_KEYS = ("config", "display", "view", "processor_cache_id", "config_serialization_sha256", "ocio_version")
ORDER = "technical_scene -> input_placement + creative_film_EV -> character -> readout_EV -> ACES"


def ev(value):
    return baseline.validate_ev(placement.finite_number(value, "Exposure EV"))


def view_binding(view):
    result = {key: view.provenance[key] for key in VIEW_KEYS}
    if any(not isinstance(value, str) or not value for value in result.values()):
        raise ValueError("Missing pinned view identity")
    # This conversion precedes OCIO and therefore is not part of its processor ID.
    result["prophoto_to_ap0"] = baseline.matrix3(view.to_ap0).tolist()
    return result


def context(scene, view, input_ev=0., film_ev=0., readout_ev=0., origin="unplaced"):
    """Placement is authored once, outside the stock; creative film EV stays distinct.

    The existing native scalar applies input+film EV before feature selection. It
    is not applied to the technical scene again or inferred from its histogram.
    """
    input_ev, film_ev, readout_ev = ev(input_ev), ev(film_ev), ev(readout_ev)
    record = {"schema": SCHEMA, **placement.binding(scene), "view": view_binding(view),
        "input_placement_ev": input_ev, "creative_film_ev": film_ev,
        "native_pre_character_ev": ev(input_ev + film_ev), "readout_ev": readout_ev,
        "view_ev": 0., "placement_origin": origin, "order": ORDER,
        "automatic_recomputation": False, "stock_dependent_placement": False,
        "camera_exposure_calibrated": False, "readout_grade": "identity"}
    validate_context(record, scene, view)
    return record


def validate_context(record, scene, view):
    if not isinstance(record, dict) or record.get("schema") != SCHEMA:
        raise ValueError("Unsupported character exposure contract")
    if any(record.get(key) != value for key, value in placement.binding(scene).items()):
        raise ValueError("Exposure context belongs to a different technical scene")
    if record.get("view") != view_binding(view) or record.get("order") != ORDER:
        raise ValueError("Exposure context view/order mismatch")
    for key in ("automatic_recomputation", "stock_dependent_placement", "camera_exposure_calibrated"):
        if record.get(key) is not False:
            raise ValueError("Unsupported automatic/calibrated exposure policy")
    if record.get("readout_grade") != "identity" or ev(record.get("view_ev")) != 0:
        raise ValueError("Untracked grading or view exposure is not permitted")
    input_ev, film_ev = ev(record.get("input_placement_ev")), ev(record.get("creative_film_ev"))
    ev(record.get("readout_ev"))
    total = ev(input_ev + film_ev)
    if ev(record.get("native_pre_character_ev")) != total:
        raise ValueError("Inconsistent pre-character exposure total")
    if record.get("placement_origin") not in ("unplaced", "manual", "authored_review"):
        raise ValueError("Unknown input-placement origin")
    if record["placement_origin"] == "unplaced" and input_ev != 0:
        raise ValueError("Nonzero input placement must be explicitly authored")
    return total


def display(material, record, scene, view, readout):
    """Consume material already rendered with native_pre_character_ev, once."""
    validate_context(record, scene, view)
    if not readout.identity or view_binding(readout.view) != view_binding(view):
        raise ValueError("Readout does not match the declared identity-grade view")
    return view.render(readout.apply(material, record["readout_ev"]))
