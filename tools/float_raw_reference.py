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
CAMERA_COLORS = ("profile-matrix", "inverse-color-matrix")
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


def verify_camera_color(context, requested):
    selection = context.get("camera_color", {})
    applied = "profile-forward-matrix.v1" if context.get("uses_forward_matrix") is True else "inverse-color-matrix-bradford.v1"
    if (requested not in CAMERA_COLORS or type(context.get("uses_forward_matrix")) is not bool
            or selection.get("schema") != "dfee.camera-color-selection.v1"
            or selection.get("requested") != requested or selection.get("applied") != applied
            or selection.get("application") != "direct_camera_to_working_before_analysis"
            or selection.get("look_tone_or_hue_sat_used") is not False
            or selection.get("clipping_applied") is not False
            or requested == "inverse-color-matrix" and context.get("uses_forward_matrix") is not False):
        raise ValueError("Native camera-color selection does not match the requested route")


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
    if policy == "auto":
        selection = header["default_highlight_selection"]
        selected = selection["policy"]
        threshold = selection["threshold"]
        if (selection["selector"] != "observed_plateau_else_nominal_v1"
                or selected not in ("nominal", "observed-common-ceiling")
                or not isinstance(threshold, (float, int)) or isinstance(threshold, bool)
                or not np.isfinite(threshold) or not 0 < threshold <= 1
                or threshold != float(np.float32(threshold))
                or threshold != (1.0 if selected == "nominal" else float(np.float32(maxima[0]/nominal)))):
            raise ValueError("Invalid native default highlight selection")
        evidence.update({"requested_policy":"auto", "policy":selected,
                         "selector":selection["selector"], "policy_selected_automatically":True,
                         "ineligibility_reasons":selection["ineligibility_reasons"]})
        return float(threshold), evidence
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


def scene_descriptor(source_sha256, cfa_sha256, rgb_sha256, header, workers, mode,
                     clip_policy, selected_policy, threshold):
    """Bind a processing revision to verified sources, bytes and actual controls."""
    producer = "sha256:" + hashlib.sha256(json.dumps(workers, sort_keys=True).encode()).hexdigest()
    reconstruction = "sha256:" + workers["repair"] if mode == "on" else ""
    revision = {"source":source_sha256, "cfa":cfa_sha256, "unbalanced_camera_rgb":rgb_sha256,
                "technical_context":header["technical_context"], "workers":workers,
                "mode":mode, "requested_policy":clip_policy, "selected_policy":selected_policy,
                "threshold":threshold, "scene_ev":0, "user_wb":"identity"}
    return {"source_identity":"sha256:"+source_sha256, "producer_version":producer,
            "pixel_revision":"sha256:"+hashlib.sha256(json.dumps(revision, sort_keys=True).encode()).hexdigest(),
            "demosaic_id":"Markesteijn-3-pass" if len(header["cfa_tile_rgb"]) == 6 else "RCD",
            "demosaic_version":"sha256:"+workers["demosaic"], "requested_highlights":clip_policy,
            "reconstruction_applied":mode == "on", "reconstruction_version":reconstruction,
            "applied_policy":selected_policy if mode == "on" else None,
            "applied_threshold":threshold if mode == "on" else None}


def verify_film_analysis(analysis, scene):
    """Validate the additive native feature envelope, not its photographic merit."""
    try:
        def finite_tree(value):
            if isinstance(value, dict):
                return all(finite_tree(v) for v in value.values())
            if isinstance(value, list):
                return all(finite_tree(v) for v in value)
            return not isinstance(value, float) or np.isfinite(value)

        if not finite_tree(analysis):
            raise ValueError("Nonfinite native analysis value")
        grid, tonal, occupancy = analysis["geometry"], analysis["tonal"], analysis["occupancy"]
        width, height = grid["proxy"]
        if type(width) is not int or type(height) is not int or not (0 < width <= 1024 and 0 < height <= 1024):
            raise ValueError("Invalid native analysis proxy extent")
        count = width * height
        positive = tonal["positive_samples"]
        histogram = tonal["ev_histogram_counts"]
        counts = [positive, tonal["negative_y"], tonal["zero_y"], tonal["below_range"],
                  tonal["above_or_equal_range"], *histogram]
        values = np.asarray(occupancy["values"], dtype=float)
        checks = (
            analysis["schema"] == "dfee.film-analysis-input.v1",
            all(analysis[k] == scene[k] for k in ("source_identity", "pixel_revision")),
            analysis["working_space"] == scene["pixels"]["working_space"] == "linear_prophoto_d50",
            analysis["rgb_to_xyz"] == scene["pixels"]["rgb_to_xyz"],
            np.isfinite(analysis["scene_ev"]) and analysis["scene_ev"] == scene["technical_context"]["explicit_exposure_ev"],
            grid["full_frame"] == [scene["pixels"]["width"], scene["pixels"]["height"]],
            type(width) is int and type(height) is int and 0 < width <= 1024 and 0 < height <= 1024,
            width <= grid["full_frame"][0] and height <= grid["full_frame"][1],
            grid["origin_xy"] == [0, 0] and grid["sampling"] == "AREA_linear_RGB_before_nonlinear_analysis",
            np.allclose(grid["pixel_footprint_xy"], np.asarray(grid["full_frame"]) / [width, height], rtol=0, atol=1e-12),
            all(type(n) is int and n >= 0 for n in counts),
            positive + tonal["negative_y"] + tonal["zero_y"] == count,
            len(histogram) == 64 and sum(histogram) + tonal["below_range"] + tonal["above_or_equal_range"] == positive,
            occupancy["denominator"] == positive,
            occupancy["excluded_nonpositive_y"] == count - positive,
            occupancy["shape"] == [16, 13, 8] and values.shape == (16 * 13 * 8,),
            np.isfinite(values).all() and (values >= 0).all(),
            abs(values.sum() - (1 if positive else 0)) < 1e-5,
            analysis["full_frame_statistics"] == scene["statistics"],
            analysis["color"]["status"] == "available_descriptive",
            analysis["color"]["denominator"] == count,
            analysis["local_signals"]["status"] == "available_on_demand",
            analysis["spatial"]["status"] in ("available_descriptive", "unavailable"),
            analysis["highlight_reliability"]["status"] == "summary_only",
            analysis["highlight_reliability"]["pixel_maps"] == "unavailable",
            analysis["pixel_changes"] is False and analysis["consumed_by_film"] is False,
        )
        if not all(checks):
            raise ValueError("Native film-analysis binding/counts do not match the scene")
    except (AttributeError, KeyError, TypeError, OverflowError, ZeroDivisionError) as error:
        raise ValueError("Malformed native film-analysis envelope") from error


