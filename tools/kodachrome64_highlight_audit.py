"""Diagnose K64 bright-color behavior without changing rendering coefficients."""

import argparse
import json
import logging
from pathlib import Path
import sys

import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0,str(REPO))
from tools import kodachrome64_color_reference as color
from tools import raw_baseline_reference as baseline
from tools import research_storage
from tools.character_foundation_reference import ColorMetrology
from tools.clipped_highlight_reference import digest,load_crop,panel
from tools.film_character_reference import verify_character,write_png
from tools.halation_reference import save_json
from tools.tone_readout_reference import prune_proxies

LOG = logging.getLogger("k64-highlight-audit")
STAGES = ("exposed","toned","chroma_mapped","density_mapped","output")
CASES = ("flower","portrait","daylight","reflective","night","boat")


def measure_trace(trace,view,meter):
    result = {s:meter.measure(trace[s]) for s in STAGES}
    scene = np.array([trace["exposed"],trace["toned"],trace["output"]],np.float32).reshape(-1,1,3)
    before = baseline.array_sha256(scene)
    shown = view.render(scene)
    if before != baseline.array_sha256(scene):
        raise ValueError("Viewing modified source samples")
    result["view_exposed"],result["view_toned"],result["view_output"] = [
        meter.measure(p[0],display=True) for p in shown]
    if not np.isfinite([v for m in result.values() for v in m.values() if v is not None]).all():
        raise ValueError("Nonfinite stage metrology")
    return result


def validate_trace(trace,profile,ev):
    source = np.asarray(trace["input"],float)
    if source.shape!=(3,) or not np.isfinite(source).all():
        raise ValueError("Invalid retained trace input")
    expected = (source*np.exp2(ev)).astype(np.float32)
    if not np.array_equal(expected,trace["exposed"]):
        raise ValueError("Retained trace exposure mismatch")
    y = expected @ baseline.PROPHOTO_TO_PCS[1]
    lab = color.to_lab(expected)
    if y>0 and lab[0]>0:
        x = float(np.log2(y/.18))
        mapped,_ = color.tone.reference_curve(profile["tone_ev_curve"],[x])
        toned = expected*np.exp2(mapped[0]-x)
        if not np.allclose(toned,trace["toned"],rtol=2e-6,atol=1e-9):
            raise ValueError("Retained tone trace differs from frozen curve")
    if not np.isfinite([trace[s] for s in STAGES]).all():
        raise ValueError("Invalid retained stage values")


def compare_measurements(rows):
    """Use display-to-display differences, not a claim of physical saturation loss."""
    groups = {}
    for row in rows:
        groups.setdefault((row["case"],row["variant"]),[]).append(row["measurements"])
    summaries = []
    for (case,variant),values in groups.items():
        useful = [v for v in values if v["view_output"]["Y_D65"]>=.45
                  and v["exposed"]["C_over_L"] is not None and v["exposed"]["C_over_L"]>=.03]
        if not useful:
            continue
        reductions = [v["view_output"]["C_over_L"]-v["view_exposed"]["C_over_L"] for v in useful]
        color_changes = [v["view_output"]["C_over_L"]-v["view_toned"]["C_over_L"] for v in useful]
        summaries.append({"case":case,"variant":variant,"samples":len(useful),
            "median_view_C_over_L_change_with_authored_tone_and_color":float(np.median(reductions)),
            "median_view_C_over_L_change_color_only_after_same_tone":float(np.median(color_changes)),
            "median_material_C_over_L_gain":float(np.median([
                v["output"]["C_over_L"]/v["exposed"]["C_over_L"] for v in useful])),
            "median_tone_exposure_lift_ev":float(np.median([
                np.log2(v["toned"]["Y_D65"]/v["exposed"]["Y_D65"]) for v in useful]))})
    return summaries


def retained_audit(view,meter):
    rows,provenance,traces = [],[],[]
    for case in CASES:
        path = REPO/"test-outputs"/f"k64-color-{case}-20261128"/"technical/report.json"
        native = json.loads(path.read_text())
        if native.get("status")!="complete" or native.get("app_changed") is not False:
            raise ValueError("Incomplete retained native report")
        provenance.append({"file":str(path.relative_to(REPO)),"sha256":digest(path)})
        for entry in native["character"]:
            for trace in entry.get("sample_traces",[]):
                validate_trace(trace,entry["profile"],entry["film_ev"])
                traces.append((entry,trace))
                rows.append({"case":case,"variant":entry["variant"],"xy":trace["proxy_xy"],
                    "measurements":measure_trace(trace,view,meter)})
    if len(rows)!=216:
        raise ValueError("Missing retained six-case/four-variant/nine-point traces")
    replay = color.native_samples([t["exposed"] for _,t in traces])
    maximum = 0.
    for index,(entry,trace) in enumerate(traces):
        control = "tone" if entry["variant"]=="tone" else "full"
        if any(entry["profile"][k]!=v for k,v in replay["profiles"][control].items()):
            raise ValueError("Retained trace profile differs from the current frozen profile")
        for stage in STAGES:
            a,b = np.asarray(trace[stage]),np.asarray(replay["rows"][control][index][stage])
            maximum = max(maximum,float(np.max(np.abs(a-b)/np.maximum(1,np.abs(a)))))
    if maximum>1e-12:
        raise ValueError("Retained stages do not replay through current native controls")
    return {"samples":len(rows),"provenance":provenance,"native_replay_maximum_error":maximum,
            "summary":compare_measurements(rows),"measurements":rows}


