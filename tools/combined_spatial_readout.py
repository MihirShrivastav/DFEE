"""Compose qualified readout grain with existing viewed scene/spatial variants."""

import json
from pathlib import Path
import subprocess

import cv2
import numpy as np

from tools import raw_baseline_reference as baseline
from tools import readout_grain_reference as grain
from tools.clipped_highlight_reference import digest, load_crop, panel
from tools.film_character_reference import write_png
from tools.halation_reference import save_json
from tools.tone_readout_reference import prune_proxies


def validate_readouts(readouts, scene, crop):
    if set(readouts) != {"overview", "crop0"} or len(crop) != 4:
        raise ValueError("Expected full overview and one native crop")
    w,h = scene["pixels"]["width"],scene["pixels"]["height"]
    if (any(type(n) is not int for n in (w,h,*crop)) or min(w,h,crop[2],crop[3]) <= 0
            or min(crop[:2]) < 0 or crop[0]+crop[2] > w or crop[1]+crop[3] > h):
        raise ValueError("Invalid combined readout geometry")
    grain.source_id(scene["source_identity"])
    for name,arms in readouts.items():
        if set(arms) != {"off", "both"}:
            raise ValueError("Expected baseline and spatial readouts")
        a,b = baseline.rgb_array(arms["off"]),baseline.rgb_array(arms["both"])
        if a.shape != b.shape or a.shape[0] > h or a.shape[1] > w:
            raise ValueError("Mismatched readout geometry")
        if name == "overview" and abs(a.shape[1]*h-a.shape[0]*w) > max(w,h):
            raise ValueError("Overview must represent the complete frame aspect")
        if name == "crop0" and a.shape[:2] != (crop[3],crop[2]):
            raise ValueError("Grain crop must be native scale, not a resized crop")
        for image in (a,b):
            grain.display_boundary(image)


def render(root, readouts, scene, crop, config):
    """No scene/view changes; same native material field identity for both inputs."""
    validate_readouts(readouts,scene,crop)
    before = {(name,arm):baseline.array_sha256(image)
        for name,arms in readouts.items() for arm,image in arms.items()}
    inputs = root/"grain-inputs"
    inputs.mkdir()
    bounded, boundaries, jobs = {}, {}, []
    for name,arms in readouts.items():
        for arm,image in arms.items():
            key = name+"-"+arm
            normalized,boundaries[key] = grain.display_boundary(image)
            bounded[key] = grain.decode_srgb(normalized)
            path = inputs/(key+".pfm")
            if not cv2.imwrite(str(path),bounded[key][:,:,::-1]):
                raise RuntimeError("Cannot write combined grain input")
            job = {"id":key,"input":str(path.resolve()),
                "sampling":"whole-frame-area" if name == "overview" else "native-crop",
                "origin_xy":[0,0] if name == "overview" else crop[:2],**config["controls"]}
            jobs.append(job)
            if arm == "off":
                jobs.append({**job,"id":name+"-disabled","strength":0})
    request = {"schema":"dfee.readout-grain-request.v1",
        "full_wh":[scene["pixels"]["width"],scene["pixels"]["height"]],
        "source_id":grain.source_id(scene["source_identity"]),"seed":config["seed"],"jobs":jobs}
    save_json(root/"grain-request.json",request)
    output = root/"grain"
    worker = subprocess.run([str(grain.EXE),str(root/"grain-request.json"),str(output)],
        capture_output=True,text=True)
    if worker.returncode:
        raise RuntimeError("Combined grain worker failed: "+worker.stderr.strip())
    native = json.loads((output/"report.json").read_text())
    actual = {j["id"]:j for j in native["jobs"]}
    if (native.get("status") != "complete" or not native["grain_field_enabled"]
            or not native["grain_structure_enabled"] or native["source_id"] != request["source_id"]
            or native["seed"] != request["seed"] or native["full_wh"] != request["full_wh"]
            or len(actual) != len(jobs) or set(actual) != {j["id"] for j in jobs}):
        raise ValueError("Unexpected combined grain identity/jobs")
    for job in jobs:
        record = actual[job["id"]]
        if any(record[k] != job[k] for k in ("sampling","origin_xy")):
            raise ValueError("Combined grain sampling changed")
        for key in config["controls"]:
            if isinstance(job[key],str):
                valid = record[key] == job[key]
            else:
                valid = np.isclose(record[key],job[key],atol=1e-7,rtol=0)
            if not valid:
                raise ValueError("Combined grain controls changed: "+key)
    rendered = {key:grain.bounded_rgb(load_crop(output,key+".pfm")) for key in actual}
    for name in readouts:
        if (not actual[name+"-disabled"]["exact_identity"]
                or not np.array_equal(rendered[name+"-disabled"],bounded[name+"-off"])):
            raise ValueError("Disabled grain did not preserve its native input exactly")
    report = {"schema":"dfee.combined-spatial-readout.v1","native_request":request,
        "helper_sha256":digest(Path(__file__)),
        "pruned_inputs":prune_proxies(inputs),"pruned_grain":prune_proxies(output),
        "display_boundary":boundaries,"outputs":[]}
    for name,arms in readouts.items():
        grained = {}
        for arm in ("off","both"):
            grained[arm] = grain.encode_srgb(rendered[name+"-"+arm])
        images = (("off",arms["off"]),("grain",grained["off"]),
            ("spatial",arms["both"]),("combined",grained["both"]))
        panels = []
        for arm,image in images:
            panels.append(panel(image,arm))
            report["outputs"].append({"region":name,"arm":arm,"encoded_sha256":baseline.array_sha256(image),
                "encoded_rms_from_off":float(np.sqrt(np.mean((image-arms["off"]).astype(float)**2)))})
        write_png(root/(name+"-combined.png"),np.concatenate([
            np.concatenate(panels[:2],axis=1),np.concatenate(panels[2:],axis=1)]))
    if any(baseline.array_sha256(readouts[name][arm]) != saved_hash for (name,arm),saved_hash in before.items()):
        raise ValueError("Combined readout mutated original encoded buffers")
    return report
