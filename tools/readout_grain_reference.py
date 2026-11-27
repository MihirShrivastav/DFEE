"""Frozen scene-look -> ACES -> explicitly authored native readout texture."""

import argparse
import json
import logging
from pathlib import Path
import subprocess
import sys
import time

import cv2
import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0,str(REPO))
from tools import finished_look_reference as look
from tools import float_raw_reference as raw
from tools import raw_baseline_reference as baseline
from tools import research_storage
from tools.clipped_highlight_reference import digest, load_crop, panel
from tools.film_character_reference import verify_character, write_png
from tools.halation_reference import save_json
from tools.portra_character_reference import CASES, REVIEW_EV
from tools.tone_readout_reference import prune_proxies

LOG = logging.getLogger("readout-grain-reference")
EXE = raw.EXE.parent / "dfee_readout_grain_reference.exe"
CONFIG = REPO / "docs/scene-to-film/readout-grain-v1.proposed.json"
QUALIFICATION = REPO / "test-outputs/finished-tone-native-20261127/verification/report.json"
ARMS = (("off","Off"), ("normal","Default"), ("strong","Strength 2"), ("maximum","All max"))


def bounded_rgb(values):
    image = baseline.rgb_array(values)
    if image.min() < 0 or image.max() > 1:
        raise ValueError("Readout texture requires bounded display RGB, never signed/HDR scene data")
    return image


def decode_srgb(encoded):
    image = bounded_rgb(encoded)
    return np.where(image <= .04045,image/12.92,((image+.055)/1.055)**2.4).astype(np.float32)


def encode_srgb(linear):
    image = bounded_rgb(linear)
    return np.where(image <= .0031308,12.92*image,1.055*image**(1/2.4)-.055).astype(np.float32)


def display_boundary(encoded):
    image = baseline.rgb_array(encoded)
    delta = max(0.,-float(image.min()),float(image.max())-1.)
    if delta > 2e-5:
        raise ValueError("Display overshoot exceeds qualified OCIO transfer tolerance")
    # OCIO's pinned CPU sRGB transfer maps linear white to 1.0000066757.
    # Bound only this display-domain roundoff, never signed scene material.
    return np.clip(image,0,1), {"minimum":float(image.min()),"maximum":float(image.max()),
        "projected_channels":int(((image < 0)|(image > 1)).sum()),"max_delta":delta,
        "tolerance":2e-5,"scope":"post_view_readout_input_only_off_encoded_buffer_unchanged"}


def settings(path=CONFIG):
    config = json.loads(path.read_text())
    if (config.get("schema") != "dfee.readout-grain-look.v1"
            or config.get("domain") != "bounded_linear_sRGB_D65_after_ACES"
            or config.get("status") != "offline_candidate_not_app_default"
            or type(config.get("seed")) is not int or not 0 < config["seed"] <= 2**32-1):
        raise ValueError("Unknown grain readout contract/seed")
    controls = config["controls"]
    limits = {"strength": (0,2), "size": (0,2), "roughness": (0,1), "chroma_strength": (0,1),
        "target_pgi": (1,100), "clumpiness": (0,1), "micro_grit": (0,1), "layer_correlation": (0,1),
        "shadow_response": (0,1.5), "midtone_response": (0,1.5), "highlight_response": (0,.85),
        "underexposure_coarsening": (0,2), "overexposure_smoothing": (0,2)}
    if set(controls) != {*limits, "peak_zone"}:
        raise ValueError("Missing or unrecognized grain controls")
    for name,(lo,hi) in limits.items():
        value = controls[name]
        if isinstance(value,bool) or not isinstance(value,(int,float)) or not np.isfinite(value) or not lo <= value <= hi:
            raise ValueError("Nonfinite/out-of-range grain control: " + name)
    if controls["peak_zone"] not in ("lower_mid_to_mid","midtones","midtones_heavy","highlights_light"):
        raise ValueError("Unknown grain tonal envelope")
    return config


def controls_for(controls, arm):
    if arm not in dict(ARMS):
        raise ValueError("Unknown grain review arm")
    result = dict(controls)
    if arm == "off":
        result["strength"] = 0
    elif arm == "strong":
        result["strength"] = 2
    elif arm == "maximum":
        result.update(strength=2,size=2,roughness=1)
    return result


def source_id(identity):
    if (not isinstance(identity,str) or not identity.startswith("sha256:") or len(identity) != 71
            or any(c not in "0123456789abcdef" for c in identity[7:])):
        raise ValueError("Grain identity requires an explicit RAW content hash")
    return int(identity[7:23],16) or 1


