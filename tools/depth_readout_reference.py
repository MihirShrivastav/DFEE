"""Fixed existing-control depth/readout ablation; guarded offline research only."""

import argparse
import json
import logging
from pathlib import Path
import sys
import time

import cv2
import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import character_exposure as exposure
from tools import float_raw_reference as raw
from tools import raw_baseline_reference as baseline
from tools import research_storage
from tools.character_foundation_reference import ColorMetrology, measure_trace
from tools.clipped_highlight_reference import digest, load_crop, panel
from tools.film_character_reference import verify_character, write_png
from tools.halation_reference import save_json
from tools.portra_character_reference import CASES, REVIEW_EV, display_statistics
from tools.tone_readout_reference import Readout, prune_proxies

LOG = logging.getLogger("depth-readout-reference")
MATERIALS = {"identity": "identity", "full": "curve01-standard",
             "zero": "depth02-zero", "half": "depth02-half"}
ARMS = (("A full | out+0", "full", 0.), ("B full | out+0.5", "full", .5),
        ("C full | out+1", "full", 1.), ("D zero | out+0", "zero", 0.),
        ("E half | out+0", "half", 0.), ("F half | out+0.5", "half", .5))


def verify_profiles(entries):
    original = entries["full"]["profile"]
    for key, amplitude in (("zero", 0.), ("half", .5)):
        profile = json.loads(json.dumps(entries[key]["profile"]))
        expected = json.loads(json.dumps(original))
        expected["id"] = "authored:depth02-" + key + ".v1"
        for zone in expected["zones_shadow_mid_highlight"]:
            zone["hue_lightness_ev"] = [x * amplitude for x in zone["hue_lightness_ev"]]
        if profile != expected:
            raise ValueError("Depth ablation changed unrelated controls")
        for a, b in zip(entries["full"].get("sample_traces", []), entries[key].get("sample_traces", []), strict=True):
            if any(a[s] != b[s] for s in ("proxy_xy", "input", "exposed", "toned", "chroma_mapped")):
                raise ValueError("Depth ablation changed upstream samples")
            if key == "zero" and b["density_mapped"] != b["chroma_mapped"]:
                raise ValueError("Zero depth did not bypass exactly")


