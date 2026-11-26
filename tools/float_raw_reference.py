"""Integrated offline float CFA -> opposed OFF/ON -> RCD -> technical DCP -> ACES.

Run with tools/research_storage.py; full mosaics and RGB travel over IPC only.
Unsupported geometry is reported, never silently padded or cropped.
"""

import argparse
import hashlib
import json
import logging
from pathlib import Path
import shutil
import subprocess
import sys
import time

import cv2
import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import float_demosaic_reference as demosaic
from tools import opposed_reference as opposed
from tools import raw_baseline_reference as baseline
from tools import research_storage
from tools import xtrans_reference as xtrans
from tools.clipped_highlight_reference import digest, load_crop, panel
from tools.halation_reference import save_json

LOG = logging.getLogger("float-raw-reference")
EXE = opposed.BUILD / "Release/dfee_float_raw_reference.exe"
PROTOCOL = "dfee.float-raw-ipc.v1"
CORPUS = {
    "nikon": "5648671659.nef",
    "sony": "credit @ryanbreitkreutz _DSC0027.ARW",
    "panasonic": "7188822121.rw2",
    "reflective": baseline.CORPUS["reflective"][0],
    "lighthouse": baseline.CORPUS["lighthouse"][0],
    "night": baseline.CORPUS["night"][0],
    "portrait": baseline.CORPUS["portrait"][0],
}


class UnsupportedCase(ValueError):
    pass


def phase_from_header(header):
    tile = header.get("cfa_tile_rgb")
    for phase, expected in demosaic.PHASES.items():
        if tile == expected:
            return phase
    if isinstance(tile,list) and len(tile)==6:
        try:
            return xtrans.encode_tile(tile)
        except ValueError as error:
            raise UnsupportedCase(str(error)) from error
    raise UnsupportedCase("Unsupported CFA tile; no Bayer fallback for unqualified layouts")