def run(output, cases, native_evidence=None):
    if not cases or len(set(cases)) != len(cases) or any(c not in CASES for c in cases):
        raise ValueError("Select unique supported scene-look cases")
    native_evidence = native_evidence or {}
    if set(native_evidence)-set(cases):
        raise ValueError("Retained evidence must refer to selected cases")
    config, profile = settings(), look.qualify(QUALIFICATION)
    output = research_storage.validate_output(REPO,output)
    view = baseline.AcesView()
    checked = subprocess.run([str(EXE),"--self-test"],check=True,capture_output=True,text=True)
    checks = json.loads(checked.stdout)
    if checks.get("passed") is not True:
        raise ValueError("Native grain qualification failed")
    report = {"schema":"dfee.readout-grain-photo.v1","status":"running", "config":config,
        "config_sha256":digest(CONFIG),"native_grain_sha256":digest(EXE),"native_raw_sha256":digest(raw.EXE),
        "runner_sha256":digest(Path(__file__)),"qualified_profile":profile,"view":view.provenance,
        "native_tests":checks,"stage":"scene look -> ACES encoded -> sRGB decode -> grain -> sRGB encode",
        "grain_off":"exact encoded bypass, not a decode/encode round trip", "app_changed":False,
        "film_exposure_or_tone_changed":False,"automatic_placement":False,
        "visual_review":"pending_separate_review_record","cases":[]}
    output.mkdir()
    started = time.perf_counter()
    try:
        for case in cases:
            LOG.info("%s: frozen look, separate grain readout",case)
            root = output / case
            root.mkdir()
            prior = REPO / "test-outputs" / ("portra-native-night-20261127" if case == "night"
                else "portra-native-camera-20261127") / case / "technical/report.json"
            previous = json.loads(prior.read_text())
            box = previous["regions"][0]
            region = [box[0]+(box[2]-192)//2,box[1]+(box[3]-192)//2,192,192]
            reused = case in native_evidence
            technical = native_evidence[case] if reused else root / "technical"
            if reused:
                transport = json.loads((technical/"transport.json").read_text())
                LOG.info("%s: reusing verified native scene output, no RAW decode",case)
            else:
                _, transport = raw.run_case(Path("E:/new_raws")/CASES[case],technical,"on",
                    regions=[region],bounded=True,clip_policy="auto",camera_color="inverse-color-matrix",
                    character={"long_edge":640,"crop_edge":192,"variants":[
                        {"id":"base","recipe":"finished-tone01","film_ev":REVIEW_EV[case]}]})
            native = json.loads((technical / "report.json").read_text())
            scene = native["scene_input"]
            if (scene["statistics"] != previous["scene_input"]["statistics"]
                    or scene["source_identity"] != previous["scene_input"]["source_identity"]
                    or scene["source_identity"] != "sha256:"+digest(Path("E:/new_raws")/CASES[case])
                    or native["regions"] != [region]):
                raise ValueError("Frozen technical source changed")
            raw.verify_camera_color(native["scene_context"],"inverse-color-matrix")
            entry = {"case":case,"source_identity":scene["source_identity"],"pixel_revision":scene["pixel_revision"],
                "input_ev":REVIEW_EV[case],"decode_seconds":transport["seconds"],
                "native_evidence":str(technical),"reused_native_outputs":reused,
                "native_report_sha256":digest(technical/"report.json"),"outputs":[]}
            encoded = {}
            for record in native["character"]:
                if record["profile"] != profile or record["film_ev"] != REVIEW_EV[case] or record["variant"] != "base":
                    raise ValueError("Frozen character profile/exposure changed")
                material = load_crop(technical,record["filename"])
                verify_character(record,scene,material)
                if record["region"] == "crop0" and (record["geometry"]["crop_xywh"] != region
                        or record["geometry"]["render_wh"] != region[2:]):
                    raise ValueError("Grain native crop must be one source pixel per output pixel")
                before = baseline.array_sha256(material)
                encoded[record["region"]] = baseline.rgb_array(view.render(material))
                if baseline.array_sha256(material) != before:
                    raise ValueError("Viewing mutated signed scene material")
            if set(encoded) != {"overview","crop0"}:
                raise ValueError("Unexpected grain baseline regions")
            # Keep the immutable baselines in RAM; drop regenerable scene proxies first.
            entry["pruned_technical"] = [] if reused else prune_proxies(technical)
            inputs = root / "grain-inputs"
            inputs.mkdir()
            bounded = {}
            entry["display_boundary"] = {}
            for name,image in encoded.items():
                bounded[name],entry["display_boundary"][name] = display_boundary(image)
                linear = decode_srgb(bounded[name])
                if not cv2.imwrite(str(inputs/(name+".pfm")),linear[:,:,::-1]):
                    raise ValueError("Cannot write readout float input")
            jobs = []
            for arm,_ in ARMS:
                for name in ("overview","crop0"):
                    jobs.append({"id":name+"-"+arm,"input":str((inputs/(name+".pfm")).resolve()),
                        "sampling":"whole-frame-area" if name == "overview" else "native-crop",
                        "origin_xy":[0,0] if name == "overview" else region[:2],
                        **controls_for(config["controls"],arm)})
            request = {"schema":"dfee.readout-grain-request.v1",
                "full_wh":[scene["pixels"]["width"],scene["pixels"]["height"]],
                "source_id":source_id(scene["source_identity"]),"seed":config["seed"],"jobs":jobs}
            save_json(root/"request.json",request)
            grain_output = root/"grain"
            LOG.info("%s: shared full-frame grain identity, four readout controls",case)
            worker = subprocess.run([str(EXE),str(root/"request.json"),str(grain_output)],capture_output=True,text=True)
            if worker.returncode != 0:
                raise RuntimeError("Native grain worker failed: "+worker.stderr.strip())
            grain_report = json.loads((grain_output/"report.json").read_text())
            if (grain_report["status"] != "complete" or not grain_report["grain_field_enabled"]
                    or not grain_report["grain_structure_enabled"] or len(grain_report["jobs"]) != len(jobs)):
                raise ValueError("Incomplete or unexpected native grain producer")
            for name in ("overview","crop0"):
                base = encoded[name]
                before = baseline.array_sha256(base)
                panels = []
                for arm,label in ARMS:
                    key = name+"-"+arm
                    result = bounded_rgb(load_crop(grain_output,key+".pfm"))
                    info = next(j for j in grain_report["jobs"] if j["id"] == key)
                    if arm == "off":
                        if not info["exact_identity"] or not np.array_equal(result,decode_srgb(bounded[name])):
                            raise ValueError("Native grain off changed readout")
                        shown = base.copy()
                    else:
                        shown = encode_srgb(result)
                    delta = shown.astype(float)-base
                    panels.append(panel(shown,label))
                    entry["outputs"].append({"region":name,"arm":arm,"native_job":info,
                        "encoded_rms_delta":float(np.sqrt(np.mean(delta**2))),
                        "encoded_mean_delta":delta.mean(axis=(0,1)).tolist(),
                        "encoded_sha256":baseline.array_sha256(shown)})
                if baseline.array_sha256(base) != before:
                    raise ValueError("Readout texture mutated baseline")
                comparison = np.concatenate([np.concatenate(panels[:2],axis=1),
                    np.concatenate(panels[2:],axis=1)],axis=0)
                write_png(root/(name+".png"),comparison)
            entry["pruned_grain"] = prune_proxies(grain_output)
            entry["pruned_inputs"] = prune_proxies(inputs)
            save_json(root/"report.json",entry)
            report["cases"].append(entry)
            save_json(output/"report.json",report)
        if (digest(EXE) != report["native_grain_sha256"] or digest(raw.EXE) != report["native_raw_sha256"]
                or digest(CONFIG) != report["config_sha256"]):
            raise ValueError("Grain producer, scene producer or controls changed during review")
        report["status"] = "complete"
    except Exception as error:
        report.update(status="failed",failure={"type":type(error).__name__,"message":str(error)})
        LOG.exception("Readout-grain review failed")
        raise
    finally:
        report["seconds"] = time.perf_counter()-started
        save_json(output/"report.json",report)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--cases",nargs="+",choices=tuple(CASES),default=["flower","portrait","night"])
    parser.add_argument("--native-evidence",action="append",default=[],metavar="CASE=PATH")
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO,format="%(asctime)s %(levelname)s %(message)s")
    evidence = {}
    for item in args.native_evidence:
        case,separator,path = item.partition("=")
        if not separator or case in evidence or not path:
            parser.error("Use unique CASE=PATH retained native evidence")
        evidence[case] = Path(path)
    run(args.output,args.cases,evidence)
