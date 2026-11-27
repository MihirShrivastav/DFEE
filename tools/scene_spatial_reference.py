"""Independent spatial reference and guarded offline frozen-look photo review."""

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
from tools import float_raw_reference as raw
from tools import raw_baseline_reference as baseline
from tools import finished_tone_reference as tone
from tools import research_storage
from tools.clipped_highlight_reference import digest, load_crop, panel
from tools.film_character_reference import verify_character, write_png
from tools.halation_reference import scatter, save_json, frame_dimensions
from tools.portra_character_reference import CASES, REVIEW_EV
from tools.tone_readout_reference import prune_proxies

LOG = logging.getLogger("scene-spatial-reference")
EXE = raw.EXE.parent / "dfee_scene_spatial_tests.exe"
FROZEN_QUALIFICATION = REPO / "test-outputs/finished-tone-native-20261127/verification/report.json"
ARMS = ("off", "bloom", "halation", "both")
WEIGHTS = np.array([.288, .7119, .0001])


def controls(arm, frame=(36., 24.)):
    if arm not in ARMS:
        raise ValueError("Unknown spatial arm")
    return dict(bloom_fraction=.04 if arm in ("bloom", "both") else 0.,
        bloom_sigma_mm=.25, halation_gain=.012 if arm in ("halation", "both") else 0.,
        halation_sigma_mm=.10, return_color=[1., .08, .015], frame_mm=list(frame))


def reference(source, p, ev=0.):
    """Float64 reference; no RGB clipping, source identity or display processing."""
    source = np.asarray(source, dtype=np.float64)
    if (source.ndim != 3 or source.shape[2] != 3 or not source.size
            or not np.isfinite(source).all() or not np.isfinite(ev) or abs(ev) > 16):
        raise ValueError("Expected finite scene RGB/exposure")
    if set(p) != set(controls("off")):
        raise ValueError("Expected explicit spatial contract")
    for name in ("bloom_fraction", "halation_gain"):
        if isinstance(p[name], bool) or not np.isfinite(p[name]) or not 0 <= p[name] <= 1:
            raise ValueError("Invalid spatial gain")
    for name in ("bloom_sigma_mm", "halation_sigma_mm"):
        if isinstance(p[name], bool) or not np.isfinite(p[name]) or not 1e-6 <= p[name] <= 10:
            raise ValueError("Invalid spatial radius")
    frame = np.asarray(p["frame_mm"], float)
    color = np.asarray(p["return_color"], float)
    if (frame.shape != (2,) or not np.isfinite(frame).all() or (frame < 1e-6).any()
            or (frame > 1000).any() or color.shape != (3,) or not np.isfinite(color).all()
            or (color < 0).any() or (color > 100).any() or color @ WEIGHTS <= 0):
        raise ValueError("Invalid spatial geometry/color")
    result = source * 2.**ev
    for gain,radius in ((p["bloom_fraction"],p["bloom_sigma_mm"]),(p["halation_gain"],p["halation_sigma_mm"])):
        sigma = radius*np.array([source.shape[1],source.shape[0]])/frame
        if gain and ((sigma < 1.25).any() or (sigma > 4096).any()):
            raise ValueError("Scattering under-resolved or exceeds kernel resource bound")
    if p["bloom_fraction"]:
        result = (1-p["bloom_fraction"])*result + p["bloom_fraction"]*scatter(result,p["bloom_sigma_mm"],frame)
    if p["halation_gain"]:
        returned = scatter(np.maximum(result @ WEIGHTS,0),p["halation_sigma_mm"],frame)
        result = result + p["halation_gain"]*returned[...,None]*color/(color @ WEIGHTS)
    if not np.isfinite(result).all():
        raise ValueError("Nonfinite spatial output")
    return result


