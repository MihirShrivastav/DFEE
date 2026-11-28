"""Coordinated K64 v2 palette evaluation with fixed tone and explicit film EV."""

import argparse
import copy
import json
import logging
from pathlib import Path
import subprocess
import sys

import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import kodachrome64_body_reference as body
from tools import research_storage
from tools.halation_reference import save_json

color, shoulder = body.color, body.shoulder
NAMES = ("baseline", "palette", "depth", "candidate")
PARAMS = REPO/"docs/scene-to-film/kodachrome64-parameters-v2.json"
LOG = logging.getLogger("k64-palette-v2")


def verify_profiles(profiles, baseline):
    if set(profiles) != set(NAMES) or profiles["baseline"] != baseline:
        raise ValueError("Missing controls or changed baseline")
    manifest = json.loads(PARAMS.read_text())
    if manifest["id"] != "authored:kodachrome64-character.v2" or manifest["tone_base"] != baseline["id"]:
        raise ValueError("Unexpected palette/tone manifest")
    expected = copy.deepcopy(baseline)
    expected["id"] = manifest["id"]
    for z, zone in enumerate(expected["zones_shadow_mid_highlight"]):
        weight, depth = manifest["color_weight"][z], manifest["depth_weight"][z]
        zone["hue_chroma_gain"] = [1+weight*(v-1) for v in manifest["mid_hue_chroma_gain"]]
        zone["hue_shift_degrees"] = [weight*v for v in manifest["mid_hue_shift_degrees"]]
        zone["hue_lightness_ev"] = [depth*v for v in manifest["mid_hue_lightness_ev"]]
        zone["relative_chroma_curve"] = manifest["relative_chroma_curves"][z]
        if zone["cast_per_lightness"] != [0,0] or zone["chroma_gain"] != 1 or zone["compression_strength"] != 0:
            raise ValueError("Unexpected cast/global gain/double compression")
    if profiles["candidate"] != expected:
        raise ValueError("Candidate differs from versioned manifest")
    for name in ("palette", "depth"):
        control = copy.deepcopy(expected)
        control["id"] = f"authored:kodachrome64-v2-{name}.v1"
        for z, zone in enumerate(control["zones_shadow_mid_highlight"]):
            prior = baseline["zones_shadow_mid_highlight"][z]
            if name == "palette":
                zone["hue_lightness_ev"] = prior["hue_lightness_ev"]
            else:
                new_depth = zone["hue_lightness_ev"]
                control["zones_shadow_mid_highlight"][z] = copy.deepcopy(prior)
                control["zones_shadow_mid_highlight"][z]["hue_lightness_ev"] = new_depth
        if profiles[name] != control:
            raise ValueError("Ablation changed unrelated controls")


def native_samples(samples):
    values = np.asarray(samples, np.float32)
    if (values.ndim != 2 or values.shape[1] != 3 or not 1 <= len(values) <= 20000
            or not np.isfinite(values).all() or np.max(np.abs(values)) > 1e20):
        raise ValueError("Invalid palette sample payload")
    response = subprocess.run([str(color.tone.EXE), "--palette2-samples"],
        input=json.dumps({"schema":"dfee.k64-palette2-samples.v1", "samples":values.tolist()}),
        text=True, capture_output=True, check=True)
    data = json.loads(response.stdout)
    if (data.get("schema") != "dfee.k64-palette2-controls.v1" or set(data["rows"]) != set(NAMES)
            or data["app_changed"] is not False or data["stock_calibrated"] is not False):
        raise ValueError("Unexpected palette response")
    baseline = body.native_samples([[.18,.18,.18]])["profiles"]["body-mild"]
    verify_profiles(data["profiles"], baseline)
    for name in NAMES:
        if len(data["rows"][name]) != len(values):
            raise ValueError("Palette sample count mismatch")
        for row, source in zip(data["rows"][name], values, strict=True):
            if not np.array_equal(row["input"], source) or not np.array_equal(row["exposed"], source):
                raise ValueError("Palette changed source/exposure")
    return data