def verify_scene_report(report, descriptor, header, policy, threshold):
    scene = report["scene_input"]
    pixels, stats, highlights = scene["pixels"], scene["statistics"], scene["highlights"]
    h, w = header["height"], header["width"]
    if header["output_flip"] & 4:
        h, w = w, h
    requested = "observed_plateau_else_nominal_v1" if descriptor["requested_highlights"] == "auto" else descriptor["requested_highlights"]
    checks = (
        scene["schema"] == "dfee.scene-input.v1",
        all(scene[k] == descriptor[k] for k in ("source_identity", "producer_version", "pixel_revision")),
        (pixels["width"], pixels["height"], pixels["channel_order"]) == (w, h, "RGB"),
        pixels["working_space"] == "linear_prophoto_d50",
        stats["pixels"] == w*h,
        stats["negative_y"] + stats["zero_y"] + stats["positive_y"] == w*h,
        scene["scale"]["units"] == "decoder_relative",
        scene["demosaic"] == {"id":descriptor["demosaic_id"], "version":descriptor["demosaic_version"]},
        highlights["requested_mode"] == requested,
        highlights["selected_policy"] == policy,
        highlights["selected_threshold_float32"] == threshold,
        highlights["reconstruction_applied"] == descriptor["reconstruction_applied"],
        highlights["applied_policy"] == descriptor["applied_policy"],
        highlights["applied_threshold"] == descriptor["applied_threshold"],
        highlights["worker_version"] == descriptor["reconstruction_version"],
        scene["user_wb"] == "identity" and scene["film_illumination"] == "unknown",
        scene["film_rendering_applied"] is False and scene["app_changed"] is False,
        scene["technical_context"]["camera_to_working_matrix"] == header["technical_context"]["camera_to_working_matrix"],
        scene["technical_context"]["profile"] == header["technical_context"]["profile"],
        scene["technical_context"].get("camera_color") == header["technical_context"].get("camera_color"),
        report["exposure_summary"]["pixel_revision"] == descriptor["pixel_revision"],
        report["exposure_summary"]["positive_samples"] == stats["positive_y"],
    )
    if not all(checks):
        raise ValueError("Native scene-input handoff did not match verified producer state")
    if scene.get("optional_analysis_attached", False) or "film_analysis" in report:
        verify_film_analysis(report.get("film_analysis", {}), scene)