def run(output, references, native_evidence=None):
    if not references or len(set(p.resolve() for p in references)) != len(references):
        raise ValueError("Select unique retained references")
    retained = [(p, json.loads(p.read_text())) for p in references]
    names = [r["case"] for _, r in retained]
    if len(set(names)) != len(names) or any(n not in CASES for n in names):
        raise ValueError("Select unique known cases")
    if native_evidence is not None and len(references) != 1:
        raise ValueError("Retained native replay requires exactly one case")
    output = research_storage.validate_output(REPO, output)
    view, metrology = baseline.AcesView(), ColorMetrology()
    readout = Readout(view)
    report = {"schema": "dfee.depth-readout-reference.v1", "status": "running", "cases": [],
        "native_sha256": digest(raw.EXE), "runner_sha256": digest(Path(__file__)), "view": view.provenance,
        "arms": ARMS, "app_changed": False, "shipping_profiles_changed": False,
        "automatic_placement": False, "visual_review": "pending", "evidence": "authored_control_ablation"}
    output.mkdir()
    started = time.perf_counter()
    try:
        for reference, prior in retained:
            case = prior["case"]
            LOG.info("%s: %s, four material controls, six viewed arms", case,
                "retained native replay" if native_evidence is not None else "one decode")
            old = json.loads((reference.parent / "technical/report.json").read_text())
            old_standard = next(o for o in prior["outputs"] if o["variant"] == "standard" and o["region"] == "overview")
            placement = REVIEW_EV[case]
            if (old_standard["exposure_context"]["view"] != exposure.view_binding(view)
                    or old_standard["exposure_context"]["input_placement_ev"] != placement
                    or any(old_standard["exposure_context"][k] != 0 for k in ("creative_film_ev", "readout_ev", "view_ev"))):
                raise ValueError("Reference exposure/view differs from the declared comparison")
            root = output / case
            root.mkdir()
            technical = native_evidence if native_evidence is not None else root / "technical"
            if native_evidence is None:
                _, transport = raw.run_case(Path("E:/new_raws") / CASES[case], technical, "on",
                    bounded=True, clip_policy="auto", camera_color="inverse-color-matrix",
                    character={"long_edge": 768, "crop_edge": 256, "trace_samples": True,
                        "variants": [{"id": k, "recipe": p, "film_ev": placement} for k, p in MATERIALS.items()]})
            else:
                transport = json.loads((technical / "transport.json").read_text())
            native = json.loads((technical / "report.json").read_text())
            scene = native["scene_input"]
            if (scene["statistics"] != old["scene_input"]["statistics"]
                    or scene["source_identity"] != old["scene_input"]["source_identity"]
                    or native["film_analysis"]["pixel_revision"] != scene["pixel_revision"]):
                raise ValueError("Corrected source scene changed")
            raw.verify_camera_color(native["scene_context"], "inverse-color-matrix")
            entry = {"case": case, "reference": str(reference), "reference_sha256": digest(reference),
                "seconds": transport["seconds"], "pixel_revision": scene["pixel_revision"],
                "native_evidence": str(technical), "native_report_sha256": digest(technical / "report.json"),
                "reused_native_outputs": native_evidence is not None, "outputs": []}
            for region in ("overview", "crop0", "crop1"):
                records = {r["variant"]: r for r in native["character"] if r["region"] == region}
                if set(records) != set(MATERIALS):
                    raise ValueError("Unexpected material controls")
                verify_profiles(records)
                previous = next(r for r in old["character"] if r["variant"] == "standard" and r["region"] == region)
                if (previous["profile"] != records["full"]["profile"]
                        or previous.get("sample_traces", []) != records["full"].get("sample_traces", [])):
                    raise ValueError("Retained standard profile or float traces changed")
                images = {}
                for key, record in records.items():
                    filename = f"character-{key}-{region}.pfm"
                    if record["filename"] != filename or record["recipe"] != MATERIALS[key] or record["film_ev"] != placement:
                        raise ValueError("Native recipe/exposure/filename mismatch")
                    images[key] = load_crop(technical, filename)
                    verify_character(record, scene, images[key])
                panels = []
                for label, key, readout_ev in ARMS:
                    image, record = images[key], records[key]
                    ledger = exposure.context(scene, view, input_ev=placement, readout_ev=readout_ev, origin="authored_review")
                    before = baseline.array_sha256(image)
                    shown = exposure.display(image, ledger, scene, view, readout)
                    traces = []
                    if region == "overview" and len(record.get("sample_traces", [])) != 9:
                        raise ValueError("Missing overview traces")
                    for sample in record.get("sample_traces", []):
                        x, y = sample["proxy_xy"]
                        if not np.array_equal(image[y, x], sample["output"]):
                            raise ValueError("Native trace/image mismatch")
                        metrics, pixel = measure_trace(sample, readout, readout_ev, view, metrology)
                        if not np.allclose(pixel, shown[y, x], atol=3e-6, rtol=0):
                            raise ValueError("Point/image view mismatch")
                        traces.append({"proxy_xy": [x, y], "measurements": metrics})
                    if baseline.array_sha256(image) != before:
                        raise ValueError("Readout mutated material")
                    if region == "overview" and key == "full" and readout_ev == 0:
                        expected = cv2.imread(str(reference.parent / "curve01-standard.png"))
                        if expected is None or expected.shape != shown.shape:
                            raise ValueError("Missing or differently scaled baseline PNG")
                        error = int(np.max(np.abs(np.rint(np.clip(shown, 0, 1) * 255).astype(int)
                            - expected[:, :, ::-1].astype(int))))
                        if error > 1:
                            raise ValueError("Baseline PNG differs by more than one code value")
                        entry["baseline_png_max_code_error"] = error
                    panels.append(panel(shown, label))
                    entry["outputs"].append({"label": label, "material": key, "region": region,
                        "exposure_context": ledger, "display_range": display_statistics(shown), "sample_traces": traces})
                write_png(root / f"{region}-depth-readout.png", np.concatenate([
                    np.concatenate(panels[i:i+2], axis=1) for i in range(0, 6, 2)], axis=0))
            entry["pruned_regenerable_proxies"] = prune_proxies(technical) if native_evidence is None else []
            save_json(root / "report.json", entry)
            report["cases"].append(entry)
            save_json(output / "report.json", report)
        if digest(raw.EXE) != report["native_sha256"]:
            raise ValueError("Native producer changed during the batch")
        report["status"] = "complete"
    except Exception as error:
        report.update(status="failed", failure={"type": type(error).__name__, "message": str(error)})
        LOG.exception("Depth/readout comparison failed")
        raise
    finally:
        report["seconds"] = time.perf_counter() - started
        save_json(output / "report.json", report)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--references", type=Path, nargs="+", required=True)
    parser.add_argument("--native-evidence", type=Path, help="Replay one completed native report/proxy set without a RAW decode; source is read-only")
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    run(args.output, args.references, args.native_evidence)
