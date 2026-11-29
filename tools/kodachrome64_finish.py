"""K64 finishing assembly and bounded review, reusing existing optical/grain engines."""

import argparse
import copy
import json
import logging
from pathlib import Path
import subprocess
import sys

import cv2
import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0,str(REPO))
from tools import readout_grain_reference as grain
from tools import render_raw as render
from tools import kodachrome64_shoulder_reference as helpers
from tools import research_storage
from tools.halation_reference import save_json

LOG = logging.getLogger("k64-finish")


def settings():
    return copy.deepcopy(render.stock_contract("k64")["finish"])


def grain_pipe(image,scene,config,origin=None,strength=None):
    grain.bounded_rgb(image)
    if image.dtype!=np.float32:
        raise ValueError("Grain pipe requires float32 linear display RGB")
    request = {"schema":"dfee.grain-pipe.v1","render_wh":[image.shape[1],image.shape[0]],
        "full_wh":[scene["pixels"]["width"],scene["pixels"]["height"]],
        "source_id":grain.source_id(scene["source_identity"]),"seed":config["seed"],
        "sampling":"native-crop" if origin is not None else "whole-frame-area","origin_xy":origin or [0,0],
        "controls":{**config["grain"],"strength":config["grain"]["strength"] if strength is None else strength}}
    process = subprocess.run([str(grain.EXE),"--pipe"],input=json.dumps(request).encode()+b"\n"+
        image.astype("<f4",copy=False).tobytes(),capture_output=True)
    if process.returncode:
        raise RuntimeError("Grain pipe failed: "+process.stderr.decode())
    header,_,payload = process.stdout.partition(b"\n")
    response = json.loads(header)
    if (any(response.get(k)!=v for k,v in request.items()) or len(payload)!=image.nbytes
            or not response.get("grain_field_enabled") or not response.get("grain_structure_enabled")):
        raise ValueError("Grain pipe changed controls, identity, geometry or payload extent")
    result = np.frombuffer(payload,dtype="<f4").reshape(image.shape).copy()
    grain.bounded_rgb(result)
    if request["controls"]["strength"]==0 and (not response["exact_identity"] or not np.array_equal(result,image)):
        raise ValueError("Grain pipe off must be exact")
    return result,response


def spatial(header,config):
    w,h = header["width"],header["height"]
    if header["output_flip"] in (5,6):
        w,h = h,w
    return {**config["spatial"],"frame_mm":[36*w/max(w,h),36*h/max(w,h)]}


def readout(encoded,scene,work,config,origin=None):
    """Existing fixed source-identity grain, after viewing; never sharpen added grain."""
    bounded,boundary = grain.display_boundary(encoded)
    linear = grain.decode_srgb(bounded)
    work.mkdir()
    w,h = scene["pixels"]["width"],scene["pixels"]["height"]
    if origin is None and abs(linear.shape[1]*h-linear.shape[0]*w)>max(w,h):
        raise ValueError("Overview grain requires complete frame aspect")
    off,off_report = grain_pipe(linear,scene,config,origin,strength=0)
    on,on_report = grain_pipe(linear,scene,config,origin)
    evidence = {"worker_sha256":helpers.digest(grain.EXE),"boundary":boundary,
        "native":{"off":off_report,"on":on_report},"transport":"binary-pipe-no-float-files"}
    save_json(work/"report.json",evidence)
    return (encoded.copy() if config["grain"]["strength"]==0 else grain.encode_srgb(on)),evidence


def verify_spatial(entry,original,ev,controls):
    scene = entry["spatial_scene"]
    ledger = scene["spatial_processing"]
    if (entry["requested_film_ev"]!=ev or entry["film_ev"]!=0
            or ledger["controls"]!=controls
            or ledger["exposure_ev_applied_before_spatial"]!=ev
            or scene["pixel_revision"]==original["pixel_revision"]
            or entry["spatial_analysis"]["pixel_revision"]!=scene["pixel_revision"]
            or scene["source_identity"]!=original["source_identity"] or scene["highlights"]!=original["highlights"]):
        raise ValueError("Spatial processing lost exposure/source/analysis ownership")
    return scene


