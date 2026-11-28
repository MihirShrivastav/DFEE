"""Bounded K64 tone/color interaction study using retained traces and native controls."""

import argparse
import gzip
import json
import logging
from pathlib import Path
import copy
import subprocess
import sys

import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0,str(REPO))
from tools import kodachrome64_palette_reference as palette
from tools import research_storage
from tools import kodachrome64_holdout_reference as holdout
from tools.halation_reference import save_json

body, shoulder, color = palette.body, palette.shoulder, palette.color
LOG = logging.getLogger("k64-response")
RETAINED = ("k64-palette2-20261129", "k64-new-raws-final-20261129")
MANIFEST = REPO/"docs/scene-to-film/kodachrome64-response-study-v1.json"
NAMES = ("baseline","shadow","upper","balanced")


def retained_audit(view):
    meter = shoulder.audit.ColorMetrology()
    rows, sources = [], []
    for root in RETAINED:
        paths = sorted((REPO/"test-outputs"/root).glob("*/report.json.gz"))
        if len(paths) != (6 if root == RETAINED[0] else 5):
            raise ValueError("Missing retained photographic evidence")
        for path in paths:
            native = json.loads(gzip.decompress(path.read_bytes()))
            sources.append({"file":str(path.relative_to(REPO)),"sha256":shoulder.digest(path)})
            for entry in native["character"]:
                if entry["variant"] != "candidate":
                    continue
                for trace in entry["sample_traces"]:
                    shoulder.audit.validate_trace(trace,entry["profile"],entry["film_ev"])
                    metrics = shoulder.audit.measure_trace(trace,view,meter)
                    y = metrics["exposed"]["Y_D65"]
                    rows.append({"case":path.parent.name,"region":entry["region"],
                        "xy":trace["proxy_xy"],"exposed":trace["exposed"],
                        "input_ev":float(np.log2(y/.18)) if y>0 else None,
                        "measurements":metrics,"output":trace["output"]})
    if len(rows) != 243:
        raise ValueError("Missing retained v2 traces")
    return {"sources":sources,"rows":rows,"metrology":meter.provenance,
        "scope":"retained sample coordinates, not object identification or full-frame sampling"}


def native_samples(samples):
    values = np.asarray(samples,np.float32)
    if (values.ndim!=2 or values.shape[1]!=3 or not 1<=len(values)<=20000
            or not np.isfinite(values).all() or np.max(np.abs(values))>1e20):
        raise ValueError("Invalid response samples")
    result = subprocess.run([str(color.tone.EXE),"--response-samples"],
        input=json.dumps({"schema":"dfee.k64-response-samples.v1","samples":values.tolist()}),
        text=True,capture_output=True,check=True)
    data = json.loads(result.stdout)
    if (data.get("schema")!="dfee.k64-response-controls.v1" or set(data["rows"])!=set(NAMES)
            or set(data["profiles"])!=set(NAMES) or data["app_changed"] is not False
            or data["stock_calibrated"] is not False):
        raise ValueError("Unexpected response contract")
    baseline = palette.native_samples([[.18,.18,.18]])["profiles"]["candidate"]
    manifest = json.loads(MANIFEST.read_text())
    if manifest["baseline_id"]!=baseline["id"]:
        raise ValueError("Changed response baseline manifest")
    for name in NAMES:
        expected = copy.deepcopy(baseline)
        deltas = {}
        if name in ("shadow","balanced"):
            deltas.update(manifest["shadow_knot_delta_ev"])
        if name in ("upper","balanced"):
            deltas.update(manifest["upper_knot_delta_ev"])
        if name!="baseline":
            expected["id"] = f"authored:kodachrome64-response-{name}.v1"
            expected["tone_ev_curve"] = [[x,y+deltas.get(x,0)] for x,y in baseline["tone_ev_curve"]]
        if data["profiles"][name]!=expected or len(data["rows"][name])!=len(values):
            raise ValueError("Response differs from frozen manifest/palette")
        for row,source in zip(data["rows"][name],values,strict=True):
            if not np.array_equal(row["input"],source) or not np.array_equal(row["exposed"],source):
                raise ValueError("Response changed source samples")
    return data


