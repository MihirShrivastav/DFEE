"""Replay retained character traces; no RAW decode, profile edits or app promotion."""

import argparse
import json
import logging
from pathlib import Path
import sys

import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))

from tools import character_exposure as exposure
from tools import raw_baseline_reference as baseline
from tools import research_storage
from tools.character_foundation_reference import ColorMetrology, measure_trace
from tools.clipped_highlight_reference import digest
from tools.halation_reference import save_json
from tools.tone_readout_reference import Readout

LOG = logging.getLogger("character-readout-audit")
STAGE_PAIRS = (("exposed", "toned"), ("toned", "chroma_mapped"),
               ("chroma_mapped", "density_mapped"), ("density_mapped", "output"))


def ev_change(before, after):
    """A nonpositive luminance has no finite logarithmic exposure ratio."""
    if not np.isfinite([before, after]).all():
        raise ValueError("Nonfinite luminance")
    return float(np.log2(after / before)) if before > 0 and after > 0 else None


def summaries(records):
    result = {}
    for first, last in STAGE_PAIRS:
        values = [ev_change(r[first]["Y_D65"], r[last]["Y_D65"]) for r in records]
        valid = [v for v in values if v is not None]
        result[first + "_to_" + last] = {
            "valid_samples": len(valid), "undefined_samples": len(values) - len(valid),
            "ev_min_median_max": np.percentile(valid, [0, 50, 100]).tolist() if valid else None}
    return result


def audit_case(path, view, metrology):
    retained = json.loads(path.read_text())
    native_path = path.parent / "technical/report.json"
    native = json.loads(native_path.read_text())
    scene = native["scene_input"]
    if (retained["pixel_revision"] != scene["pixel_revision"]
            or native["film_analysis"]["pixel_revision"] != scene["pixel_revision"]
            or retained["camera_color"]["requested"] != "inverse-color-matrix"):
        raise ValueError("Expected fresh corrected-input analysis")
    readout = Readout(view)
    entries = {(e["variant"], e["region"]): e for e in native["character"]}
    outputs = [r for r in retained["outputs"] if r["region"] == "overview"]
    if len(outputs) != 6 or len({r["variant"] for r in outputs}) != 6:
        raise ValueError("Expected six unique retained overview controls")
    result = {"case": retained["case"], "source_report": str(path), "sha256": digest(path),
              "technical_report_sha256": digest(native_path), "pixel_revision": scene["pixel_revision"],
              "scope": "nine_fixed_grid_samples_per_variant_not_image_or_semantic_statistics", "variants": []}
    for record in outputs:
        ledger = record["exposure_context"]
        exposure.validate_context(ledger, scene, view)
        item = entries[record["variant"], "overview"]
        if item["profile"] != record["native_profile"] or item["film_ev"] != ledger["native_pre_character_ev"]:
            raise ValueError("Retained profile or exposure changed")
        samples, measured = item["sample_traces"], []
        saved = {tuple(s["proxy_xy"]): s["measurements"] for s in record["sample_traces"]}
        if (len(samples) != 9 or len(saved) != 9
                or {tuple(s["proxy_xy"]) for s in samples} != set(saved)):
            raise ValueError("Missing retained trace samples")
        brackets = {str(ev): [] for ev in (0., .5, 1.)}
        for sample in samples:
            metrics, _ = measure_trace(sample, readout, ledger["readout_ev"], view, metrology)
            original = saved[tuple(sample["proxy_xy"])]
            for stage, values in metrics.items():
                for key in ("L", "C", "Y_D65"):
                    if abs(values[key] - original[stage][key]) > 3e-6:
                        raise ValueError("Retained stage replay differs")
            measured.append(metrics)
            material = np.array(sample["output"], np.float32).reshape(1, 1, 3)
            before = material.copy()
            for ev in (0., .5, 1.):
                changed = {**ledger, "readout_ev": exposure.ev(ledger["readout_ev"] + ev)}
                shown = exposure.display(material, changed, scene, view, readout)
                brackets[str(ev)].append({"proxy_xy": sample["proxy_xy"],
                    "display": metrology.measure(shown[0, 0], display=True)})
            if not np.array_equal(material, before):
                raise ValueError("Readout mutated retained material")
        result["variants"].append({"variant": record["variant"], "stage_Y_changes": summaries(measured),
            "readout_offset_ev_samples": brackets, "original_exposure_context": ledger})
    LOG.info("%s: replayed 54 stage traces and fixed readout brackets", result["case"])
    return result


def run(output, reports):
    if not reports or len(set(p.resolve() for p in reports)) != len(reports):
        raise ValueError("Select unique retained case reports")
    output = research_storage.validate_output(REPO, output)
    view, metrology = baseline.AcesView(), ColorMetrology()
    cases = [audit_case(p, view, metrology) for p in reports]
    if len({c["case"] for c in cases}) != len(cases):
        raise ValueError("Duplicate case identities")
    output.mkdir()
    save_json(output / "report.json", {"schema": "dfee.character-readout-audit.v1", "status": "complete",
        "runner_sha256": digest(Path(__file__)), "view": view.provenance, "metrology": metrology.provenance,
        "cases": cases, "raw_decode": False, "app_changed": False, "profiles_changed": False,
        "automatic_brightness_fit": False, "photographic_bracket_review": "not_performed_sparse_samples_only"})


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--reports", type=Path, nargs="+", required=True)
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    run(args.output, args.reports)