def numerical(view):
    coordinates = sorted(set(color.atlas_coordinates()) | {(float(e),r,float(h))
        for e in np.arange(-4,4.01,.25) for r,h in ((.16,60),(0.,0))})
    data = native_samples(color.swatches(coordinates))
    meter = shoulder.audit.ColorMetrology()
    replay_errors, measured, display = {}, {}, {}
    for name in NAMES:
        rows = data["rows"][name]
        replay_errors[name] = {}
        for stage, expected in color.replay(rows, data["profiles"][name]).items():
            actual = np.asarray([r[stage] for r in rows])
            error = float(np.max(np.abs(actual-expected)/np.maximum(1,np.abs(expected))))
            if not np.isfinite(actual).all() or error > 5e-6:
                raise ValueError(f"Palette replay failed: {name}/{stage}")
            replay_errors[name][stage] = error
        scene = np.array([r["output"] for r in rows], np.float32)
        measured[name] = body.measured_arrays(scene, meter)[1]
        if name in ("baseline", "candidate"):
            before = color.baseline.array_sha256(scene)
            display[name] = view.render(scene.reshape(-1,1,3))[:,0]
            if before != color.baseline.array_sha256(scene):
                raise ValueError("View mutated scene")
    source = body.measured_arrays(np.array([r["input"] for r in data["rows"]["candidate"]]), meter)[1]
    lab = measured["candidate"]
    chroma = lambda v: np.hypot(v[:,1],v[:,2])
    ci, co = chroma(source), chroma(lab)
    ri, ro = ci/source[:,0], co/lab[:,0]
    gains = ro/np.maximum(ri,1e-30)
    hue_delta = np.rad2deg(np.angle(np.exp(1j*(np.arctan2(lab[:,2],lab[:,1])-np.arctan2(source[:,2],source[:,1])))))
    lookup = {tuple(c):i for i,c in enumerate(coordinates)}
    windows = json.loads(PARAMS.read_text())["authored_checks"]
    checks = []
    def check(kind, passed, **details):
        checks.append({"kind":kind, "passed":bool(passed), **details})
    for ev in (-4.,-2.,0.,2.,4.):
        for h in range(0,360,15):
            indices = [lookup[ev,round(float(r),8),float(h)] for r in np.linspace(.02,.6,30)]
            check("monotone_material_chroma", np.all(np.diff(co[indices])>0) and np.all(np.diff(ro[indices])>0), ev=ev,h=h)
            i = lookup[ev,.6,float(h)]
            check("bounded_extremes", gains[i] <= windows["extreme_gain_maximum"], ev=ev,h=h,gain=float(gains[i]))
            a,b,c = [ro[lookup[ev,r,float(h)]] for r in (.08,.3,.6)]
            check("compression", 0 < (c-b)/.3 < (b-a)/.22, ev=ev,h=h)
        for r in (.08,.16,.3,.6):
            indices = [lookup[ev,r,float(h)] for h in range(0,360,5)]
            angles = np.rad2deg(np.arctan2(lab[indices,2],lab[indices,1]))
            steps = (np.roll(angles,-1)-angles+180)%360-180
            check("neighbor_hue_progression", steps.min()>0, ev=ev,r=r,minimum=float(steps.min()))
    for h in range(0,360,15):
        for r in (.08,.16,.3,.6):
            indices = [lookup[float(ev),r,float(h)] for ev in np.arange(-4,4.01,.25)]
            check("exposure_hue_continuity", np.max(np.abs(np.diff(hue_delta[indices]))) <= windows["maximum_quarter_stop_hue_change_degrees"], h=h,r=r)
    pointers = []
    for family,h,_ in body.FAMILIES:
        if family == "neutral":
            continue
        for r in (.03,.08,.16,.3):
            i = lookup[0.,r,float(h)]
            low, high = windows["low_chroma_warm_gain"] if h in (30,45,60) and r <= .08 else windows["moderate_gain"]
            if r >= .16 or h in (30,45,60):
                check("authored_pointer", low <= gains[i] <= high and abs(hue_delta[i]) <= windows["maximum_absolute_hue_shift_degrees"], family=family,r=r,gain=float(gains[i]),shift=float(hue_delta[i]))
            pointers.append({"family":family,"r":r,"gain_C_over_L":float(gains[i]),"hue_delta":float(hue_delta[i]),
                             "actual_C":float(co[i]),"actual_L":float(lab[i,0])})
    neutral = [i for i,c in enumerate(coordinates) if c[1] == 0]
    drift = float(np.max(np.linalg.norm(lab[neutral,1:]-measured["baseline"][neutral,1:],axis=1)))
    check("neutral_increment", drift <= windows["neutral_increment_maximum"], maximum=drift)
    families = {}
    for name in ("baseline", "candidate"):
        scene = np.array([r["output"] for r in data["rows"][name]], np.float32)
        families[name] = body.family_diagnostics(coordinates, scene, display[name], meter)
    stress = native_samples([[0,0,0],[-1,-1,-1],[-.1,.2,4],[8,.3,.2]])
    for name in NAMES:
        rows = stress["rows"][name]
        if rows[0]["output"] != [0,0,0] or rows[1]["output"] != [-1,-1,-1] or not np.isfinite([r["output"] for r in rows]).all():
            raise ValueError("Palette black/signed/HDR failure")
    panels = []
    for name in ("baseline", "candidate"):
        image = np.zeros((240,192,3), np.float32)
        for e,ev in enumerate((-4.,-2.,0.,2.,4.)):
            for row,r in enumerate((0.,.03,.08,.16,.3,.6)):
                for col,h in enumerate(range(0,360,15)):
                    i = lookup[ev,r,float(h) if r else 0.]
                    image[(e*6+row)*8:(e*6+row+1)*8,col*8:(col+1)*8] = display[name][i]
        panels.append(shoulder.panel(image,name))
    return {"passed":all(c["passed"] for c in checks), "checks":checks,
        "samples_per_control":len(coordinates), "profiles":data["profiles"],
        "replay_errors":replay_errors, "neutral_increment":drift,
        "pointers":pointers, "families":families, "metrology":meter.provenance}, np.concatenate(panels,axis=1)


