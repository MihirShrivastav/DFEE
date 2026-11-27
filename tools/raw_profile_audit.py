"""Read-only DCP/embedded-preview evidence for a completed RAW view diagnostic.

Uses existing host tifffile/rawpy/SciPy; no dependency installation or RAW development.
The sampled DNG hue/saturation tables are diagnostic, never an engine correction.
"""

import argparse
import colorsys
import io
import json
import logging
from pathlib import Path
import sys

import cv2
import numpy as np
import rawpy
from PIL import Image
import scipy
from scipy.interpolate import RegularGridInterpolator
import tifffile

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import raw_baseline_reference as baseline
from tools import research_storage
from tools.character_foundation_reference import ColorMetrology
from tools.clipped_highlight_reference import digest
from tools.halation_reference import save_json


def table_sampler(values, dimensions):
    hue, saturation, value = dimensions
    if value != 1 or hue < 2 or saturation < 2:
        raise ValueError("This diagnostic qualifies only a value-independent DNG table")
    field = np.asarray(values, dtype=np.float64).reshape(hue, saturation, 3)
    periodic = np.concatenate([field, field[:1]], axis=0)
    return RegularGridInterpolator((np.linspace(0, 1, hue+1), np.linspace(0, 1, saturation)), periodic,
        bounds_error=True)


def evaluate(stage_report, output):
    output = research_storage.validate_output(REPO, output)
    stage = json.loads(stage_report.read_text())
    if stage["schema"] != "dfee.raw-view-diagnostic.v1" or stage["status"] != "complete":
        raise ValueError("Need a completed technical stage diagnostic")
    source = Path(stage["source"])
    if digest(source) != stage["source_sha256"]:
        raise ValueError("RAW source identity mismatch")
    context = stage["modes"]["off"]["technical_context"]
    profile = Path(context["profile"]["source_file"])
    profile_bytes = profile.read_bytes()
    fnv = 14695981039346656037
    for byte in profile_bytes:
        fnv = ((fnv ^ byte) * 1099511628211) & ((1 << 64)-1)
    if (len(profile_bytes) != context["profile"]["source_bytes"]
            or f"{fnv:016x}" != context["profile"]["source_fnv1a64"]):
        raise ValueError("Installed DCP no longer matches the technical producer's profile")
    original = {"raw": digest(source), "profile": digest(profile), "stage_report": digest(stage_report)}
    output.mkdir()
    report = {"schema": "dfee.raw-profile-audit.v1", "source": str(source), "profile": str(profile),
        "input_sha256": original, "runner_sha256": digest(Path(__file__)),
        "dependencies": {"tifffile": tifffile.__version__, "rawpy": rawpy.__version__, "scipy": scipy.__version__},
        "film_applied": False, "app_changed": False, "profile_modified": False,
        "table_application": "probe-only DNG hue/saturation correction; look/tone not applied",
        "preview_scope": "embedded camera JPEG; not proof of the Windows Photos rendering path",
        "tables": {}, "probes": []}
    with tifffile.TiffFile(profile) as dcp:
        tags = dcp.pages[0].tags
        dims = tuple(tags[50937].value)
        samplers = [table_sampler(tags[tag].value, dims) for tag in (50938, 50939)]
        for tag in (50938, 50939, 50982):
            values = np.asarray(tags[tag].value).reshape(-1, 3)
            report["tables"][str(tag)] = {"role": "look" if tag == 50982 else "hue_sat_correction",
                "entries": len(values), "minimum_shift_sat_value": values.min(axis=0).tolist(),
                "maximum_shift_sat_value": values.max(axis=0).tolist()}
        report["hue_sat_dimensions"] = dims
        report["hue_sat_encoding"] = tags[51107].value if 51107 in tags else 0
    view, metrology = baseline.AcesView(), ColorMetrology()
    report["view"] = view.provenance
    report["metrology"] = metrology.provenance
    weight = context["calibration_weight_first"]
    controls = [item for item in stage["modes"]["off"]["views"]
                if item["scene"] == "overview" and item["ev"] == 0]
    if len(controls) != 1:
        raise ValueError("Profile audit requires one zero-EV technical overview control")
    probes = controls[0]["probes"]
    for probe in probes:
        before = np.asarray(probe["technical_rgb"])
        if before.min() < 0 or before.max() > 1:
            raise ValueError("Signed/HDR table extrapolation is not qualified by this probe diagnostic")
        h, s, v = colorsys.rgb_to_hsv(*before)
        delta = weight * samplers[0]((h, s)) + (1-weight) * samplers[1]((h, s))
        after = np.asarray(colorsys.hsv_to_rgb((h+delta[0]/360)%1,
            min(s*delta[1], 1), np.clip(v*delta[2], 0, 1)))
        report["probes"].append({"name": probe["name"], "before_rgb": before.tolist(),
            "table_hue_shift_sat_gain_value_gain": delta.tolist(), "after_rgb": after.tolist(),
            "before": metrology.measure(before), "after": metrology.measure(after),
            "viewed": [{"ev": ev, "before": metrology.measure(view.render((before*2**ev).reshape(1,1,3))[0,0], True),
                "after": metrology.measure(view.render((after*2**ev).reshape(1,1,3))[0,0], True)} for ev in (0,1,2)]})
    with rawpy.imread(str(source)) as raw:
        thumb = raw.extract_thumb()
        if thumb.format != rawpy.ThumbFormat.JPEG or len(thumb.data) > 8*1024**2:
            raise ValueError("Need an embedded JPEG within the explicit 8 MiB input bound")
        with Image.open(io.BytesIO(thumb.data)) as metadata:
            color_space = metadata.getexif().get_ifd(34665).get(40961)
            if color_space != 1 or metadata.info.get("icc_profile"):
                raise ValueError("Embedded preview needs an explicitly qualified sRGB interpretation")
        image = cv2.imdecode(np.frombuffer(thumb.data, dtype=np.uint8), cv2.IMREAD_COLOR)
        if image is None:
            raise ValueError("Embedded JPEG decode failed")
        h, w = image.shape[:2]
        factor = min(1., 1024/max(h,w))
        reduced = cv2.resize(image, (round(w*factor), round(h*factor)), interpolation=cv2.INTER_AREA)
        report["embedded_preview"] = {"encoded_bytes": len(thumb.data), "original_wh": [w,h],
            "exif_color_space": color_space, "icc_profile_present": False,
            "orientation": "decoded embedded pixels; no unverified RAW orientation reapplied",
            "png": baseline.write_png(output/"embedded-preview.png", reduced[:,:,::-1]/255.)}
    if original != {"raw": digest(source), "profile": digest(profile), "stage_report": digest(stage_report)}:
        raise ValueError("Read-only audit source changed")
    save_json(output/"report.json", report)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage-report", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO)
    evaluate(args.stage_report, args.output)
