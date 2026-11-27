"""Offline camera-color routes; bounded DNG tables are a diagnostic, not HDR input.

No look table, tone curve, exposure matching or film parameters are consumed.
"""

from dataclasses import dataclass
import hashlib
import io
from pathlib import Path

import cv2
import numpy as np
from scipy.interpolate import RegularGridInterpolator
import tifffile

from tools import raw_baseline_reference as baseline

ROUTES = ("matrix-only", "bounded-dcp", "inverse-color-matrix")


@dataclass(frozen=True)
class HueSatMap:
    dimensions: tuple
    encoding: int
    values: np.ndarray

    def __post_init__(self):
        h, s, v = self.dimensions
        values = np.array(self.values, dtype=np.float64, copy=True)
        if (any(type(n) is not int for n in self.dimensions) or not 1 <= h <= 360
                or not 2 <= s <= 256 or not 1 <= v <= 256 or h*s*v > 1000000
                or self.encoding not in (0, 1) or values.size != h*s*v*3
                or not np.isfinite(values).all()):
            raise ValueError("Malformed DNG hue/saturation map")
        values = values.reshape(v, h, s, 3)
        if (values[..., 1:] < 0).any():
            raise ValueError("Negative saturation/value multiplier in profile")
        values.setflags(write=False)
        object.__setattr__(self, "values", values)

    def sample(self, hsv):
        """Documented val/hue/sat storage; linear interpolation and periodic hue."""
        h, s, v = self.dimensions
        field = np.concatenate([self.values, self.values[:, :1]], axis=1)
        axes = (np.linspace(0, 1, h+1), np.linspace(0, 1, s))
        if v == 1:
            return RegularGridInterpolator(axes, field[0], bounds_error=True)(hsv[:, :2])
        value = hsv[:, 2]
        if self.encoding:
            value = np.where(value <= .0031308, value*12.92, 1.055*value**(1/2.4)-.055)
        coords = np.column_stack([value, hsv[:, :2]])
        return RegularGridInterpolator((np.linspace(0, 1, v), *axes), field, bounds_error=True)(coords)


def read_profile(context):
    """Bind table bytes to the actual native producer, not just a camera name."""
    profile = context["profile"]
    path = Path(profile["source_file"])
    binary = path.read_bytes()
    fnv = 14695981039346656037
    for byte in binary:
        fnv = ((fnv ^ byte) * 1099511628211) & ((1 << 64)-1)
    if len(binary) != profile["source_bytes"] or f"{fnv:016x}" != profile["source_fnv1a64"]:
        raise ValueError("Installed camera profile changed since technical capture")
    tables = []
    # Parse precisely the snapshot whose identity was checked, not a second open.
    with tifffile.TiffFile(io.BytesIO(binary)) as dcp:
        tags = dcp.pages[0].tags
        for tag in (50938, 50939):
            if tag in tags:
                if 50937 not in tags:
                    raise ValueError("HueSat data without dimensions")
                tables.append(HueSatMap(tuple(tags[50937].value), int(tags[51107].value) if 51107 in tags else 0,
                    np.asarray(tags[tag].value)))
            else:
                tables.append(None)
    if tables[0] is not None and tables[1] is not None and tables[0].dimensions != tables[1].dimensions:
        raise ValueError("Cannot interpolate mismatched dual-illuminant tables")
    weight = context["calibration_weight_first"]
    if not np.isfinite(weight) or not 0 <= weight <= 1:
        raise ValueError("Invalid profile illuminant interpolation weight")
    provenance = {"file": str(path), "sha256": hashlib.sha256(binary).hexdigest(), "fnv1a64": f"{fnv:016x}",
        "weight_first": weight, "hue_sat_dimensions": [None if t is None else list(t.dimensions) for t in tables],
        "hue_sat_encoding": [None if t is None else t.encoding for t in tables],
        "look_and_tone_used": False, "measured_colorimetric_calibration": False}
    return tables, provenance


