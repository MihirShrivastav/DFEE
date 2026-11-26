"""Stock-independent native response controls and stage traces; guarded runner only."""

import argparse
import json
import logging
from pathlib import Path
import subprocess
import sys
import time

import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import raw_baseline_reference as baseline
from tools import float_raw_reference as raw
from tools import research_storage
from tools.clipped_highlight_reference import digest, load_crop, panel
from tools.film_character_reference import verify_character, write_png
from tools.halation_reference import save_json
from tools.install_mapping_reference import load_dependencies
from tools.portra_character_reference import CASES, display_statistics
from tools.tone_readout_reference import Readout, prune_proxies

LOG = logging.getLogger("character-foundation")
STAGES = ("input", "exposed", "toned", "chroma_mapped", "density_mapped", "output")
VARIANTS = (("identity", "identity", 0., 1.), ("tone", "foundation-tone", 0., 1.),
            ("density", "foundation-density", 0., 1.), ("chroma", "foundation-chroma", 0., 1.),
            ("combined", "foundation-combined", 0., 1.), ("placement", "foundation-combined", 1., 0.))


class ColorMetrology:
    """One D65 Oklab diagnostic convention for scene and display, not stock fitting."""

    def __init__(self):
        load_dependencies()
        import colour
        self.colour = colour
        white = colour.xy_to_XYZ([.3127, .3290])
        self.adapt = colour.adaptation.matrix_chromatic_adaptation_VonKries(
            baseline.PROPHOTO_TO_PCS @ np.ones(3), white, transform="Bradford")
        self.srgb_matrix = colour.RGB_COLOURSPACES["sRGB"].matrix_RGB_to_XYZ
        self.provenance = {"colour_version": colour.__version__, "coordinate": "Oklab_D65",
            "scene_to_XYZ_D65": (self.adapt @ baseline.PROPHOTO_TO_PCS).tolist(),
            "display_to_XYZ_D65": self.srgb_matrix.tolist(), "display_decode": "eotf_sRGB_measurement_only",
            "relative_chroma": "C_over_positive_L_not_universal_perceptual_saturation",
            "hue_null_below_C": .0002, "native_rounded_matrix_pair_not_used_for_metrology": True}

    def measure(self, rgb, display=False):
        rgb = np.asarray(rgb, dtype=np.float64)
        if rgb.shape != (3,) or not np.isfinite(rgb).all():
            raise ValueError("Expected a finite RGB triplet")
        xyz = (self.srgb_matrix @ self.colour.models.eotf_sRGB(rgb) if display
               else self.adapt @ baseline.PROPHOTO_TO_PCS @ rgb)
        lab = self.colour.XYZ_to_Oklab(xyz)
        if not np.isfinite(lab).all():
            raise ValueError("Nonfinite metrology result")
        lightness, a, b = map(float, lab)
        chroma = float(np.hypot(a, b))
        return {"L": lightness, "C": chroma,
            "hue_degrees": float(np.degrees(np.arctan2(b, a)) % 360) if chroma >= .0002 else None,
            "C_over_L": chroma / lightness if lightness > 0 else None, "Y_D65": float(xyz[1])}


def measure_trace(sample, readout, ev, view, metrology):
    result = {stage: metrology.measure(sample[stage]) for stage in STAGES}
    material = np.array(sample["output"], np.float32).reshape(1, 1, 3)
    graded = readout.apply(material, ev)
    display = view.render(graded)
    result["readout"] = metrology.measure(graded[0, 0])
    result["display"] = metrology.measure(display[0, 0], display=True)
    return result, display[0, 0]


def atlas_image(atlas, view, readout, output):
    names = ("identity", "foundation-tone", "foundation-density", "foundation-chroma", "foundation-combined")
    panels = []
    for name in names:
        grid = np.zeros((12 * 20, 12 * 20, 3), np.float32)
        for sample in atlas:
            if sample["recipe"] != name:
                continue
            row = (-4., 0., 4.).index(sample["authored_exposure_scale_ev"]) * 4
            row += (0., .05, .2, .5).index(sample["relative_chroma"])
            col = sample["hue_degrees"] // 30
            rgb = np.array(sample["output"], np.float32).reshape(1, 1, 3)
            grid[row*20:(row+1)*20, col*20:(col+1)*20] = view.render(readout.apply(rgb, 1))[0, 0]
        panels.append(panel(grid, name.replace("foundation-", "") + " | EV -4/0/+4"))
    write_png(output / "atlas-view.png", np.concatenate(panels, axis=1))


