"""Explicit relative exposure placement for the offline scene-to-film pipeline."""

from dataclasses import asdict, dataclass

import numpy as np


def checked_ev(value):
    if isinstance(value, (bool, np.bool_)) or not np.isscalar(value):
        raise ValueError("EV must be a finite number within [-16,16]")
    try:
        value = float(value)
    except (TypeError, ValueError) as error:
        raise ValueError("EV must be a finite number within [-16,16]") from error
    if not np.isfinite(value) or abs(value) > 16:
        raise ValueError("EV must be a finite number within [-16,16]")
    return value


def scale_rows(values, ev):
    """Return new signed/HDR samples; never clamp or modify the source."""
    ev = checked_ev(ev)
    values = np.asarray(values, float)
    if values.ndim != 2 or values.shape[1] != 3 or not len(values) or not np.isfinite(values).all():
        raise ValueError("Expected nonempty finite three-coordinate rows")
    with np.errstate(over="ignore", invalid="ignore"):
        result = values * 2.**ev
    if not np.isfinite(result).all():
        raise ValueError("Exposure scaling overflow")
    return result


@dataclass(frozen=True)
class ExposureLedger:
    scene_ev: float = 0.
    film_ev: float = 0.
    readout_ev: float = 0.

    def __post_init__(self):
        for name in ("scene_ev", "film_ev", "readout_ev"):
            object.__setattr__(self, name, checked_ev(getattr(self, name)))

    def report(self):
        return {"schema": "dfee.film-exposure-ledger.v1", **asdict(self),
                "placement": "explicit_relative_no_auto_exposure_or_image_fit",
                "scene_reference_rgb": .184,
                "film_reference": "unchanged_processed_profile_sensitivity_scale",
                "absolute_film_plane_calibration": "unknown",
                "readout_stage": "linear_material_XYZ_before_display_mapping"}