def bounded_hue_sat(scene, tables, weight):
    """Evaluate the bounded DNG stage, counting every clamp. Never a scene default."""
    source = baseline.rgb_array(scene)
    if len(tables) != 2 or not np.isfinite(weight) or not 0 <= weight <= 1:
        raise ValueError("Invalid camera correction controls")
    clipped = np.clip(source, 0, 1)
    pixels = clipped.reshape(-1, 1, 3).astype(np.float32)
    hsv = cv2.cvtColor(pixels, cv2.COLOR_RGB2HSV).reshape(-1, 3).astype(np.float64)
    hsv[:, 0] /= 360
    if tables[0] is None and tables[1] is None:
        delta = np.tile([0., 1., 1.], (len(hsv), 1))
    elif tables[0] is None or tables[1] is None:
        delta = next(t for t in tables if t is not None).sample(hsv)
    else:
        delta = weight*tables[0].sample(hsv) + (1-weight)*tables[1].sample(hsv)
    value_encoded = hsv[:, 2]
    encoded = next((t.encoding == 1 and t.dimensions[2] > 1 for t in tables if t is not None), False)
    if encoded:
        value_encoded = np.where(value_encoded <= .0031308, value_encoded*12.92,
            1.055*value_encoded**(1/2.4)-.055)
    saturation = hsv[:, 1]*delta[:, 1]
    value = value_encoded*delta[:, 2]
    hsv[:, 0] = (hsv[:, 0] + delta[:, 0]/360) % 1 * 360
    hsv[:, 1] = np.minimum(saturation, 1)
    hsv[:, 2] = np.clip(value, 0, 1)
    if encoded:
        hsv[:, 2] = np.where(hsv[:, 2] <= .04045, hsv[:, 2]/12.92, ((hsv[:, 2]+.055)/1.055)**2.4)
    result = cv2.cvtColor(hsv.reshape(-1,1,3).astype(np.float32), cv2.COLOR_HSV2RGB).reshape(source.shape)
    # Preserve exact black and achromatic samples when their table value gain is identity.
    neutral = (pixels[:, 0].max(axis=1) == pixels[:, 0].min(axis=1)) & (delta[:, 2] == 1)
    result.reshape(-1,3)[neutral] = pixels[:, 0][neutral]
    return result, {"schema": "dfee.bounded-dcp-diagnostic.v1", "scene_referred_qualified": False,
        "input_negative_channels_clipped": int(np.count_nonzero(source < 0)),
        "input_above_one_channels_clipped": int(np.count_nonzero(source > 1)),
        "saturation_ceiling_pixels": int(np.count_nonzero(saturation > 1)),
        "value_ceiling_pixels": int(np.count_nonzero(value > 1)),
        "value_dependent": any(t is not None and t.dimensions[2] > 1 for t in tables)}


def inverse_color_matrix(scene, context):
    """Versioned linear candidate: no tone/look/table, clamp or inferred brightness."""
    conversion, camera_to_working = baseline.inverse_camera_characterization(context)
    source = baseline.rgb_array(scene)
    result = source.astype(np.float64) @ conversion.T
    if not np.isfinite(result).all():
        raise ValueError("Nonfinite inverse camera characterization")
    return result, {"schema": "dfee.camera-color-stage.v1", "route": "inverse-color-matrix-bradford.v1",
        "shape_hwc": list(source.shape), "working_space": "linear_prophoto_d50",
        "source_pixel_sha256": baseline.array_sha256(source), "corrected_pixel_sha256": baseline.array_sha256(result),
        "analysis_reuse_allowed": False, "requires_fresh_analysis_before_film": True,
        "camera_to_working_matrix": camera_to_working.tolist(),
        "technical_to_corrected_matrix": conversion.tolist(), "source_technical_context": context,
        "signed_hdr_preserved": True, "clipping_applied": False, "additional_exposure_ev": 0.,
        "source_exposure_ev_preserved": context.get("explicit_exposure_ev",0.),
        "exposure_calibrated": False, "film_applied": False, "look_tone_or_hue_sat_used": False}
