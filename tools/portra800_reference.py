"""Conditional Portra 800 negative/paper evaluation on read-only RAWs."""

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
from tools import research_storage
from tools import scene_film_pipeline_reference as pipeline
from tools.clipped_highlight_reference import digest, load_crop, panel
from tools.film_exposure_reference import ExposureLedger
from tools.halation_reference import save_json

LOG = logging.getLogger("portra800-reference")
CASES = {"daylight": raw.CORPUS["lighthouse"], "night": raw.CORPUS["night"],
         "interior_canon": "Free Raw Files - Tag @signatureeditsco - _MG_2862.CR2",
         "portrait_nikon": "free raws from www.signatureedits.com - tag @signatureeditsco DAO_5332.nef"}


def run(output, cases):
    if not cases or len(set(cases)) != len(cases) or any(c not in CASES for c in cases):
        raise ValueError("Select unique known cases")
    output = research_storage.validate_output(REPO, output)
    started = time.perf_counter()
    renderer = pipeline.SceneFilmPipeline("portra800", allow_incomplete_print=True)
    sources = {n: digest(REPO / "tools" / n) for n in (
        "portra800_reference.py", "scene_film_pipeline_reference.py", "optical_curve_repair_reference.py",
        "optical_readout_reference.py", "optical_material_reference.py", "film_gamut_reference.py",
        "film_exposure_reference.py", "forward_mapping_reference.py", "film_material_reference.py")}
    reference_scene = np.array([[.184]*3, [.08, .12, .18], [.35, .18, .1]])
    first = renderer.render(reference_scene, input_policy="xy", output_policy="oklch")
    viewed = renderer.render(reference_scene, ExposureLedger(readout_ev=1), input_policy="xy", output_policy="oklch")
    np.testing.assert_array_equal(first.amounts.values, viewed.amounts.values)
    np.testing.assert_array_equal(first.material_xyz, viewed.material_xyz)
    report = {"schema": "dfee.portra800-reference.v1", "status": "running", "app_changed": False,
        "producers_sha256": sources, "sources": renderer.runtime.sources,
        "profile": renderer.profile.audit(), "readout": renderer.readout_metadata,
        "scope": "conditional_restricted_band_Portra800_negative_Endura_print_not_calibrated_stock",
        "controls": {"readout_exposure_preserves_film_and_print_state": True,
                     "neutral_and_colored_scene": first.report}, "cases": [],
        "illumination": "technical_RAW_WB_then_declared_profile_D55_not_recovered_illuminant_spectrum",
        "grain_halation_bloom": "not_added_source_texture_and_glow_retained"}
    output.mkdir()
    save_json(output / "report.json", report)
    try:
        for name in cases:
            LOG.info("%s: technical decode %s", name, CASES[name])
            root = output / name
            root.mkdir()
            entry = {"case": name, "source": CASES[name], "status": "running", "regions": []}
            report["cases"].append(entry)
            try:
                regions, trace = raw.run_case(Path("E:/new_raws") / CASES[name], root / "technical", "on",
                                              bounded=True, clip_policy="auto")
            except raw.UnsupportedCase as error:
                entry.update(status="unsupported_input", reason=str(error))
                save_json(output / "report.json", report)
                continue
            entry.update(scene_descriptor=trace["scene_input_descriptor"], clipping_policy=trace["clipping_policy"])
            for region in ["overview", *[f"crop{i}" for i in range(min(2, len(regions)))]]:
                LOG.info("%s/%s: film exposure brackets", name, region)
                scene = load_crop(root / "technical", region+".pfm")
                images, steps = [], []
                for ev in (-2, 0, 2):
                    result = renderer.render(scene.reshape(-1, 3), ExposureLedger(film_ev=ev),
                                             input_policy="xy", output_policy="oklch")
                    steps.append(result.report)
                    images.append(panel(result.display.reshape(scene.shape),
                        f"Portra 800 conditional print | {name}/{region} | film {ev:+d} EV | fixed printer/readout"))
                pipeline.write_image(root / (region+"-portra800.png"), np.concatenate(images))
                entry["regions"].append({"name": region, "geometry": list(scene.shape), "steps": steps})
            removed = []
            technical = root / "technical"
            for path in technical.glob("*.pfm"):
                if research_storage.is_link(path) or path.resolve().parent != technical.resolve():
                    raise ValueError("Unsafe proxy cleanup")
                removed.append({"name": path.name, "bytes": path.stat().st_size, "sha256": digest(path)})
                path.unlink()
            entry.update(status="complete", pruned_regenerable_proxies=removed,
                         visual_review="pending_separate_review")
            save_json(root / "report.json", entry)
            save_json(output / "report.json", report)
        if any(digest(REPO / "tools" / n) != sha for n, sha in sources.items()):
            raise ValueError("Producer changed during execution")
        if pipeline.optical.dependency.verify() != report["sources"]:
            raise ValueError("Pinned optical inputs changed")
        report["status"] = "complete"
        report["decision"] = "conditional_visual_comparator_not_full_spectral_or_stock_acceptance"
    except Exception:
        report["status"] = "failed"
        LOG.exception("Portra 800 batch failed")
        raise
    finally:
        report["seconds"] = time.perf_counter()-started
        save_json(output / "report.json", report)
    print(json.dumps({"status": report["status"], "seconds": report["seconds"],
                      "cases": [{"case": c["case"], "status": c["status"]} for c in report["cases"]]}))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cases", nargs="+", choices=CASES, default=["daylight", "night", "portrait_nikon"])
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    run(args.output, args.cases)
