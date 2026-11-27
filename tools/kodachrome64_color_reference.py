"""K64 authored color atlas and compact RAW trials; guarded offline runner only."""

import argparse
import json
import logging
from pathlib import Path
import subprocess
import sys

import numpy as np
from scipy.interpolate import PchipInterpolator

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import kodachrome64_tone_reference as tone
from tools import raw_baseline_reference as baseline
from tools import research_storage
from tools.character_foundation_reference import ColorMetrology
from tools.clipped_highlight_reference import digest, load_crop, panel
from tools.film_character_reference import verify_character, write_png
from tools.halation_reference import save_json
from tools.tone_readout_reference import prune_proxies

LOG = logging.getLogger("k64-color")
NAMES = ("tone", "palette", "depth", "full")
CASES = {**tone.CASES, "boat": "8860123883.nef"}
PLACEMENTS = {**tone.REVIEW_EV, "boat": 2.}
LAB_MATRIX = np.array([[.2104542553,.7936177850,-.0040720468],
    [1.9779984951,-2.4285922050,.4505937099],[.0259040371,.7827717612,-.8086757983]])
LMS_MATRIX = (np.array([[.4122214708,.5363325363,.0514459929],
    [.2119034982,.6806995451,.1073969566],[.0883024619,.2817188376,.6299787005]])
    @ np.array([[3.2404542,-1.5371385,-.4985314],[-.9692660,1.8760108,.0415560],
                [.0556434,-.2040259,1.0572252]])
    @ np.array([[.9555766,-.0230393,.0631636],[-.0282895,1.0099416,.0210077],
                [.0122982,-.0204830,1.3299098]]) @ baseline.PROPHOTO_TO_PCS)


def to_lab(rgb):
    return np.cbrt(np.asarray(rgb) @ LMS_MATRIX.T) @ LAB_MATRIX.T


def from_lab(lab):
    return (np.asarray(lab) @ np.linalg.inv(LAB_MATRIX).T) ** 3 @ np.linalg.inv(LMS_MATRIX).T


def swatches(coordinates):
    coords = np.asarray(coordinates, float)
    if (coords.ndim != 2 or coords.shape[1] != 3 or not len(coords)
            or not np.isfinite(coords).all() or np.any(np.abs(coords[:,0]) > 16)
            or np.any((coords[:,1] < 0) | (coords[:,1] > .6))):
        raise ValueError("Expected finite [EV, relative chroma, hue] samples")
    angle = np.deg2rad(coords[:,2])
    rgb = from_lab(np.column_stack([np.ones(len(coords)), coords[:,1]*np.cos(angle), coords[:,1]*np.sin(angle)]))
    y = rgb @ baseline.PROPHOTO_TO_PCS[1]
    if np.any(y <= 0):
        raise ValueError("Swatch direction has nonpositive Y")
    return (rgb * (.18*np.exp2(coords[:,0])/y)[:,None]).astype(np.float32)


def atlas_coordinates():
    points = set()
    for ev in (-4.,-2.,0.,2.,4.):
        points.add((ev,0.,0.))
        for h in range(0,360,5):
            for r in (.01,.02,.03,.08,.16,.30,.60):
                points.add((ev,r,float(h)))
        for h in range(0,360,15):
            for r in np.linspace(.02,.60,30):
                points.add((ev,round(float(r),8),float(h)))
    for ev in np.linspace(-4,4,33):
        for h in range(0,360,15):
            for r in (.08,.16,.30,.60):
                points.add((float(ev),r,float(h)))
    return sorted(points)


def native_samples(samples):
    values = np.asarray(samples, np.float32)
    if (values.ndim != 2 or values.shape[1] != 3 or not 1 <= len(values) <= 20000
            or not np.isfinite(values).all() or np.max(np.abs(values)) > 1e20):
        raise ValueError("Invalid native sample payload")
    request = {"schema":"dfee.k64-color-samples.v1", "samples":values.tolist()}
    result = subprocess.run([str(tone.EXE), "--color-samples"], input=json.dumps(request),
                            capture_output=True, text=True, check=True)
    data = json.loads(result.stdout)
    if (data.get("schema") != "dfee.k64-color-controls.v1" or set(data["rows"]) != set(NAMES)
            or set(data["profiles"]) != set(NAMES) or data["app_changed"] is not False
            or data["stock_calibrated"] is not False):
        raise ValueError("Unexpected native color contract")
    for name in NAMES:
        if len(data["rows"][name]) != len(values):
            raise ValueError("Native sample count mismatch")
        for row, source in zip(data["rows"][name],values,strict=True):
            if not np.array_equal(row["input"],source) or not np.array_equal(row["exposed"],source):
                raise ValueError("Native sample identity/exposure mismatch")
    return data