def run_case(source, output, mode, regions=None, bounded=False, clip_policy="nominal", reports_only=False,
             character=None, camera_color="profile-matrix", technical_long_edge=1024):
    if type(technical_long_edge) is not int or not 16 <= technical_long_edge <= 2048:
        raise ValueError("Invalid technical proxy long edge")
    if mode not in ("off", "on"):
        raise ValueError("Unsupported reconstruction mode")
    if camera_color not in CAMERA_COLORS:
        raise ValueError("Unknown camera-color route")
    started = time.perf_counter()
    source_sha256 = digest(source)
    command = [str(EXE), str(source), str(output)]
    if camera_color != "profile-matrix":
        command += ["--camera-color", camera_color]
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
        verify_camera_color(header["technical_context"],camera_color)
        if callable(character):
            character = character(header)
        phase = phase_from_header(header)
        if phase.startswith("XT") and not bounded:
            raise UnsupportedCase("X-Trans research requires explicit --bounds-backport")
        files = {"native":EXE, "runner":Path(__file__).resolve(),
                 "demosaic":xtrans.EXE if phase.startswith("XT") else demosaic.EXE,
                 "repair":xtrans.BOUNDS_EXE if bounded else opposed.EXE}
        workers = {name:digest(path) for name,path in files.items()}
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
        trace = {"mode": mode, "camera_color": camera_color, "camera_white": white.tolist(), "wb_gains": gains.tolist(),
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
        if reports_only:
            regions = []
        elif regions is None:
            regions = review_regions(rgb,header["output_flip"],source.name==CORPUS["night"])
        rgb_bytes = rgb.astype("<f4",copy=False).tobytes()
        if rgb.shape != (h,w,3) or len(rgb_bytes) != h*w*3*4:
            raise ValueError(f"Demosaic RGB payload geometry mismatch: {rgb.shape}, expected {(h,w,3)}")
        descriptor = scene_descriptor(source_sha256, original_sha, hashlib.sha256(rgb_bytes).hexdigest(),
            header, workers, mode, clip_policy, trace["clipping_policy"]["policy"], threshold)
        trace["scene_input_descriptor"] = descriptor
        trace["worker_sha256"] = workers
        request_data = {"protocol":PROTOCOL,"regions":regions,"reports_only":reports_only,
                        "scene_input_descriptor":descriptor}
        if technical_long_edge != 1024:
            request_data["technical_long_edge"] = technical_long_edge
        if character is not None:
            if reports_only:
                raise ValueError("Character rendering is not a reports-only request")
            request_data["character"] = character
        request = json.dumps(request_data).encode()+b"\n"
        # Native stdout has been drained through the entire CFA; it now waits only
        # for the response. communicate writes RGB while draining final diagnostics.
        extra, errors = process.communicate(request+rgb_bytes)
        if process.returncode or extra:
            raise RuntimeError(f"Native float development failed: {errors.decode()}")
        native_report = json.loads((output/"report.json").read_text())
        verify_scene_report(native_report,descriptor,header,trace["clipping_policy"]["policy"],threshold)
        if digest(source) != source_sha256 or any(digest(path) != workers[name] for name,path in files.items()):
            raise ValueError("Source RAW or producing worker changed during handoff")
        trace["scene_input_verified"] = True
        if reports_only and {path.name for path in output.iterdir()} != {"report.json"}:
            raise ValueError("Reports-only worker produced unexpected image artifacts")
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


def evaluate(output, cases, bounded=False, clip_policy="nominal", reports_only=False):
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
    view = None if reports_only else baseline.AcesView()
    report = {"schema":"dfee.float-raw-batch.v1","status":"running","cases":[],
              "view":None if reports_only else view.provenance,"reports_only":reports_only,"demosaic_source":provenance,
              "xtrans_source":xtrans_provenance,"bounds_backport":bounded,"clipping_policy":clip_policy,
              "executables":{str(p.relative_to(REPO)):digest(p) for p in (EXE,demosaic.EXE,opposed.EXE)},
              "python_sources":{str(p.relative_to(REPO)):digest(p) for p in
                  (Path(__file__).resolve(),Path(demosaic.__file__).resolve(),Path(baseline.__file__).resolve())},
              "app_changed":False,"film_applied":False,
              "integration_decision":"pending scene-input handoff review" if reports_only else "hold pending real-photo review"}
    if xtrans_provenance:
        report["executables"].update({str(p.relative_to(REPO)):digest(p) for p in (xtrans.EXE,xtrans.BOUNDS_EXE)})
    for name in cases:
        source = Path("E:/new_raws")/CORPUS[name]
        case_output = output/name
        case_output.mkdir()
        entry = {"name":name,"source":str(source),"source_sha256":digest(source)}
        report["cases"].append(entry)
        try:
            regions, off = run_case(source,case_output/"off","off",bounded=bounded,clip_policy=clip_policy,reports_only=reports_only)
            _, on = run_case(source,case_output/"on","on",regions,bounded,clip_policy,reports_only)
            if off["source_cfa_sha256"] != on["source_cfa_sha256"]:
                raise ValueError("OFF/ON did not receive identical captured observations")
            if off["capture"] != on["capture"]:
                raise ValueError("OFF/ON technical context changed")
            if reports_only:
                entry["visual_review"] = "not performed: reports-only handoff qualification, not appearance acceptance"
                entry["scene_input_verified"] = off["scene_input_verified"] and on["scene_input_verified"]
            else:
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
    parser.add_argument("--clip-policy",choices=("nominal","observed-common-ceiling","auto"),default="nominal")
    parser.add_argument("--reports-only",action="store_true",help="Validate scene-input handoffs without PFM/PNG or viewing")
    args = parser.parse_args()
    output = research_storage.validate_output(REPO,args.output)
    logging.basicConfig(level=logging.INFO,format="%(asctime)s %(levelname)s %(message)s")
    return evaluate(output,args.cases,args.bounds_backport,args.clip_policy,args.reports_only)


if __name__ == "__main__":
    raise SystemExit(main())
