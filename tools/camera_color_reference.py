"""Sequential cross-camera RAW color qualification, no film or app-default changes."""

import argparse
import json
import logging
from pathlib import Path
import sys
import time

import cv2
import numpy as np
import scipy
import tifffile

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import camera_color as color
from tools import float_raw_reference as raw
from tools import raw_baseline_reference as baseline
from tools import research_storage
from tools.character_foundation_reference import ColorMetrology
from tools.clipped_highlight_reference import digest, load_crop, panel
from tools.halation_reference import save_json
from tools.raw_view_diagnostic import probe_rgb
from tools.tone_readout_reference import prune_proxies

LOG = logging.getLogger("camera-color-reference")
CASES = {"flower": ("9503186366.rw2", 2.),
    "canon": ("Free Raw Files - Tag @signatureeditsco - _MG_2862.CR2", 1.),
    "portrait": ("free raws from www.signatureedits.com - tag @signatureeditsco DAO_5332.nef", 1.),
    "sony": (raw.CORPUS["sony"], 1.), "night": (raw.CORPUS["night"], 1.),
    "reflective": (raw.CORPUS["reflective"], 2.), "daylight": (raw.CORPUS["lighthouse"], 2.)}


def contract_checks(scene, context, tables, weight):
    sample = scene.reshape(-1,3)[::max(1,scene.size//3//4096)].reshape(-1,1,3)
    corrected, stage = color.inverse_color_matrix(sample, context)
    scaled, _ = color.inverse_color_matrix(sample*4, context)
    conversion = np.asarray(stage["technical_to_corrected_matrix"])
    camera = np.asarray(stage["camera_to_working_matrix"])
    neutral = np.asarray(context["selected_camera_neutral"])
    expected_xyz = np.array([.3457/.3585, 1., (1-.3457-.3585)/.3585])
    neutral_xyz = baseline.PROPHOTO_TO_PCS @ camera @ neutral
    # Normalize relative camera-neutral intensity; chromaticity remains the invariant.
    neutral_xyz /= neutral_xyz[1]
    dcp, dcp_report = color.bounded_hue_sat(sample, tables, weight)
    dcp_scaled, _ = color.bounded_hue_sat(sample*4, tables, weight)
    return {"inverse_matrix": {
        "exposure_scaling_max_abs_error": float(np.max(np.abs(scaled-corrected*4))),
        "round_trip_max_abs_error": float(np.max(np.abs(corrected @ np.linalg.inv(conversion).T-sample))),
        "camera_neutral_xyz_error": float(np.max(np.abs(neutral_xyz-expected_xyz))),
        "black_preserved": bool(np.array_equal(color.inverse_color_matrix(np.zeros((1,1,3)), context)[0], np.zeros((1,1,3))))},
        "bounded_dcp": {"exposure_scaling_max_abs_error": float(np.max(np.abs(dcp_scaled-dcp*4))),
            "domain": dcp_report, "not_exposure_homogeneous_by_design": True}}


def evaluate(output, cases):
    if not cases or len(set(cases)) != len(cases) or set(cases)-set(CASES):
        raise ValueError("Select unique known cases")
    output = research_storage.validate_output(REPO, output)
    view, metrology = baseline.AcesView(), ColorMetrology()
    output.mkdir()
    started = time.perf_counter()
    report = {"schema": "dfee.camera-color-reference.v1", "status": "running", "cases": [],
        "view": view.provenance, "metrology": metrology.provenance,
        "native_sha256": digest(raw.EXE), "runner_sha256": digest(Path(__file__)),
        "camera_color_sha256": digest(Path(color.__file__)),
        "dependencies": {"numpy": np.__version__, "scipy": scipy.__version__, "tifffile": tifffile.__version__},
        "routes": list(color.ROUTES), "app_changed": False, "film_applied": False,
        "automatic_placement_or_exposure_matching": False,
        "sampling": "1024-edge AREA technical overview; nonlinear DCP applied after reduction; native crop also evaluated",
        "exposure_order": "camera color route -> explicit uniform gain -> unchanged ACES",
        "visual_review": "pending actual image inspection; no automatic promotion",
        "integration_decision": "pending numerical and photographic review"}
    save_json(output/"report.json", report)
    try:
        for case in cases:
            source_name, placement = CASES[case]
            source = Path("E:/new_raws")/source_name
            root = output/case
            root.mkdir()
            LOG.info("%s: decode once; compare three camera routes at 0 and %+.1f EV", case, placement)
            _, trace = raw.run_case(source, root/"technical", "on", bounded=True, clip_policy="auto")
            context = trace["capture"]["technical_context"]
            tables, provenance = color.read_profile(context)
            weight = provenance["weight_first"]
            entry = {"case": case, "source": str(source), "source_sha256": digest(source),
                "make": trace["capture"]["make"], "model": trace["capture"]["model"],
                "profile": provenance, "placement_ev": placement, "placement_evidence": "authored_review_not_calibration",
                "repair": trace["repair"], "scene_input_verified": trace["scene_input_verified"],
                "technical_context": context, "regions": {}}
            report["cases"].append(entry)
            for region in ("overview", "crop0"):
                scene = load_crop(root/"technical", region+".pfm")
                source_hash = baseline.array_sha256(scene)
                inverse, stage = color.inverse_color_matrix(scene, context)
                dcp, bounds = color.bounded_hue_sat(scene, tables, weight)
                fields = (scene, dcp, inverse)
                details = {"source_sha256": source_hash, "inverse_stage": stage, "bounded_dcp": bounds,
                    "scene_statistics": {route: baseline.stats(field) for route, field in zip(color.ROUTES, fields)},
                    "views": []}
                entry["regions"][region] = details
                rows = []
                for ev in (0., placement):
                    panels = []
                    for route, field in zip(color.ROUTES, fields):
                        encoded = view.render(field, ev)
                        # Compact equal-sized overviews; crop0 is retained at native pixel scale.
                        shown = cv2.resize(encoded, (768, round(encoded.shape[0]*768/encoded.shape[1])),
                            interpolation=cv2.INTER_AREA) if region == "overview" else encoded
                        panels.append(panel(shown, f"{route} | in{ev:+g}"))
                        probes = []
                        for x,y in ((.25,.2),(.5,.5),(.75,.7)):
                            sample = probe_rgb(field, x, y)
                            probes.append({"xy_normalized": [x,y], "scene_rgb": sample.tolist(),
                                "scene": metrology.measure(sample),
                                "display": metrology.measure(probe_rgb(encoded,x,y), True)})
                        details["views"].append({"route": route, "input_ev": ev,
                            "display_statistics": baseline.stats(encoded), "probes": probes})
                        if region == "overview" and ev == placement and route in ("matrix-only", "inverse-color-matrix"):
                            baseline.write_png(root/f"{route}.png", encoded)
                    rows.append(np.concatenate(panels, axis=1))
                baseline.write_png(root/f"{region}-comparison.png", np.concatenate(rows,axis=0))
                if region == "overview":
                    entry["contract_checks"] = contract_checks(scene, context, tables, weight)
                    simple = [panel(baseline.legacy_view(field, placement), route+" | clipped sRGB diagnostic")
                        for route,field in zip(color.ROUTES, fields)]
                    baseline.write_png(root/"clipped-srgb-comparison.png", np.concatenate(simple,axis=1))
                if baseline.array_sha256(scene) != source_hash:
                    raise ValueError("Camera correction/view mutated retained technical samples")
                # Camera profiling is not qualified by these diagnostics, but the linear contract must pass.
                checks = entry.get("contract_checks", {}).get("inverse_matrix")
                if checks and (not checks["black_preserved"] or checks["camera_neutral_xyz_error"] > 1e-6
                        or checks["exposure_scaling_max_abs_error"] > 1e-10 or checks["round_trip_max_abs_error"] > 1e-10):
                    raise ValueError("Inverse-matrix numerical contract failed")
            entry["pruned_regenerable_proxies"] = prune_proxies(root/"technical")
            entry["seconds"] = trace["seconds"]
            save_json(output/"report.json", report)
        if digest(raw.EXE) != report["native_sha256"]:
            raise ValueError("Native producer changed during corpus run")
        report["status"] = "complete"
    except Exception as error:
        report.update(status="failed", error_type=type(error).__name__, error=str(error))
        LOG.exception("Camera-color qualification failed")
        raise
    finally:
        report["seconds"] = time.perf_counter()-started
        save_json(output/"report.json", report)
    return report


def replay_contracts(output, sources):
    """Verify final stage metadata/matrices without regenerating RAW proxies."""
    output = research_storage.validate_output(REPO, output)
    output.mkdir()
    result = {"schema": "dfee.camera-color-contract-review.v1", "sources": [], "cases": [],
        "scope": "matrix replay and synthetic contract controls, not a new photographic render",
        "camera_color_sha256": digest(Path(color.__file__)),
        "baseline_sha256": digest(Path(baseline.__file__)), "app_changed": False}
    seen = set()
    for source in sources:
        report = json.loads(source.read_text())
        if report["schema"] != "dfee.camera-color-reference.v1":
            raise ValueError("Unknown camera qualification report")
        result["sources"].append({"file": str(source), "sha256": digest(source), "status": report["status"]})
        for case in report["cases"]:
            if "contract_checks" not in case:
                continue
            if case["case"] in seen:
                raise ValueError("Duplicate camera case in contract replay")
            seen.add(case["case"])
            context = case["technical_context"]
            tables, profile = color.read_profile(context)
            sample = np.array([[[0.,0.,0.],[.18,.18,.18],[-.1,.4,2.],[4.,2.,.5]]])
            corrected, stage = color.inverse_color_matrix(sample,context)
            old = case["regions"]["overview"]["inverse_stage"]
            difference = float(np.max(np.abs(np.asarray(old["camera_to_working_matrix"])-stage["camera_to_working_matrix"])))
            if difference > 1e-14:
                raise ValueError("Final characterization differs from photographed candidate")
            checks = contract_checks(sample,context,tables,profile["weight_first"])
            result["cases"].append({"case":case["case"], "matrix_max_difference_from_rendered_candidate": difference,
                "synthetic_stage":stage, "contract_checks":checks, "synthetic_output":corrected.tolist()})
    result["status"] = "complete"
    save_json(output/"report.json",result)


def verify_native(output, sources):
    """Qualify direct native characterization and fresh analysis on retained cases."""
    cases = []
    for path in sources:
        report = json.loads(path.read_text())
        if report["schema"] != "dfee.camera-color-reference.v1":
            raise ValueError("Unknown camera qualification report")
        cases.extend(case for case in report["cases"] if "contract_checks" in case)
    if not cases or len({c["case"] for c in cases}) != len(cases):
        raise ValueError("Need uniquely named completed camera cases")
    output = research_storage.validate_output(REPO,output)
    output.mkdir()
    result = {"schema":"dfee.native-camera-color-review.v1","status":"running","cases":[],
        "native_sha256":digest(raw.EXE),"app_changed":False,"film_applied":False,
        "sources":[{"file":str(p),"sha256":digest(p)} for p in sources]}
    started = time.perf_counter()
    try:
        for case in cases:
            LOG.info("%s: direct native inverse route and newly computed analysis",case["case"])
            source = Path(case["source"])
            if digest(source) != case["source_sha256"]:
                raise ValueError("Qualification RAW identity changed")
            root = output/case["case"]
            _, trace = raw.run_case(source,root,"on",bounded=True,clip_policy="auto",reports_only=True,
                camera_color="inverse-color-matrix")
            native = json.loads((root/"report.json").read_text())
            actual = baseline.matrix3(native["scene_context"]["camera_to_working_matrix"])
            _,expected = baseline.inverse_camera_characterization(case["technical_context"])
            error = float(np.max(np.abs(actual-expected)))
            scene,analysis = native["scene_input"],native["film_analysis"]
            if error > 2e-12 or scene["pixel_revision"] != analysis["pixel_revision"]:
                raise ValueError("Direct native matrix or fresh analysis mismatch")
            if analysis["full_frame_statistics"] != scene["statistics"]:
                raise ValueError("Fresh analysis statistics do not match the corrected scene")
            if native["scene_context"]["profile"] != case["technical_context"]["profile"]:
                raise ValueError("Camera profile changed between reference and native integration")
            if native["scene_context"]["decoded_camera_inverse_max_abs_error"] > 1e-5:
                raise ValueError("Native full-frame pixel/matrix round-trip audit failed")
            result["cases"].append({"case":case["case"],"matrix_max_abs_error":error,
                "pixel_revision":scene["pixel_revision"],"analysis_pixel_revision":analysis["pixel_revision"],
                "camera_color":native["scene_context"]["camera_color"],"statistics":scene["statistics"],
                "analysis_full_frame_statistics_match":analysis["full_frame_statistics"] == scene["statistics"],
                "full_frame_inverse_max_abs_error":native["scene_context"]["decoded_camera_inverse_max_abs_error"],
                "seconds":trace["seconds"]})
            save_json(output/"report.json",result)
        if digest(raw.EXE) != result["native_sha256"]:
            raise ValueError("Native producer changed during verification")
        result["status"] = "complete"
    except Exception as error:
        result.update(status="failed",error_type=type(error).__name__,error=str(error))
        raise
    finally:
        result["seconds"] = time.perf_counter()-started
        save_json(output/"report.json",result)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cases", nargs="+", choices=CASES, default=list(CASES))
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument("--replay", nargs="+", type=Path, help="Replay retained reports instead of decoding RAWs")
    modes.add_argument("--native-reports", nargs="+", type=Path, help="Verify native integration against retained camera reports")
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    if args.native_reports:
        verify_native(args.output,args.native_reports)
    elif args.replay:
        replay_contracts(args.output,args.replay)
    else:
        evaluate(args.output, args.cases)