def chroma_curve(knots, values):
    if not knots:
        return np.asarray(values).copy()
    k = np.asarray(knots)
    curve = PchipInterpolator(k[:,0],k[:,1],extrapolate=False)
    x = np.asarray(values)
    result = curve(np.clip(x,k[0,0],k[-1,0]))
    return np.where(x > k[-1,0], k[-1,1]+(x-k[-1,0])*curve.derivative()(k[-1,0]),result)


def replay(rows, profile):
    rgb = np.array([r["input"] for r in rows])
    lab = to_lab(rgb)
    y = rgb @ baseline.PROPHOTO_TO_PCS[1]
    valid = (y > 0) & (lab[:,0] > 0)
    ev = np.log2(np.maximum(y,1e-30)/.18)
    mapped, _ = tone.reference_curve(profile["tone_ev_curve"],ev)
    lab[valid] *= np.exp2((mapped[valid]-ev[valid])/3)[:,None]
    stages = {"toned":from_lab(lab)}
    # Native analyzer uses float intermediates; check its selection independently,
    # then use those recorded weights to isolate the color-operator replay.
    weights = np.array([r["weights"] for r in rows],float)
    reliability = np.array([r["reliability"] for r in rows])
    hue = np.array([r["hue"] for r in rows])
    original_lab = to_lab(rgb)
    r = np.hypot(original_lab[:,1],original_lab[:,2])/np.maximum(original_lab[:,0],1e-6)
    expected_reliability = np.where(valid & (original_lab[:,0] >= .01),np.clip((r-.025)/.025,0,1),0)
    if np.max(np.abs(reliability-expected_reliability)) > 5e-4:
        raise ValueError("Analyzer reliability differs from independent coordinates")
    eligible = valid & (r > .03)
    angles = np.arctan2(original_lab[:,2],original_lab[:,1])
    if np.any(np.abs(np.angle(np.exp(1j*(hue[eligible]-angles[eligible])))) > 1e-3):
        raise ValueError("Analyzer hue differs from independent coordinates")
    centers = np.array([-4.5,-3,-1.5,0,1.5,3,4.5])
    w = np.exp(-(ev[:,None]-centers)**2/(2*.85**2))
    w[ev <= -4.5,0] = 1
    w[ev >= 4.5,6] = 1
    expected_weights = np.column_stack([w[:,0]+w[:,1]+w[:,2]*.5,
        w[:,2]*.5+w[:,3]+w[:,4]*.5,w[:,4]*.5+w[:,5]+w[:,6]])/w.sum(axis=1)[:,None]
    if np.max(np.abs(weights[valid]-expected_weights[valid])) > 3e-6:
        raise ValueError("Analyzer exposure weights changed")
    weights /= np.maximum(weights.sum(axis=1)[:,None],1e-30)
    kernel = np.exp(4*(np.cos(hue[:,None]-np.arange(12)*np.pi/6)-1))
    kernel /= kernel.sum(axis=1)[:,None]
    zones = profile["zones_shadow_mid_highlight"]
    gains = np.array([z["hue_chroma_gain"] for z in zones])
    shifts = np.array([z["hue_shift_degrees"] for z in zones])
    depths = np.array([z["hue_lightness_ev"] for z in zones])
    gain = np.sum(weights*(1+reliability[:,None]*(kernel@(gains-1).T)),axis=1)
    rotation = np.sum(weights*(kernel@shifts.T),axis=1)*reliability*np.pi/180
    depth = np.sum(weights*(kernel@depths.T),axis=1)*reliability
    relative = np.hypot(lab[:,1],lab[:,2])*gain/np.maximum(lab[:,0],1e-30)
    adjusted = sum(weights[:,z]*chroma_curve(zones[z]["relative_chroma_curve"],relative) for z in range(3))
    angle = np.arctan2(lab[:,2],lab[:,1])+rotation
    lab[:,1] = adjusted*lab[:,0]*np.cos(angle)
    lab[:,2] = adjusted*lab[:,0]*np.sin(angle)
    stages["chroma_mapped"] = from_lab(lab)
    lab[:,0] *= np.exp2(depth/3)
    stages["density_mapped"] = from_lab(lab)
    stages["output"] = stages["density_mapped"].astype(np.float32).astype(float)
    for name in stages:
        stages[name][~valid] = rgb[~valid]
    return stages