def crop_region(case,geometry):
    w,h = geometry["full_frame_width"],geometry["full_frame_height"]
    if case=="flower":
        x,y = 2588,1732  # Same petal area as the reviewed native color trial.
    elif case=="portrait":
        x,y = round(w*.64)-64,round(h*.30)-64
    else:
        raise ValueError("Unsupported diagnostic crop")
    if not (0<=x<=w-128 and 0<=y<=h-128):
        raise ValueError("Diagnostic ROI outside oriented source")
    return [x,y,128,128]


def crop_audit(output,case,view,meter):
    prior_path = REPO/"test-outputs"/f"k64-color-{case}-20261128"/"technical/report.json"
    prior = json.loads(prior_path.read_text())
    roi = crop_region(case,prior["scene_input"]["geometry"])
    placement = color.PLACEMENTS[case]
    specs = (("direct","identity",placement+1),("tone","kodachrome64-tone01",placement+1),
             ("full","kodachrome64-character01",placement+1),("nominal","kodachrome64-character01",placement))
    LOG.info("%s: same early exposure for direct/tone/full, plus nominal full; ROI %s",case,roi)
    technical = output/"technical"
    _,transport = color.tone.raw.run_case(Path("E:/new_raws")/color.CASES[case],technical,"on",regions=[roi],
        bounded=True,clip_policy="auto",camera_color="inverse-color-matrix",technical_long_edge=128,
        character={"long_edge":96 if case=="portrait" else 192,"crop_edge":128,"trace_samples":True,"trace_crop_samples":True,
                   "variants":[{"id":key,"recipe":recipe,"film_ev":ev} for key,recipe,ev in specs]})
    native = json.loads((technical/"report.json").read_text())
    if any(native["scene_input"][k]!=prior["scene_input"][k] for k in ("source_identity","statistics","geometry")):
        raise ValueError("Diagnostic decode changed the accepted technical baseline")
    images,rows = {},[]
    for entry in native["character"]:
        key,region = entry["variant"],entry["region"]
        spec = next((v for v in specs if v[0]==key),None)
        if spec is None or region not in ("overview","crop0") or (key,region) in images:
            raise ValueError("Unexpected diagnostic arm/grid")
        if entry["recipe"]!=spec[1] or entry["film_ev"]!=spec[2]:
            raise ValueError("Diagnostic arm exposure mismatch")
        image = load_crop(technical,entry["filename"])
        verify_character(entry,native["scene_input"],image)
        if len(entry.get("sample_traces",[]))!=9:
            raise ValueError("Native crop tracing unavailable")
        for trace in entry["sample_traces"]:
            x,y = trace["proxy_xy"]
            if not np.array_equal(trace["output"],image[y,x]):
                raise ValueError("Trace does not match actual rendered pixels")
            validate_trace(trace,entry["profile"],entry["film_ev"])
            if region=="crop0":
                rows.append({"case":case,"variant":key,"xy":[x,y],
                             "measurements":measure_trace(trace,view,meter)})
        images[key,region] = image
    if len(images)!=8:
        raise ValueError("Missing diagnostic variants")
    pruned = prune_proxies(technical)
    display_stats = []
    for region in ("overview","crop0"):
        panels = []
        for key,_,ev in specs:
            source = images[key,region]
            before = baseline.array_sha256(source)
            shown = view.render(source)
            if baseline.array_sha256(source)!=before:
                raise ValueError("Viewing mutated diagnostic image")
            panels.append(panel(shown,f"{key} {ev-placement:+g}EV"))
            display_stats.append({"variant":key,"region":region,
                "below_zero_channels":int((shown<0).sum()),"above_one_channels":int((shown>1).sum()),
                "maximum_png_clamp_delta":max(0.,-float(shown.min()),float(shown.max())-1)})
        write_png(output/f"{region}.png",np.concatenate([np.concatenate(panels[:2],axis=1),np.concatenate(panels[2:],axis=1)]))
    return {"case":case,"crop_xywh":roi,"placement_ev":placement,"source_unchanged":True,
        "scene_input":native["scene_input"],"native_seconds":transport["seconds"],
        "samples":rows,"summary":compare_measurements(rows),"display_statistics":display_stats,
        "pruned_proxies":pruned,"interpretation":"diagnostic_tone_bypass_not_proposed_rendering_default"}


def run(output,case=None):
    if case is not None and case not in ("flower","portrait"):
        raise ValueError("Unknown diagnostic case")
    output = research_storage.validate_output(REPO,output)
    view,meter = baseline.AcesView(),ColorMetrology()
    output.mkdir()
    report = {"schema":"dfee.k64-highlight-audit.v1","status":"running","app_changed":False,
        "rendering_coefficients_changed":False,"view":view.provenance,"metrology":meter.provenance,
        "runner_sha256":digest(Path(__file__)),"raw_sha256":digest(color.tone.raw.EXE),
        "color_control_sha256":digest(color.tone.EXE),
        "measurement_scope":"D65_Oklab_diagnostics_not_physical_saturation_or_recovered_film_data"}
    try:
        report["crop" if case else "retained"] = crop_audit(output,case,view,meter) if case else retained_audit(view,meter)
        if report["raw_sha256"]!=digest(color.tone.raw.EXE) or report["color_control_sha256"]!=digest(color.tone.EXE):
            raise ValueError("Native executable changed during audit")
        report["status"] = "complete"
    except Exception:
        report["status"] = "failed"
        LOG.exception("K64 highlight audit failed")
        raise
    finally:
        save_json(output/"report.json",report)
    LOG.info("K64 highlight audit complete: %s",case or "retained traces")


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--case",choices=("flower","portrait"))
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO,format="%(asctime)s %(levelname)s %(message)s")
    run(args.output,args.case)