def qualify(output):
    worker = subprocess.run([str(EXE)],capture_output=True,text=True,check=True)
    spatial = json.loads(worker.stdout)
    impulse = np.zeros((256,256,3),np.float32)
    impulse[128,128] = [4,2,1]
    p = controls("both",(36,36))
    p.update(bloom_fraction=.1,halation_gain=.04,bloom_sigma_mm=.5,halation_sigma_mm=.5)
    expected = reference(impulse,p)[128,110:147,0]
    error = float(np.max(np.abs(expected-spatial["impulse_red_row"])))
    if not spatial["passed"] or error > 2e-6:
        raise ValueError("Native spatial/reference mismatch")
    # Requalify the rebuilt worker, without overwriting the accepted old evidence.
    subprocess.run([str(raw.EXE),"--self-test",str(output/"native-controls")],
        capture_output=True,text=True,check=True)
    native = json.loads((output/"native-controls/report.json").read_text())
    target = json.loads(tone.TARGET.read_text())
    tone.validate_target(target)
    candidate = native["finished_tone_controls"]["finished-tone01"]
    verified = tone.verify_native_candidate(candidate,native["curve01_controls"]["curve01-standard"],target)
    frozen = json.loads(FROZEN_QUALIFICATION.read_text())
    if (frozen.get("schema") != "dfee.finished-tone-reference.v1" or frozen.get("status") != "complete"
            or frozen["target_sha256"] != digest(tone.TARGET)
            or frozen["native_controls_sha256"] != digest(Path(frozen["native_controls"]))
            or frozen["proposal_native_verification"].get("passed") is not True
            or frozen["proposal_native_verification"]["profile"] != candidate["profile"]):
        raise ValueError("Rebuilt worker changed the previously accepted tone/color profile")
    native_path = output/"native-controls/report.json"
    # The producer's full synthetic atlas is regenerable; retain this milestone's
    # independently verified tone contract instead of another seven-megabyte copy.
    original_hash = digest(native_path)
    save_json(native_path,{"schema":"dfee.scene-spatial-controls.v1","status":"complete",
        "native_sha256":digest(raw.EXE),"pruned_full_atlas_sha256":original_hash,
        "tone_verification":verified,"spatial":spatial,"independent_max_error":error,
        "frozen_qualification_sha256":digest(FROZEN_QUALIFICATION)})
    return candidate["profile"], {"spatial":spatial,"independent_max_error":error,"tone":verified,
        "frozen_qualification_sha256":digest(FROZEN_QUALIFICATION),"accepted_profile_unchanged":True}