def mask_geometry(shape, bounded=False):
    if (len(shape) != 2 or any(type(n) is not int or not 36 <= n <= 16384 for n in shape)
            or shape[0]*shape[1] > 64000000):
        raise ValueError("Invalid full-frame mask extent")
    height, width = shape
    mw, mh = width // 3, height // 3
    capacity = ((mw + 3) // 4 * 4) * ((mh + 3) // 4 * 4)
    last = (height - 1) // 3 * mw + (width - 1) // 3
    if bounded:
        return {"coarse_width":mw,"coarse_height":mh,"plane_capacity":capacity,
                "last_lookup_index":(mh-1)*mw+mw-1,"partial_bottom_rows":height%3,
                "partial_right_columns":width%3,"lookup":"upstream bounded lookup backport",
                "bounds_commit":xtrans.BOUNDS_COMMIT,
                "last_full_coarse_row_and_column":"excluded by unchanged pinned mask builder"}
    if width % 3 or last >= capacity:
        raise UnsupportedCase("Upstream coarse-mask geometry aliases rows or crosses a plane; no padding/cropping/index patch")
    return {"coarse_width": mw, "coarse_height": mh, "plane_capacity": capacity,
            "last_lookup_index": last, "partial_bottom_rows": height % 3,
            "partial_bottom_mask": "zero-initialized padding, excluded from chroma estimation",
            "upstream_last_complete_coarse_row_and_column": "not marked by upstream mask builder"}


def tile_channels(shape, phase):
    h, w = shape
    if phase.startswith("XT"):
        tile=np.array(list(phase[2:]),dtype=np.uint8).reshape(6,6)
        return xtrans.channels(shape,tile)
    return np.tile(np.asarray(demosaic.PHASES[phase], np.uint8), ((h+1)//2, (w+1)//2))[:h, :w]


def repair(balanced, gains, phase, bounded=False, threshold=1.0):
    if not np.isfinite(threshold) or not 0<threshold<=1:
        raise ValueError("Invalid explicit clipping threshold")
    if phase.startswith("XT") and not bounded:
        raise UnsupportedCase("X-Trans repair requires the explicit upstream bounds-backport worker")
    geometry = mask_geometry(balanced.shape,bounded)
    h, w = balanced.shape
    command = [str(xtrans.BOUNDS_EXE if bounded else opposed.EXE), str(w), str(h), str(float(threshold)),
               *map(str, gains.tolist()), "full-frame-v1", phase]
    result = subprocess.run(command, input=balanced.tobytes(), capture_output=True, check=True)
    if len(result.stdout) != balanced.nbytes:
        raise ValueError("Opposed output length mismatch")
    estimate = np.frombuffer(result.stdout, dtype="<f4").reshape(h, w)
    if not np.isfinite(estimate).all() or (estimate < 0).any():
        raise ValueError("Invalid opposed estimate")
    channels = tile_channels(balanced.shape, phase)
    valid = balanced < np.float32(threshold)*gains[channels]
    if not np.array_equal(estimate[valid].view("<u4"), balanced[valid].view("<u4")):
        raise ValueError("Repair altered a below-ceiling CFA observation")
    return estimate, {"threshold": float(threshold), "threshold_basis": "explicit relative ceiling; see clipping_policy evidence",
        "below_ceiling_changed_sites": 0, "changed_sites": int(np.count_nonzero(estimate != balanced)),
        "estimated_not_measured": True, "global_chroma_log": result.stderr.decode().strip(),
        "mask_geometry": geometry}


def orient(rgb, flip):
    if type(flip) is not int or not 0 <= flip <= 7:
        raise ValueError("Unsupported orientation")
    if flip & 2:
        rgb = rgb[::-1]
    if flip & 1:
        rgb = rgb[:, ::-1]
    if flip & 4:
        rgb = rgb.transpose(1, 0, 2)
    return rgb


def review_regions(rgb, flip, night=False):
    displayed = orient(rgb, flip)
    h, w = displayed.shape[:2]
    strength = displayed.min(axis=2)
    y, x = np.unravel_index(int(strength.argmax()), strength.shape)
    size = min(384, h, w)
    def box(cx, cy):
        return [max(0, min(w-size, int(cx)-size//2)), max(0, min(h-size, int(cy)-size//2)), size, size]
    if night:
        # Authored review locations only; they never enter reconstruction math.
        return [box(w*cx,h*cy) for cx,cy in ((.70,.12),(.55,.375),(.585,.66),(.30,.12))]
    return [box(x, y), box(w*.5, h*.5)]


def clipping_policy(header, field, phase, policy):
    nominal=header["normalization_denominator"]
    maxima=header["corrected_channel_maxima"]
    evidence={"policy":policy,"nominal_corrected_ceiling":nominal,"observed_corrected_maxima":maxima,
              "is_verified_sensor_saturation":False,"policy_selected_automatically":False,"whitening_applied":False}
    if policy=="nominal":
        return 1.0,evidence
    if policy!="observed-common-ceiling" or len(set(maxima))!=1 or not .98<=maxima[0]/nominal<=1:
        raise UnsupportedCase("Observed-common-ceiling experiment requires matching near-nominal per-channel maxima")
    channels=tile_channels(field.shape,phase)
    threshold=np.float32(maxima[0]/nominal)
    evidence["observed_ceiling_site_counts"]=[int(np.count_nonzero((channels==c)&(field==threshold))) for c in range(3)]
    if min(evidence["observed_ceiling_site_counts"])<100:
        raise UnsupportedCase("Too few common-ceiling observations for the explicit plateau experiment")
    evidence["scope"]="observed code plateau experiment, not recovered sensor brightness or a shipping clipping policy"
    return float(threshold),evidence


def run_case(source, output, mode, regions=None, bounded=False, clip_policy="nominal"):
    started = time.perf_counter()
    command = [str(EXE), str(source), str(output)]
    process = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    try:
        line = process.stdout.readline(65537)
        if not line:
            _, errors = process.communicate()
            message = errors.decode().strip() or "Native CFA capture unavailable"
            if "Unsupported float CFA" in message or "technical DCP unavailable" in message:
                raise UnsupportedCase(message)
            raise RuntimeError(message)
        header = json.loads(line)
        if header.get("protocol") != PROTOCOL:
            raise ValueError("Unexpected CFA IPC protocol")
        phase = phase_from_header(header)
        if phase.startswith("XT") and not bounded:
            raise UnsupportedCase("X-Trans research requires explicit --bounds-backport")
        h, w = header["height"], header["width"]
        if type(h) is not int or type(w) is not int or not 36 <= min(h,w) or max(h,w)>16384 or h*w>64000000:
            raise ValueError("Unsupported CFA payload extent")
        payload = process.stdout.read(h*w*4)
        if len(payload) != h*w*4:
            raise ValueError("Truncated native CFA payload")
        field = np.frombuffer(payload, dtype="<f4").reshape(h,w)
        original_sha = hashlib.sha256(payload).hexdigest()
        white = np.asarray(header["technical_context"]["camera_white_applied"], np.float32)
        if white.shape != (3,) or not np.isfinite(white).all() or white.min()<.001 or white.max()>1:
            raise ValueError("Invalid technical camera white")
        gains = white.min()/white
        channels = tile_channels(field.shape,phase)
        balanced = np.asarray(field*gains[channels],dtype="<f4")
        del channels
        trace = {"mode": mode, "camera_white": white.tolist(), "wb_gains": gains.tolist(),
                 "source_cfa_sha256": original_sha, "capture": header}
        threshold,trace["clipping_policy"]=clipping_policy(header,field,phase,clip_policy)
        if mode == "on":
            estimate, trace["repair"] = repair(balanced,gains,phase,bounded,threshold)
        else:
            estimate = balanced
            trace["repair"] = {"enabled": False}
        LOG.info("%s %s: full-size %s %sx%s",source.name,mode,"Markesteijn" if phase.startswith("XT") else "RCD",w,h)
        if phase.startswith("XT"):
            tile=np.array(header["cfa_tile_rgb"],np.uint8)
            rgb,trace["demosaic"]=xtrans.run_kernel(estimate,tile)
        else:
            rgb, trace["demosaic"] = demosaic.run_kernel(estimate,phase,full_frame=True)
        # Back to unbalanced camera coordinates; shared technical developer owns WB.
        rgb /= gains
        if hashlib.sha256(payload).hexdigest() != original_sha:
            raise ValueError("Original observations mutated")
        if regions is None:
            regions = review_regions(rgb,header["output_flip"],source.name==CORPUS["night"])
        request = json.dumps({"protocol":PROTOCOL,"regions":regions}).encode()+b"\n"
        # Native stdout has been drained through the entire CFA; it now waits only
        # for the response. communicate writes RGB while draining final diagnostics.
        extra, errors = process.communicate(request+rgb.astype("<f4",copy=False).tobytes())
        if process.returncode or extra:
            raise RuntimeError(f"Native float development failed: {errors.decode()}")
        trace["native_log"] = errors.decode().strip()
        trace["seconds"] = time.perf_counter()-started
        save_json(output/"transport.json",trace)
        return regions, trace
    finally:
        if process.poll() is None:
            process.kill()
        process.wait()
        for pipe in (process.stdin,process.stdout,process.stderr):
            pipe.close()


def compare_case(output, view):
    retained = []
    off_report=json.loads((output/"off/report.json").read_text())
    on_report=json.loads((output/"on/report.json").read_text())
    if off_report["regions"]!=on_report["regions"]:
        raise ValueError("OFF/ON review regions differ")
    names=["overview",*[f"crop{i}" for i in range(len(off_report["regions"]))]]
    for name in names:
        scenes = [load_crop(output/mode,name+".pfm") for mode in ("off","on")]
        if scenes[0].shape != scenes[1].shape:
            raise ValueError("OFF/ON geometry differs")
        hashes = [baseline.array_sha256(scene) for scene in scenes]
        rows = []
        for ev in (-2,0,2):
            row = np.concatenate([panel(view.render(scene,ev),f"{mode.upper()} | view {ev:+d} EV")
                                  for mode,scene in zip(("off","on"),scenes)],axis=1)
            rows.append(row)
        png = baseline.write_png(output/(name+".png"),np.concatenate(rows,axis=0))
        if hashes != [baseline.array_sha256(scene) for scene in scenes]:
            raise ValueError("Viewing changed retained scene samples")
        retained.append({**png,"scene_max_difference":float(np.abs(scenes[1]-scenes[0]).max()),
                         "scene_mean_difference":float(np.abs(scenes[1]-scenes[0]).mean()),
                         "off_scene_sha256":hashes[0],"on_scene_sha256":hashes[1]})
    # Only this command's direct, verified PFM children are disposable. Source RAWs
    # are outside the output tree and never opened for writing.
    pruned = []
    for mode in ("off","on"):
        for name in names:
            path = output/mode/(name+".pfm")
            if research_storage.is_link(path) or path.resolve().parent != (output/mode).resolve():
                raise ValueError("Unsafe proxy retention target")
            pruned.append({"file":str(path.relative_to(output)),"sha256":digest(path),"bytes":path.stat().st_size})
            path.unlink()
    return {"comparisons":retained,"pruned_regenerable_linear_proxies":pruned,
            "visual_review":"pending human inspection; numerical completion is not visual acceptance"}


def evaluate(output, cases, bounded=False, clip_policy="nominal"):
    output.mkdir()
    research_storage.check_budget(shutil.disk_usage(output).free,
                                  research_storage.generated_bytes(REPO),0,64*research_storage.MIB)
    provenance = demosaic.provenance()
    xtrans_provenance=xtrans.provenance() if bounded else None
    for remote, expected in opposed.SOURCES.items():
        if digest(opposed.VENDOR/Path(remote).name) != expected:
            raise ValueError("Pinned opposed source changed")
    if digest(opposed.VENDOR/"pinned_opposed.inc") != opposed.EXTRACTED_SHA256:
        raise ValueError("Pinned opposed extraction changed")
    view = baseline.AcesView()
    report = {"schema":"dfee.float-raw-batch.v1","status":"running","cases":[],
              "view":view.provenance,"demosaic_source":provenance,
              "xtrans_source":xtrans_provenance,"bounds_backport":bounded,"clipping_policy":clip_policy,
              "executables":{str(p.relative_to(REPO)):digest(p) for p in (EXE,demosaic.EXE,opposed.EXE)},
              "python_sources":{str(p.relative_to(REPO)):digest(p) for p in
                  (Path(__file__).resolve(),Path(demosaic.__file__).resolve(),Path(baseline.__file__).resolve())},
              "app_changed":False,"film_applied":False,"integration_decision":"hold pending real-photo review"}
    if xtrans_provenance:
        report["executables"].update({str(p.relative_to(REPO)):digest(p) for p in (xtrans.EXE,xtrans.BOUNDS_EXE)})
    for name in cases:
        source = Path("E:/new_raws")/CORPUS[name]
        case_output = output/name
        case_output.mkdir()
        entry = {"name":name,"source":str(source),"source_sha256":digest(source)}
        report["cases"].append(entry)
        try:
            regions, off = run_case(source,case_output/"off","off",bounded=bounded,clip_policy=clip_policy)
            _, on = run_case(source,case_output/"on","on",regions,bounded,clip_policy)
            if off["source_cfa_sha256"] != on["source_cfa_sha256"]:
                raise ValueError("OFF/ON did not receive identical captured observations")
            if off["capture"] != on["capture"]:
                raise ValueError("OFF/ON technical context changed")
            entry.update(compare_case(case_output,view))
            entry.update({"status":"complete","regions":regions,"repair":on["repair"],
                          "clipping_policy":on["clipping_policy"],
                          "seconds":off["seconds"]+on["seconds"]})
        except UnsupportedCase as error:
            entry.update({"status":"unsupported","reason":str(error)})
            LOG.warning("%s: %s",name,error)
        except Exception as error:
            entry.update({"status":"failed","reason":str(error)})
            LOG.exception("%s failed",name)
        if digest(source) != entry["source_sha256"]:
            raise ValueError("Source RAW changed")
        save_json(output/"report.json",report)
    report["status"] = "complete_with_explicit_gaps" if any(c["status"]!="complete" for c in report["cases"]) else "complete"
    save_json(output/"report.json",report)
    return 1 if any(c["status"]=="failed" for c in report["cases"]) else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--cases",choices=CORPUS,nargs="+",default=list(CORPUS))
    parser.add_argument("--bounds-backport",action="store_true",help="Explicit isolated upstream lookup correction")
    parser.add_argument("--clip-policy",choices=("nominal","observed-common-ceiling"),default="nominal")
    args = parser.parse_args()
    output = research_storage.validate_output(REPO,args.output)
    logging.basicConfig(level=logging.INFO,format="%(asctime)s %(levelname)s %(message)s")
    return evaluate(output,args.cases,args.bounds_backport,args.clip_policy)


if __name__ == "__main__":
    raise SystemExit(main())