def original_target_results(contrast):
    """Keep earlier authored acceptance windows visible, independently of safety checks."""
    grid = np.asarray(contrast["grid"],float)
    if grid.shape!=(129,3) or not np.isfinite(grid).all() or not np.array_equal(grid[:,0],np.linspace(-8,8,129)):
        raise ValueError("Expected the fixed neutral contrast grid")
    anchors = json.loads(color.tone.TARGET.read_text())["anchors"]
    return [{**a,"actual_y":float(grid[round((a["ev"]+8)*8),1]),
        "passed":bool(a["min_y"]<=grid[round((a["ev"]+8)*8),1]<=a["max_y"])} for a in anchors]


def numerical(view,audit):
    coords = sorted(set(color.atlas_coordinates()) | {(float(e),r,float(h))
        for e in np.arange(-4,4.01,.25) for r,h in ((.16,60),(0.,0))})
    data = native_samples(color.swatches(coords))
    meter = shoulder.audit.ColorMetrology()
    results,checks = {},[]
    def check(kind,passed,**details):
        checks.append({"kind":kind,"passed":bool(passed),**details})
    bounds = json.loads(MANIFEST.read_text())["bounds"]
    grid = np.linspace(-8,8,129)
    neutral = native_samples(np.repeat((.18*np.exp2(grid)).astype(np.float32)[:,None],3,axis=1))
    baseline_lab = body.measured_arrays(np.array([r["output"] for r in data["rows"]["baseline"]]),meter)[1]
    retained = native_samples([r["exposed"] for r in audit["rows"]])
    check("retained_v2_exact",all(r["output"]==old["output"] for r,old in
        zip(retained["rows"]["baseline"],audit["rows"],strict=True)))
    gray = {}
    for name in NAMES:
        rows,profile = data["rows"][name],data["profiles"][name]
        errors = {}
        for stage,expected in color.replay(rows,profile).items():
            actual = np.array([r[stage] for r in rows])
            error = float(np.max(np.abs(actual-expected)/np.maximum(1,np.abs(expected))))
            errors[stage] = error
            check("independent_replay",error<5e-6,control=name,stage=stage,error=error)
        scene = np.array([r["output"] for r in rows],np.float32)
        before = color.baseline.array_sha256(scene)
        shown = view.render(scene.reshape(-1,1,3))[:,0]
        check("immutable_view",before==color.baseline.array_sha256(scene),control=name)
        lab = body.measured_arrays(scene,meter)[1]
        c = np.hypot(lab[:,1],lab[:,2])/lab[:,0]
        base_c = np.hypot(baseline_lab[:,1],baseline_lab[:,2])/baseline_lab[:,0]
        indices = np.array([r[1]>=.03 for r in coords])
        hue = np.rad2deg(np.angle(np.exp(1j*(np.arctan2(lab[:,2],lab[:,1])-
            np.arctan2(baseline_lab[:,2],baseline_lab[:,1])))))
        check("material_hue_fixed",np.max(np.abs(hue[indices]))<=bounds["maximum_material_hue_change_degrees"],control=name)
        check("material_CL_fixed",np.max(np.abs(c[indices]/base_c[indices]-1))<=bounds["maximum_material_CL_relative_error"],control=name)
        ys = body.measured_arrays(view.render(np.array([r["output"] for r in neutral["rows"][name]],
            np.float32).reshape(-1,1,3))[:,0],meter,display=True)[0]
        contrast = body.regional_contrast(grid,ys)
        check("neutral_monotone",contrast["strictly_increasing"],control=name)
        mapped,derivatives = color.tone.reference_curve(profile["tone_ev_curve"],np.linspace(-16,16,3201))
        check("scene_curve_monotone",np.all(np.diff(mapped)>0) and np.all(derivatives>0),control=name)
        gray[name] = (float(ys[64]),float(color.tone.reference_curve(profile["tone_ev_curve"],[0.])[1][0]))
        points = []
        for old,row in zip(audit["rows"],retained["rows"][name],strict=True):
            measured = shoulder.audit.measure_trace(row,view,meter)
            points.append({"case":old["case"],"region":old["region"],"xy":old["xy"],
                "input_ev":old["input_ev"],"measurements":{k:measured[k] for k in ("output","view_output")}})
        results[name] = {"replay_errors":errors,"contrast":contrast,"gray_Y":gray[name][0],
            "gray_scene_local_slope":gray[name][1],
            "gray_display_quarter_stop_slope":float(np.log2(ys[65]/ys[63])/.25),
            "original_neutral_targets":original_target_results(contrast),
            "original_neutral_targets_pass":all(r["passed"] for r in original_target_results(contrast)),
            "families":body.family_diagnostics(coords,scene,shown,meter),
            "retained_points":points}
    for name in NAMES:
        check("gray_placement",abs(gray[name][0]/gray["baseline"][0]-1)<=bounds["gray_Y_relative_error"],control=name)
        check("gray_slope",abs(gray[name][1]-gray["baseline"][1])<=bounds["gray_logY_slope_error"],control=name)
    stress = native_samples([[0,0,0],[-1,-1,-1],[-.1,.2,4],[8,.3,.2]])
    for name in NAMES:
        rows = stress["rows"][name]
        check("black_signed_HDR",rows[0]["output"]==[0,0,0] and rows[1]["output"]==[-1,-1,-1]
            and np.isfinite([r["output"] for r in rows]).all(),control=name)
    return {"passed":all(c["passed"] for c in checks),"checks":checks,"profiles":data["profiles"],
        "samples_per_control":len(coords),"results":results}