def run(output,cases,overview_edge=448,crop_edge=160,wide_crop=False,with_grain=False):
    if not cases or len(set(cases)) != len(cases) or any(c not in CASES for c in cases):
        raise ValueError("Select unique known RAW cases")
    if (type(overview_edge) is not int or not 128 <= overview_edge <= 768
            or type(crop_edge) is not int or not 128 <= crop_edge <= 384
            or type(wide_crop) is not bool or type(with_grain) is not bool):
        raise ValueError("Invalid bounded comparison dimensions")
    output = research_storage.validate_output(REPO,output)
    output.mkdir()
    started = time.perf_counter()
    profile, checks = qualify(output)
    view = baseline.AcesView()
    native_arms = ("off","both") if with_grain else ARMS
    grain_config, grain_hash = None, None
    if with_grain:
        from tools import readout_grain_reference as grain
        grain_config = grain.settings()
        grain_hash = digest(grain.EXE)
        grain_checks = json.loads(subprocess.run([str(grain.EXE),"--self-test"],
            capture_output=True,text=True,check=True).stdout)
        if grain_checks.get("passed") is not True:
            raise ValueError("Grain worker self-test failed")
    report = {"schema":"dfee.scene-spatial-photo.v1","status":"running", "cases":[],
        "native_sha256":digest(raw.EXE),"runner_sha256":digest(Path(__file__)),
        "target_sha256":digest(tone.TARGET),"profile":profile,"view":view.provenance,
        "qualification":checks,"app_changed":False,"grain_enabled":with_grain,
        "grain_config":grain_config,"grain_native_sha256":grain_hash,
        "visual_review":"pending","controls_authored_not_stock_calibration":True}
    save_json(output/"report.json",report)
    try:
        for case in cases:
            LOG.info("%s: full-frame transport, %s review",case,"combined grain/spatial" if with_grain else "spatial")
            root = output/case
            root.mkdir()
            previous_path = REPO/"test-outputs"/("portra-native-night-20261127" if case == "night"
                else "portra-native-camera-20261127")/case/"technical/report.json"
            previous = json.loads(previous_path.read_text())
            w,h = previous["scene_input"]["pixels"]["width"],previous["scene_input"]["pixels"]["height"]
            box = previous["regions"][0]
            extent = min(box[2],box[3],384) if wide_crop else crop_edge
            region = [box[0]+(box[2]-extent)//2,box[1]+(box[3]-extent)//2,extent,extent]
            frame = frame_dimensions(w,h)
            technical = root/"technical"
            _,transport = raw.run_case(Path("E:/new_raws")/CASES[case],technical,"on",regions=[region],
                bounded=True,clip_policy="auto",camera_color="inverse-color-matrix",technical_long_edge=overview_edge,
                character={"long_edge":overview_edge,"crop_edge":crop_edge,"trace_samples":True,"variants":[
                    {"id":arm,"recipe":"finished-tone01","film_ev":REVIEW_EV[case],
                        "spatial":controls(arm,frame)} for arm in native_arms]})
            native = json.loads((technical/"report.json").read_text())
            original = native["scene_input"]
            if (original["statistics"] != previous["scene_input"]["statistics"]
                    or original["source_identity"] != previous["scene_input"]["source_identity"]):
                raise ValueError("Frozen technical source changed")
            entry = {"id":case,"seconds":transport["seconds"],"input_ev":REVIEW_EV[case],
                "source_identity":original["source_identity"],"crop_xywh":region,"outputs":[]}
            readouts = {}
            for region_name in ("overview","crop0"):
                panels = []
                records = {r["variant"]:r for r in native["character"] if r["region"] == region_name}
                if set(records) != set(native_arms):
                    raise ValueError("Missing spatial comparison arm")
                off = None
                for arm in native_arms:
                    record = records[arm]
                    scene = record["spatial_scene"]
                    expected_roi = [0,0,w,h] if region_name == "overview" else region
                    if record["geometry"]["crop_xywh"] != expected_roi:
                        raise ValueError("Spatial render does not match declared full frame/crop")
                    if record["profile"] != profile or record["requested_film_ev"] != REVIEW_EV[case]:
                        raise ValueError("Frozen character/exposure changed")
                    if arm == "off":
                        if scene != {**original,"optional_analysis_attached":False}:
                            raise ValueError("Off must retain original scene")
                        if record["film_ev"] != REVIEW_EV[case] or scene["spatial_processing"] is not None:
                            raise ValueError("Off exposure path changed")
                    else:
                        spatial = scene["spatial_processing"]
                        if (record["film_ev"] != 0 or spatial["exposure_ev_applied_before_spatial"] != REVIEW_EV[case]
                                or scene["pixel_revision"] == original["pixel_revision"]
                                or record["spatial_analysis"]["pixel_revision"] != scene["pixel_revision"]
                                or scene["highlights"] != original["highlights"]):
                            raise ValueError("Spatial exposure/analysis/capture binding failed")
                    material = load_crop(technical,record["filename"])
                    verify_character(record,scene,material)
                    before = baseline.array_sha256(material)
                    shown = view.render(material)
                    if baseline.array_sha256(material) != before:
                        raise ValueError("Viewing mutated spatial material")
                    if arm == "off":
                        off = shown
                    panels.append(panel(shown,arm))
                    if with_grain:
                        readouts.setdefault(region_name,{})[arm] = shown
                    entry["outputs"].append({"region":region_name,"arm":arm,"material_sha256":before,
                        "display_rms_delta":float(np.sqrt(np.mean((shown-off).astype(float)**2))),
                        "display_mean_delta":(shown-off).mean(axis=(0,1)).tolist(),
                        "spatial":scene["spatial_processing"]})
                if not with_grain:
                    comparison = np.concatenate([np.concatenate(panels[:2],axis=1),np.concatenate(panels[2:],axis=1)])
                    write_png(root/(region_name+".png"),comparison)
            entry["pruned_proxies"] = prune_proxies(technical)
            if with_grain:
                from tools.combined_spatial_readout import render
                LOG.info("%s: scene PFMs pruned; same-identity grain readout",case)
                entry["combined"] = render(root,readouts,original,region,grain_config)
            save_json(root/"report.json",entry)
            report["cases"].append(entry)
            save_json(output/"report.json",report)
        if digest(raw.EXE) != report["native_sha256"]:
            raise ValueError("Worker changed during evaluation")
        if with_grain and (digest(grain.EXE) != grain_hash or grain.settings() != grain_config):
            raise ValueError("Grain producer/controls changed during evaluation")
        report["status"] = "complete"
    except Exception as error:
        report.update(status="failed",failure={"type":type(error).__name__,"message":str(error)})
        raise
    finally:
        report["seconds"] = time.perf_counter()-started
        save_json(output/"report.json",report)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--cases",nargs="+",choices=tuple(CASES),default=["night","portrait","reflective","flower"])
    parser.add_argument("--overview-edge",type=int,default=448)
    parser.add_argument("--crop-edge",type=int,default=160)
    parser.add_argument("--wide-crop",action="store_true",help="Use original review extent; set crop edge 384 for native sampling")
    parser.add_argument("--with-grain",action="store_true",help="Review off / grain / spatial / combined; native crop required")
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO,format="%(asctime)s %(levelname)s %(message)s")
    run(args.output,args.cases,args.overview_edge,args.crop_edge,args.wide_crop,args.with_grain)
