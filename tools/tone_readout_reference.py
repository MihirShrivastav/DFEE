"""Exposure/tone separation experiment; launch through research_storage.py."""

import argparse
import json
import logging
from pathlib import Path
import sys
import time

import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import float_raw_reference as raw
from tools import raw_baseline_reference as baseline
from tools import research_storage
from tools.clipped_highlight_reference import digest, load_crop, panel
from tools.film_character_reference import image_stats, verify_character, write_png
from tools.halation_reference import save_json
from tools.scene_analysis_reference import CASES

LOG = logging.getLogger("tone-readout-reference")


class Readout:
    """Established OCIO grading in linear ACEScg, followed by the pinned view."""

    def __init__(self, view, contrast=1., shadows=1., highlights=1.):
        controls = (contrast, shadows, highlights)
        if any(not np.isfinite(c) or not .5 <= c <= 1.5 for c in controls):
            raise ValueError("Readout controls must be finite within [0.5,1.5]")
        self.view = view
        self.identity = controls == (1., 1., 1.)
        ocio = view.ocio
        primary = ocio.GradingPrimary(ocio.GRADING_LIN)
        primary.contrast = ocio.GradingRGBM(1., 1., 1., contrast)
        primary.clampBlack = primary.NoClampBlack
        primary.clampWhite = primary.NoClampWhite
        tone = ocio.GradingTone(ocio.GRADING_LIN)
        tone.shadows.master = shadows
        tone.highlights.master = highlights
        primary.validate(ocio.GRADING_LIN)
        tone.validate()
        group = ocio.GroupTransform()
        group.appendTransform(ocio.ColorSpaceTransform(src="ACES2065-1", dst="ACEScg"))
        group.appendTransform(ocio.GradingPrimaryTransform(primary, ocio.GRADING_LIN))
        group.appendTransform(ocio.GradingToneTransform(tone, ocio.GRADING_LIN))
        group.appendTransform(ocio.ColorSpaceTransform(src="ACEScg", dst="ACES2065-1"))
        processor = view.config.getProcessor(group)
        self.cpu = processor.getDefaultCPUProcessor()
        self.from_ap0 = np.linalg.inv(view.to_ap0)
        self.provenance = {"space": "linear_ACEScg", "contrast": contrast,
            "shadows": shadows, "highlights": highlights,
            "primary": str(primary), "tone": str(tone),
            "processor_cache_id": processor.getCacheID(),
            "authored_test_settings_not_stock_calibration": True,
            "additional_display_tone_mapper": False}

    def apply(self, scene, readout_ev=0.):
        source = baseline.rgb_array(scene)
        ev = baseline.validate_ev(readout_ev)
        result = np.array(source * 2. ** ev, dtype=np.float32, order="C")
        if not np.isfinite(result).all():
            raise ValueError("Readout exposure overflow")
        if not self.identity:
            ap0 = np.array(result @ self.view.to_ap0.T, dtype=np.float32, order="C")
            self.cpu.applyRGB(ap0)
            result = np.asarray(ap0 @ self.from_ap0.T, dtype=np.float32)
        if not np.isfinite(result).all():
            raise ValueError("Nonfinite graded samples")
        return result


def variants():
    # Fixed brackets, not fitted per photograph. Tone rows use the same +1 EV.
    return (("baseline", "combined", 0, 0, "identity"),
            ("readout +1", "combined", 0, 1, "identity"),
            ("readout +2", "combined", 0, 2, "identity"),
            ("film +1", "combined", 1, 0, "identity"),
            ("film +2", "combined", 2, 0, "identity"),
            ("readout +1 soft contrast", "combined", 0, 1, "soft"),
            ("readout +1 shadow/highlight", "combined", 0, 1, "zones"),
            ("no color readout +1", "identity", 0, 1, "identity"))


def prune_proxies(directory):
    records = []
    for path in directory.glob("*.pfm"):
        if research_storage.is_link(path) or path.resolve().parent != directory.resolve():
            raise ValueError("Unsafe readout proxy cleanup")
        records.append({"name": path.name, "bytes": path.stat().st_size, "sha256": digest(path)})
        path.unlink()
    return records