def run(output, cases):
    if len(set(cases)) != len(cases) or any(c not in color.CASES for c in cases):
        raise ValueError("Select unique known cases")
    output = research_storage.validate_output(REPO, output)
    view = color.baseline.AcesView()
    hashes = {"native":shoulder.digest(color.tone.EXE), "raw":shoulder.digest(color.tone.raw.EXE), "parameters":shoulder.digest(PARAMS)}
    output.mkdir()
    report = {"schema":"dfee.k64-palette-reference.v2", "status":"running", "app_changed":False,
        "stock_calibrated":False, "tone_changed_between_arms":False, "producer_sha256":hashes,
        "runner_sha256":shoulder.digest(Path(__file__)), "view":view.provenance, "photographs":[],
        "decision":"hold_pending_photographic_review"}
    try:
        LOG.info("Evaluate coordinated palette, depth ablations and exposure/chroma sweeps")
        report["numerical"], atlas = numerical(view)
        save_json(output/"report.json", report)
        shoulder.write_png(output/"atlas.png", atlas)
        if not report["numerical"]["passed"]:
            raise ValueError("Authored palette checks failed; no RAW renders launched")
        p = report["numerical"]["profiles"]
        names = ("baseline", "candidate", "under", "over")
        profiles = {"baseline":p["baseline"], **{name:p["candidate"] for name in names[1:]}}
        for case in cases:
            report["photographs"].append(shoulder.photo(output,case,profiles,view,names=names,
                recipes=("kodachrome64-body-mild01", *("kodachrome64-character02",)*3),
                long_edge=384,crop_edge=128,roi=body.ROIS[case],columns=2,film_offsets=(0.,0.,-1.,1.)))
            save_json(output/"report.json", report)
        if hashes != {"native":shoulder.digest(color.tone.EXE),"raw":shoulder.digest(color.tone.raw.EXE),"parameters":shoulder.digest(PARAMS)}:
            raise ValueError("Producer/parameters changed during evaluation")
        report["status"] = "complete"
    except Exception:
        report["status"] = "failed"
        LOG.exception("K64 palette evaluation failed")
        raise
    finally:
        save_json(output/"report.json", report)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--cases",nargs="*",choices=tuple(color.CASES),default=list(color.CASES))
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO,format="%(asctime)s %(levelname)s %(message)s")
    run(args.output,args.cases)