def verify_profiles(profiles):
    target = json.loads(tone.TARGET.read_text())["proposal"]["knots"]
    expected_ids = {n:f"authored:kodachrome64-{n}.v1" for n in NAMES}
    expected_ids["full"] = "authored:kodachrome64-character.v1"
    full = profiles["full"]
    for name,p in profiles.items():
        if p["id"] != expected_ids[name] or p["tone_ev_curve"] != target or p["enabled"] is not True:
            raise ValueError("K64 profile identity/tone mismatch")
        for index,z in enumerate(p["zones_shadow_mid_highlight"]):
            if z["cast_per_lightness"] != [0,0] or z["chroma_gain"] != 1 or z["compression_strength"] != 0:
                raise ValueError("Hidden cast/gain or double compression")
            expected = json.loads(json.dumps(full["zones_shadow_mid_highlight"][index]))
            if name in ("tone","palette"):
                expected["hue_lightness_ev"] = [0]*12
            if name in ("tone","depth"):
                expected.update(hue_chroma_gain=[1]*12,hue_shift_degrees=[0]*12,relative_chroma_curve=[])
            if z != expected:
                raise ValueError("Color ablation changed unrelated controls")


def analyze(data, coordinates, view):
    verify_profiles(data["profiles"])
    metrology = ColorMetrology()
    matrix = np.array(metrology.provenance["scene_to_XYZ_D65"])
    def measure(rgb):
        return metrology.colour.XYZ_to_Oklab(np.asarray(rgb)@matrix.T)
    checks, errors = [], {}
    measured = {}
    for name in NAMES:
        rows = data["rows"][name]
        reference = replay(rows,data["profiles"][name])
        errors[name] = {}
        for stage,expected in reference.items():
            actual = np.array([r[stage] for r in rows])
            error = float(np.max(np.abs(actual-expected)/np.maximum(1,np.abs(expected))))
            errors[name][stage] = error
            if not np.isfinite(actual).all() or error > 5e-6:
                raise ValueError(f"Independent native replay failed: {name}/{stage}: {error}")
        measured[name] = {stage:measure([r[stage] for r in rows])
                          for stage in ("input","toned","chroma_mapped","density_mapped","output")}
    lab_in = measured["full"]["input"]
    lab = measured["full"]["output"]
    chroma = lambda v:np.hypot(v[:,1],v[:,2])
    ri = chroma(lab_in)/lab_in[:,0]
    ro = chroma(lab)/lab[:,0]
    gain = ro/np.maximum(ri,1e-30)
    shift = np.rad2deg(np.angle(np.exp(1j*(np.arctan2(lab[:,2],lab[:,1])-np.arctan2(lab_in[:,2],lab_in[:,1])))))
    depth = 3*np.log2(measured["full"]["density_mapped"][:,0]/measured["full"]["chroma_mapped"][:,0])
    lookup = {tuple(c):i for i,c in enumerate(coordinates)}
    def check(kind,passed,**details):
        checks.append({"kind":kind,"passed":bool(passed),**details})
    windows = (((30,45,60,75),(.03,.08),(.90,1.12),(-3,3)),
        ((15,30),(.16,.30),(1.08,1.40),(-5,5)),((45,60),(.16,.30),(1.02,1.28),(-4,4)),
        ((90,105),(.16,.30),(1.05,1.35),(-5,5)),((120,135,150),(.16,.30),(1,1.30),(-6,3)),
        ((180,195,210),(.16,.30),(1.02,1.35),(-6,6)),((240,255,270),(.16,.30),(1.05,1.40),(-8,3)),
        ((285,300),(.16,.30),(.95,1.25),(-5,5)),((315,330,345),(.16,.30),(1,1.30),(-5,5)))
    for hues,rs,gs,hs in windows:
        for h in hues:
            for r in rs:
                i = lookup[0.,r,float(h)]
                check("nominal",gs[0]<=gain[i]<=gs[1] and hs[0]<=shift[i]<=hs[1],
                      h=h,r=r,gain=float(gain[i]),shift=float(shift[i]),gain_window=gs,hue_window=hs)
                limit = .08 if r <= .08 else .30 if h in (15,30) else .25 if h in (120,135,150) else .35 if 180<=h<=270 else .15
                check("depth",-limit<=depth[i]<=1e-6 if r>.08 else abs(depth[i])<=limit,
                      h=h,r=r,ev=float(depth[i]),limit=limit)
    for ev in (-4.,-2.,0.,2.,4.):
        for h in range(0,360,15):
            indices = [lookup[ev,round(float(r),8),float(h)] for r in np.linspace(.02,.60,30)]
            check("monotone_chroma",np.min(np.diff(ro[indices]))>0 and np.min(np.diff(chroma(lab)[indices]))>0,ev=ev,h=h)
            i = lookup[ev,.60,float(h)]
            check("extreme_gain",gain[i]<1.15,ev=ev,h=h,gain=float(gain[i]))
            if ev in (-4.,4.):
                i = lookup[ev,.30,float(h)]
                check("tail_gain",.70<=gain[i]<=1.50,ev=ev,h=h,gain=float(gain[i]))
        for r in (.08,.16,.30,.60):
            indices = [lookup[ev,r,float(h)] for h in range(0,360,5)]
            angles = np.rad2deg(np.arctan2(lab[indices,2],lab[indices,1]))
            steps = (np.roll(angles,-1)-angles+180)%360-180
            check("hue_progression",steps.min()>0,ev=ev,r=r,minimum_degrees=float(steps.min()))
    for h in (15,135,195,255,315):
        a,b,c = [ro[lookup[0.,r,float(h)]] for r in (.08,.30,.60)]
        low,high = (b-a)/.22,(c-b)/.30
        check("compression",0<high<low,h=h,low_slope=float(low),high_slope=float(high))
    for h in range(0,360,15):
        for r in (.08,.16,.30,.60):
            indices = [lookup[float(ev),r,float(h)] for ev in np.linspace(-4,4,33)]
            delta = float(np.max(np.abs(np.diff(shift[indices]))))
            check("exposure_continuity",delta<=2,h=h,r=r,maximum_degrees=delta)
    neutral = [i for i,c in enumerate(coordinates) if c[1]==0]
    drift = float(np.max(np.linalg.norm(lab[neutral,1:]-measured["tone"]["output"][neutral,1:],axis=1)))
    check("neutral_increment",drift<1e-6,maximum=drift)
    indices = [i for i,c in enumerate(coordinates) if c[0] in (-4,-2,0,2,4) and c[1] in (0,.03,.08,.16,.30,.60) and c[2]%15==0]
    compact = [[*coordinates[i],float(gain[i]),float(shift[i]),float(depth[i]),float(lab[i,0]),float(chroma(lab)[i])] for i in indices]
    failed = [c for c in checks if not c["passed"]]
    image = np.zeros((5*6*8,24*8,3),np.float32)
    samples = np.array([r["output"] for r in data["rows"]["full"]],np.float32)
    before = baseline.array_sha256(samples)
    display = view.render(samples.reshape(-1,1,3))[:,0]
    if baseline.array_sha256(samples)!=before:
        raise ValueError("Viewing mutated atlas input")
    for e,ev in enumerate((-4.,-2.,0.,2.,4.)):
        for row,r in enumerate((0,.03,.08,.16,.30,.60)):
            for col,h in enumerate(range(0,360,15)):
                i = lookup[ev,r,float(h) if r else 0.]
                image[(e*6+row)*8:(e*6+row+1)*8,col*8:(col+1)*8] = display[i]
    return {"passed":not failed,"check_count":len(checks),"failures":failed,
            "replay_errors":errors,"neutral_increment":drift,"metrics_columns":["EV","r","h","gain_C_over_L","hue_delta","depth_EV","L","C"],
            "atlas_metrics":compact,"profiles":data["profiles"],"metrology":metrology.provenance},image