def run(output, cases):
    if not cases or len(set(cases)) != len(cases) or any(c not in CASES for c in cases):
        raise ValueError("Select unique known cases")
    output = research_storage.validate_output(REPO, output)
    view = baseline.AcesView()
    treatments = {"identity": Readout(view), "soft": Readout(view, contrast=.9),
                  "zones": Readout(view, shadows=1.15, highlights=.9)}
    native_sha = digest(raw.EXE)
    report = {"schema": "dfee.tone-readout-reference.v1", "status": "running",
        "native_sha256": native_sha, "runner_sha256": digest(Path(__file__)),
        "view": view.provenance, "treatments": {k: v.provenance for k, v in treatments.items()},
        "scene_ev": 0, "view_ev": 0, "automatic_placement": False,
        "stock_calibrated": False, "app_changed": False, "cases": [], "visual_review": "pending"}
    output.mkdir()
    started = time.perf_counter()
    save_json(output / "report.json", report)
    try:
        for case in cases:
            LOG.info("%s: decode once, native film exposure brackets", case)
            root = output / case
            root.mkdir()
            _, trace = raw.run_case(Path("E:/new_raws") / CASES[case], root / "technical",
                "on", bounded=True, clip_policy="auto", character={"recipes": ["identity", "combined"],
                    "long_edge": 768, "crop_edge": 256, "film_ev": 0, "exposure_brackets": True})
            technical = root / "technical"
            native = json.loads((technical / "report.json").read_text())
            images = {}
            entries = {}
            for entry in native["character"]:
                ev = entry["film_ev"]
                if ev not in (0, 1, 2) or entry["recipe"] not in ("identity", "combined"):
                    raise ValueError("Unexpected native bracket")
                region = entry["region"]
                if region not in ("overview", "crop0", "crop1"):
                    raise ValueError("Unexpected region")
                expected = f"character-{entry['recipe']}-{region}-ev{int(ev)}.pfm"
                if entry["filename"] != expected:
                    raise ValueError("Unexpected bracket filename")
                image = load_crop(technical, expected)
                verify_character(entry, native["scene_input"], image)
                key = entry["recipe"], int(ev), region
                if key in images:
                    raise ValueError("Duplicate bracket")
                images[key], entries[key] = image, entry
            entry = {"case": case, "source": CASES[case], "seconds": trace["seconds"],
                "capture": trace["capture"], "outputs": [], "comparisons": [],
                "visual_review": "pending"}
            for region in ("overview", "crop0", "crop1"):
                if ("combined", 0, region) not in images:
                    continue
                panels = []
                displayed = {}
                for label, recipe, film_ev, readout_ev, treatment in variants():
                    key = recipe, film_ev, region
                    image = images[key]
                    before = baseline.array_sha256(image)
                    graded = treatments[treatment].apply(image, readout_ev)
                    display = view.render(graded)
                    if baseline.array_sha256(image) != before:
                        raise ValueError("Readout mutated native material samples")
                    displayed[label] = display
                    # Two-line labels remain readable on small crop panels.
                    panels.append(panel(display, label))
                    entry["outputs"].append({"label": label, "region": region, "film_ev": film_ev,
                        "readout_ev": readout_ev, "view_ev": 0, "treatment": treatment,
                        "source_sha256": before, "before": image_stats(image),
                        "after": image_stats(graded), "native_character": entries[key],
                        "display_percentiles": np.percentile(display, [1, 50, 99]).tolist()})
                comparison = np.concatenate([np.concatenate(panels[i:i+2], axis=1)
                                             for i in range(0, len(panels), 2)], axis=0)
                write_png(root / f"{region}-readout.png", comparison)
                for ev in (1, 2):
                    diff = np.abs(displayed[f"film +{ev}"] - displayed[f"readout +{ev}"])
                    entry["comparisons"].append({"region": region, "ev": ev,
                        "film_vs_readout_display_mae": float(diff.mean()),
                        "film_vs_readout_display_max": float(diff.max())})
            # Native identity scaling checks isolate exposure from character behavior.
            entry["identity_scaling_max_error"] = max(float(np.max(np.abs(
                images["identity", ev, "overview"] - images["identity", 0, "overview"] * 2. ** ev)))
                for ev in (1, 2))
            entry["pruned_regenerable_proxies"] = prune_proxies(technical)
            save_json(root / "report.json", entry)
            report["cases"].append(entry)
            save_json(output / "report.json", report)
        if digest(raw.EXE) != native_sha:
            raise ValueError("Native producer changed during evaluation")
        report["status"] = "complete"
    except Exception:
        report["status"] = "failed"
        LOG.exception("Tone/readout experiment failed")
        raise
    finally:
        report["seconds"] = time.perf_counter() - started
        save_json(output / "report.json", report)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cases", nargs="+", choices=CASES, default=list(CASES))
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    run(args.output, args.cases)