def run(output, cases):
    if not cases or len(set(cases)) != len(cases) or any(c not in CASES for c in cases):
        raise ValueError("Select unique known cases")
    output = research_storage.validate_output(REPO, output)
    view, metrology = baseline.AcesView(), ColorMetrology()
    readout = Readout(view)
    output.mkdir()
    started = time.perf_counter()
    report = {"schema": "dfee.character-foundation-reference.v1", "status": "running",
        "native_sha256": digest(raw.EXE), "runner_sha256": digest(Path(__file__)),
        "view": view.provenance, "metrology": metrology.provenance, "variants": VARIANTS,
        "profile_evidence": "authored_engine_controls_no_film_stock_tuning",
        "scene_ev": 0., "view_ev": 0., "automatic_placement": False,
        "app_changed": False, "visual_review": "pending", "cases": []}
    save_json(output / "report.json", report)
    try:
        LOG.info("native synthetic hue/chroma/exposure atlas")
        subprocess.run([str(raw.EXE), "--self-test", str(output / "controls")], check=True, capture_output=True)
        controls = json.loads((output / "controls/report.json").read_text())
        atlas = controls["response_atlas"]
        atlas_image(atlas, view, readout, output)
        save_json(output / "atlas-metrics.json", [{"recipe": s["recipe"],
            "authored_exposure_scale_ev": s["authored_exposure_scale_ev"], "input_hue_degrees": s["hue_degrees"],
            "input_relative_chroma": s["relative_chroma"],
            "measurements": measure_trace(s, readout, 1., view, metrology)[0]} for s in atlas])
        report["synthetic_samples"] = len(atlas)
        for case in cases:
            LOG.info("%s: one native decode, isolated controls and exposure-order comparison", case)
            root = output / case
            root.mkdir()
            _, transport = raw.run_case(Path("E:/new_raws") / CASES[case], root / "technical",
                "on", bounded=True, clip_policy="auto", character={"long_edge": 768, "crop_edge": 256,
                    "trace_samples": True, "variants": [{"id": k, "recipe": p, "film_ev": f} for k,p,f,r in VARIANTS]})
            native = json.loads((root / "technical/report.json").read_text())
            images, entries = {}, {}
            for item in native["character"]:
                key, region = item["variant"], item["region"]
                if key not in {v[0] for v in VARIANTS} or region not in ("overview", "crop0", "crop1"):
                    raise ValueError("Unexpected variant/region")
                spec = next(v for v in VARIANTS if v[0] == key)
                if item["recipe"] != spec[1] or item["film_ev"] != spec[2]:
                    raise ValueError("Wrong variant profile/exposure")
                filename = f"character-{key}-{region}.pfm"
                if item["filename"] != filename or (key, region) in images:
                    raise ValueError("Unexpected/duplicate artifact")
                image = load_crop(root / "technical", filename)
                verify_character(item, native["scene_input"], image)
                images[key, region], entries[key, region] = image, item
            entry = {"case": case, "source": CASES[case], "native_seconds": transport["seconds"], "outputs": []}
            for region in ("overview", "crop0", "crop1"):
                panels = []
                for key, recipe, film_ev, readout_ev in VARIANTS:
                    source, item = images[key, region], entries[key, region]
                    before = baseline.array_sha256(source)
                    display = view.render(readout.apply(source, readout_ev))
                    record = {"variant": key, "region": region, "film_ev": film_ev, "readout_ev": readout_ev,
                        "native": item, "display_range": display_statistics(display), "sample_traces": []}
                    for sample in item.get("sample_traces", []):
                        x, y = sample["proxy_xy"]
                        if not np.array_equal(source[y,x], sample["output"]):
                            raise ValueError("Serialized native trace differs from actual float image")
                        metrics, single = measure_trace(sample, readout, readout_ev, view, metrology)
                        if not np.allclose(single, display[y,x], atol=3e-6, rtol=0):
                            raise ValueError("Point and image viewing mismatch")
                        record["sample_traces"].append({"proxy_xy": [x,y], "measurements": metrics})
                    if region == "overview" and len(record["sample_traces"]) != 9:
                        raise ValueError("Missing bounded native traces")
                    if baseline.array_sha256(source) != before:
                        raise ValueError("Source modified by viewing")
                    entry["outputs"].append(record)
                    panels.append(panel(display, f"{key} | film {film_ev:+g} / readout {readout_ev:+g}"))
                write_png(root / f"{region}-foundation.png", np.concatenate([
                    np.concatenate(panels[i:i+2], axis=1) for i in range(0,6,2)], axis=0))
            entry["pruned_regenerable_proxies"] = prune_proxies(root / "technical")
            save_json(root / "report.json", entry)
            report["cases"].append(entry)
            save_json(output / "report.json", report)
        if digest(raw.EXE) != report["native_sha256"]:
            raise ValueError("Native producer changed during evaluation")
        report["status"] = "complete"
    except Exception:
        report["status"] = "failed"
        LOG.exception("Foundation reference failed")
        raise
    finally:
        report["seconds"] = time.perf_counter() - started
        save_json(output / "report.json", report)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cases", nargs="+", choices=CASES, default=["daylight", "night", "reflective", "portrait", "flower"])
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    run(args.output, args.cases)