def review(output):
    output = research_storage.validate_output(REPO,output)
    config = settings()
    view = grain.baseline.AcesView()
    output.mkdir()
    report = {"schema":"dfee.k64-finish-review.v1","status":"running","settings":config,
        "cases":[],"app_changed":False,"stock_profile_unchanged":True}
    cases = {"portrait":("free raws from www.signatureedits.com - tag @signatureeditsco DAO_5332.nef",1,[2000,1380,256,256]),
        "flower":("9503186366.rw2",2,[2500,1650,256,256]),
        "night":("4592278954.raf",1,[3330,260,256,256])}
    try:
        for name,(filename,ev,roi) in cases.items():
            LOG.info("Review %s: frozen K64, input %+g EV",name,ev)
            controls = {}
            def request(header):
                controls.update(spatial(header,config))
                return {"long_edge":512,"crop_edge":256,"trace_samples":True,"trace_crop_samples":True,
                    "variants":[{"id":"base","recipe":"kodachrome64-character02","film_ev":ev},
                        {"id":"finish","recipe":"kodachrome64-character02","film_ev":ev,"spatial":controls}]}
            technical = output/name
            grain.raw.run_case(Path("E:/new_raws")/filename,technical,"on",regions=[roi],bounded=True,
                clip_policy="auto",camera_color="inverse-color-matrix",technical_long_edge=32,character=request)
            native = json.loads((technical/"report.json").read_text())
            original = native["scene_input"]
            images = {}
            for entry in native["character"]:
                active = entry["variant"]=="finish"
                scene = verify_spatial(entry,original,ev,controls) if active else original
                contract = render.stock_contract("k64")
                if render.profile_hash(entry["profile"])!=contract["profile_sha256"]:
                    raise ValueError("K64 tone/palette changed")
                material = helpers.load_crop(technical,entry["filename"])
                helpers.verify_character(entry,scene,material)
                images[entry["region"],entry["variant"]] = view.render(material)
            pruned = helpers.prune_proxies(technical)
            archived = helpers.archive_report(technical)
            checks = []
            for region in ("overview","crop0"):
                base,spatial_image = images[region,"base"],images[region,"finish"]
                finished,evidence = readout(spatial_image,original,output/(name+"-"+region),config,
                    roi[:2] if region=="crop0" else None)
                from tools import readout_acutance_reference as acutance
                sharp,_ = acutance.apply_readout(spatial_image,[acutance.Controls()])
                sharp_grain,sharp_evidence = readout(sharp[0],original,output/(name+"-"+region+"-sharp"),config,
                    roi[:2] if region=="crop0" else None)
                helpers.write_png(output/f"{name}-{region}.png",np.concatenate([
                    helpers.panel(base,"Base"),helpers.panel(finished,"Fine finish"),
                    helpers.panel(sharp_grain,"Finish + detail")],axis=1))
                checks.append({"region":region,"grain":evidence,"detail_grain":sharp_evidence,
                    "encoded_rms_from_base":float(np.sqrt(np.mean((finished-base)**2)))})
                if region=="overview":
                    size = (base.shape[1]//2,base.shape[0]//2)
                    smaller = grain.encode_srgb(cv2.resize(grain.decode_srgb(grain.display_boundary(spatial_image)[0]),size,
                        interpolation=cv2.INTER_AREA))
                    small_finished,small_evidence = readout(smaller,original,output/(name+"-small"),config)
                    delta = grain.decode_srgb(small_finished)-grain.decode_srgb(smaller)
                    large_delta = grain.decode_srgb(finished)-grain.decode_srgb(grain.display_boundary(spatial_image)[0])
                    projected = cv2.resize(large_delta,size,interpolation=cv2.INTER_AREA)
                    checks[-1]["sampling"] = {"scope":"grain-only comparison on a shared viewed baseline, not full RAW parity",
                        "rms_delta_difference":float(np.sqrt(np.mean((delta-projected)**2))),"grain":small_evidence}
            report["cases"].append({"case":name,"spatial":controls,"checks":checks,"pruned":pruned,"archive":archived})
            save_json(output/"report.json",report)
        report["status"] = "complete"
    except Exception as error:
        report.update(status="failed",error=str(error))
        raise
    finally:
        save_json(output/"report.json",report)


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",required=True,type=Path)
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO,format="%(asctime)s %(levelname)s %(message)s")
    review(args.output)