def photo(output,case,profiles,view):
    ev = PLACEMENTS[case]
    prior = None
    if case != "boat":
        prior_root = "portra-native-night-20261127" if case=="night" else "portra-native-camera-20261127"
        prior = json.loads((REPO/"test-outputs"/prior_root/case/"technical/report.json").read_text())
        x,y,w,h = prior["regions"][0]
        regions = [[x+(w-128)//2,y+(h-128)//2,128,128]]
    else:
        regions = [[1200,1000,128,128]]
    specs = (("tone","kodachrome64-tone01",0.),("under","kodachrome64-character01",-1.),
             ("full","kodachrome64-character01",0.),("over","kodachrome64-character01",1.))
    LOG.info("%s: decode once; tone/full and -1/0/+1 creative EV; fixed placement %+.1f",case,ev)
    technical = output/"technical"
    _,transport = tone.raw.run_case(Path("E:/new_raws")/CASES[case],technical,"on",regions=regions,
        bounded=True,clip_policy="auto",camera_color="inverse-color-matrix",technical_long_edge=160,
        character={"long_edge":256,"crop_edge":128,"trace_samples":True,"variants":[
            {"id":key,"recipe":recipe,"film_ev":ev+bracket} for key,recipe,bracket in specs]})
    native = json.loads((technical/"report.json").read_text())
    if prior and any(native["scene_input"][k]!=prior["scene_input"][k] for k in ("source_identity","statistics","geometry")):
        raise ValueError("Camera baseline changed during K64 trial")
    images = {}
    for entry in native["character"]:
        key,region = entry["variant"],entry["region"]
        spec = next((s for s in specs if s[0]==key),None)
        if spec is None or region not in ("overview","crop0") or (key,region) in images:
            raise ValueError("Unexpected photo variant/grid")
        expected = profiles["tone" if key=="tone" else "full"]
        if any(entry["profile"][k]!=v for k,v in expected.items()) or entry["film_ev"]!=ev+spec[2] or entry["recipe"]!=spec[1]:
            raise ValueError("Photo changed the atlas profile or exposure")
        image = load_crop(technical,entry["filename"])
        verify_character(entry,native["scene_input"],image)
        images[key,region] = image
    if len(images)!=8:
        raise ValueError("Missing photographic comparison")
    pruned = prune_proxies(technical)
    stats = []
    for region in ("overview","crop0"):
        panels = []
        for key,_,bracket in specs:
            image = images[key,region]
            before = baseline.array_sha256(image)
            shown = view.render(image)
            if baseline.array_sha256(image)!=before:
                raise ValueError("Viewing mutated photographic input")
            panels.append(panel(shown,f"{key} {bracket:+g}EV"))
            stats.append({"variant":key,"region":region,"scene_sha256":before,
                          "display_min":float(shown.min()),"display_max":float(shown.max())})
        write_png(output/f"{region}.png",np.concatenate([np.concatenate(panels[:2],axis=1),np.concatenate(panels[2:],axis=1)]))
    return {"case":case,"source":CASES[case],"placement_ev":ev,"readout_ev":0,"view_ev":0,
            "brackets":[-1,0,1],"seconds":transport["seconds"],"camera_baseline_compared":prior is not None,
            "source_identity":native["scene_input"]["source_identity"],"outputs":stats,"pruned_proxies":pruned,
            "review":"pending","crop_scope":"native_128_not_full_spatial_boundary"}


def run(output,case=None):
    if case is not None and case not in ("flower","portrait","daylight","reflective","night","boat"):
        raise ValueError("Unknown photo case")
    output = research_storage.validate_output(REPO,output)
    native_sha,raw_sha = digest(tone.EXE),digest(tone.raw.EXE)
    coords = atlas_coordinates() if case is None else [(0.,.16,30.)]
    data = native_samples(swatches(coords))
    verify_profiles(data["profiles"])
    view = baseline.AcesView()
    output.mkdir()
    report = {"schema":"dfee.k64-color-reference.v1","status":"running","app_changed":False,
        "stock_calibrated":False,"native_sha256":native_sha,"raw_sha256":raw_sha,
        "runner_sha256":digest(Path(__file__)),"view":view.provenance,
        "target_document_sha256":digest(REPO/"docs/scene-to-film/kodachrome64-color-design-v1.md"),
        "profiles":data["profiles"],"review":"pending"}
    save_json(output/"report.json",report)
    try:
        if case:
            report["photograph"] = photo(output,case,data["profiles"],view)
        else:
            LOG.info("Evaluate %d swatches in four native ablations",len(coords))
            report["atlas"],image = analyze(data,coords,view)
            write_png(output/"atlas.png",image)
            report["sample_count_per_control"] = len(coords)
            report["numerical_decision"] = "pass" if report["atlas"]["passed"] else "revise"
        if digest(tone.EXE)!=native_sha or digest(tone.raw.EXE)!=raw_sha:
            raise ValueError("Native producer changed during trial")
        report["status"] = "complete"
    except Exception:
        report["status"] = "failed"
        LOG.exception("K64 trial failed")
        raise
    finally:
        save_json(output/"report.json",report)
    LOG.info("K64 trial complete: %s",case or report["numerical_decision"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--case",choices=("flower","portrait","daylight","reflective","night","boat"))
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO,format="%(asctime)s %(levelname)s %(message)s")
    run(args.output,args.case)