def run(output,photos=False):
    output = research_storage.validate_output(REPO,output)
    view = color.baseline.AcesView()
    output.mkdir()
    audit = retained_audit(view)
    hashes = {str(p):shoulder.digest(p) for p in (MANIFEST,palette.PARAMS,color.tone.EXE,color.tone.raw.EXE)}
    report = {"schema":"dfee.k64-response-reference.v1","status":"running","app_changed":False,
        "stock_calibrated":False,"view":view.provenance,"audit":audit,"producer_sha256":hashes,
        "photographs":[],"decision":"hold_pending_review"}
    try:
        report["numerical"] = numerical(view,audit)
        save_json(output/"report.json",report)
        if not report["numerical"]["passed"]:
            raise ValueError("Response numerical gate failed; no RAW renders")
        if photos:
            p = report["numerical"]["profiles"]
            names = ("v2","balanced","v2-under","balanced-under","v2-over","balanced-over")
            profiles = {n:p["baseline" if i%2==0 else "balanced"] for i,n in enumerate(names)}
            recipes = {n:"kodachrome64-character02" if i%2==0 else "kodachrome64-response-balanced01"
                for i,n in enumerate(names)}
            cases = [(Path("E:/new_raws")/color.CASES[c],color.PLACEMENTS[c],[body.ROIS[c]])
                for c in ("flower","portrait","night")]
            prior = json.loads(gzip.decompress((REPO/"test-outputs/k64-new-raws-final-20261129/3183888274/report.json.gz").read_bytes()))
            x,y,w,h = prior["regions"][1]
            cases.append((Path("E:/new_raws/3183888274.arw"),2.,[[x+(w-128)//2,y+(h-128)//2,128,128]]))
            for source,ev,regions in cases:
                evs = {n:float(ev+(-1 if i//2==1 else 1 if i//2==2 else 0)) for i,n in enumerate(names)}
                report["photographs"].append(holdout.photograph(source,output,profiles,view,evs,
                    recipes=recipes,regions=regions,columns=2))
                save_json(output/"report.json",report)
        if hashes!={p:shoulder.digest(Path(p)) for p in hashes}:
            raise ValueError("Response producer changed during evaluation")
        report["status"] = "complete"
    except Exception:
        report["status"] = "failed"
        LOG.exception("Response evaluation failed")
        raise
    finally:
        save_json(output/"report.json",report)
    for region,low,high in (("shadow",-8,-2),("bright",1,5)):
        selected = [r for r in audit["rows"] if r["input_ev"] is not None
            and low<=r["input_ev"]<=high and r["measurements"]["exposed"]["C_over_L"]>.03]
        summary = {"region":region,"samples":len(selected)}
        if selected:
            summary["median_tone_lift_ev"] = float(np.median([np.log2(
                r["measurements"]["toned"]["Y_D65"]/r["measurements"]["exposed"]["Y_D65"])
                for r in selected]))
            summary["median_view_CL_tone_change"] = float(np.median([
                r["measurements"]["view_toned"]["C_over_L"]-r["measurements"]["view_exposed"]["C_over_L"]
                for r in selected]))
        LOG.info("%s",summary)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--photos",action="store_true")
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO,format="%(asctime)s %(levelname)s %(message)s")
    run(args.output,args.photos)
