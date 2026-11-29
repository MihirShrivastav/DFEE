"""Authored Gold 200 qualification; run through research_storage, not the app."""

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
from tools import gold200_cast_reference as cast
from tools import kodachrome64_color_reference as color
from tools import kodachrome64_finish as finishing
from tools import research_storage
from tools.film_character_reference import verify_character, write_png
from tools.clipped_highlight_reference import digest, load_crop, panel
from tools.halation_reference import save_json
from tools.kodachrome64_shoulder_reference import archive_report
from tools.tone_readout_reference import prune_proxies

baseline, raw = cast.baseline, cast.raw
NAMES = ("identity", "tone", "palette", "cast-off", "full")
RECIPES = {n: "gold200-"+n+"01" for n in NAMES}
V2_NAMES = ("baseline", "cast", "palette", "combined")
V2_RECIPES = {"baseline":"gold200-full01", **{n:"gold200-"+n+"02" for n in V2_NAMES[1:]}}
V3_RECIPES = {"baseline":"gold200-combined02", **{n:"gold200-"+n+"03" for n in V2_NAMES[1:]}}
V4_RECIPES = {"baseline":"gold200-combined03", **{n:"gold200-"+n+"04" for n in V2_NAMES[1:]}}
V5_RECIPES = {"baseline":"gold200-combined04", **{n:"gold200-"+n+"05" for n in V2_NAMES[1:]}}
V6_RECIPES = {"baseline":"gold200-combined05", **{n:"gold200-"+n+"06" for n in V2_NAMES[1:]}}
V7_RECIPES = {"baseline":"gold200-combined06", **{n:"gold200-"+n+"07" for n in V2_NAMES[1:]}}
V8_RECIPES = {"baseline":"gold200-combined07", **{n:"gold200-"+n+"08" for n in V2_NAMES[1:]}}
V9_RECIPES = {"baseline":"gold200-combined08", **{n:"gold200-"+n+"09" for n in V2_NAMES[1:]}}
V10_RECIPES = {"baseline":"gold200-combined09", **{n:"gold200-"+n+"10" for n in V2_NAMES[1:]}}
CASES = {**color.CASES,"camper":"1549597643.nef","forest":"001.ARW"}
PLACEMENTS = {**color.PLACEMENTS,"camper":2.,"forest":2.}
LOG = logging.getLogger("gold200-reference")
# All finish controls are authored appearance choices, not measured film constants.
FINISH = {
    "id": "authored:gold200-finish.v1", "status": "frozen_authored_finish", "seed": 918273,
    "spatial": {"bloom_fraction": .006, "bloom_sigma_mm": .08, "halation_gain": .0003,
        "halation_sigma_mm": .035, "return_color": [1., .15, .03]},
    "grain": {"strength": .22, "size": .28, "roughness": .40, "chroma_strength": .08,
        "target_pgi": 44, "clumpiness": .36, "micro_grit": .18, "layer_correlation": .82,
        "shadow_response": .65, "midtone_response": 1., "highlight_response": .22,
        "underexposure_coarsening": .2, "overexposure_smoothing": .2, "peak_zone": "midtones"},
    "acutance": False, "evidence": "authored readout; PGI control is not measured Kodak granularity"}
ROIS = {"portrait": [[1750,2400,128,128]], "flower": [[2500,1650,128,128]],
    "night": [[3330,260,128,128],[3550,350,128,128]]}


def native_samples(samples, film_ev=0., revision=1):
    values = np.asarray(samples, np.float32)
    if (values.ndim != 2 or values.shape[1] != 3 or not 1 <= len(values) <= 20000
            or not np.isfinite(values).all() or np.max(np.abs(values)) > 1e20
            or type(film_ev) not in (int,float) or not np.isfinite(film_ev) or abs(film_ev) > 16
            or type(revision) is not int or revision not in (1,2,3,4,5,6,7,8,9,10)):
        raise ValueError("Expected finite RGB samples and EV within [-16,16]")
    names = NAMES if revision==1 else V2_NAMES
    result = subprocess.run([str(cast.EXE), "--gold-samples" if revision==1 else f"--gold{revision}-samples"], input=json.dumps({
        "schema": f"dfee.gold200-samples.v{revision}", "samples": values.tolist(), "film_ev": film_ev}),
        text=True, capture_output=True, check=True)
    data = json.loads(result.stdout)
    if (data.get("schema") != f"dfee.gold200-controls.v{revision}" or set(data["profiles"]) != set(names)
            or set(data["rows"]) != set(names) or data["film_ev"] != film_ev
            or data["stock_calibrated"] is not False or data["app_changed"] is not False):
        raise ValueError("Gold native response contract mismatch")
    exposed = (values.astype(float)*2.**film_ev).astype(np.float32)
    for name in names:
        rows = data["rows"][name]
        if (len(rows) != len(values) or not np.array_equal([r["input"] for r in rows], values)
                or not np.array_equal([r["exposed"] for r in rows], exposed)):
            raise ValueError("Gold source identity/exposure changed")
    return data


def replay(rows, profile):
    # Reuse the independent PCHIP/color operator oracle, not another stock's parameters.
    replay_rows = [{**r, "input": r["exposed"]} for r in rows]
    expected = color.replay(replay_rows, profile)
    lab = color.to_lab(expected["density_mapped"])
    valid = np.array([not r["bypass"] for r in rows]) & (lab[:,0] > 0)
    zone_casts = np.array([z["cast_per_lightness"] for z in profile["zones_shadow_mid_highlight"]])
    k = np.array([r["weights"] for r in rows]) @ zone_casts
    knee = profile.get("cast_protection_relative_chroma",0)
    if knee > 0:
        source = color.to_lab([r["exposed"] for r in rows])
        relative = np.hypot(source[:,1],source[:,2])/np.maximum(source[:,0],1e-30)
        k *= (1/(1+(relative/knee)**2))[:,None]
    lab[valid,1:] += lab[valid,:1]*k[valid]
    expected["output"] = color.from_lab(lab).astype(np.float32).astype(float)
    expected["output"][~valid] = np.array([r["exposed"] for r in rows])[~valid]
    # Identity is an exact native bypass rather than a matrix round trip.
    if profile["id"] == "authored:gold200-identity.v1":
        expected = {k:np.array([r["exposed"] for r in rows]) for k in expected}
    return expected


def verify_replay(data):
    errors = {}
    for name in data["profiles"]:
        rows = data["rows"][name]
        errors[name] = {}
        for stage, expected in replay(rows, data["profiles"][name]).items():
            actual = np.asarray([r[stage] for r in rows])
            error = float(np.max(np.abs(actual-expected)/np.maximum(1, np.abs(expected))))
            if not np.isfinite(actual).all() or error > 5e-6:
                raise ValueError(f"Independent Gold stage replay failed: {name}/{stage}: {error}")
            errors[name][stage] = error
    return errors


def numerical(view, output):
    coords = [(float(e), float(c), float(h)) for e in (-4,-2,0,2,4)
        for c in (.03,.08,.16,.30,.60) for h in range(0,360,5)]
    data = native_samples(color.swatches(coords))
    errors = verify_replay(data)
    profiles = data["profiles"]
    # Freeze attribution: cast-off differs ONLY by its id and zeroed cast vectors.
    expected = copy.deepcopy(profiles["full"])
    expected["id"] = profiles["cast-off"]["id"]
    for z in expected["zones_shadow_mid_highlight"]:
        z["cast_per_lightness"] = [0.,0.]
    if expected != profiles["cast-off"]:
        raise ValueError("Cast ablation changed unrelated Gold controls")
    ev = np.arange(-8,5.001,1/32)
    ramp = (.18*np.exp2(ev[:,None])*np.ones((1,3))).astype(np.float32)
    dense = native_samples(ramp)
    verify_replay(dense)
    def viewed_y(rows):
        rgb = np.asarray([r["output"] for r in rows], np.float32).reshape(-1,1,3)
        before = baseline.array_sha256(rgb)
        shown = view.render(rgb)
        if baseline.array_sha256(rgb) != before:
            raise ValueError("View mutated material")
        linear = finishing.grain.decode_srgb(np.clip(shown,0,1))[:,0]
        return linear @ np.array([.2126,.7152,.0722])
    y = viewed_y(dense["rows"]["full"])
    windows = {-3:(.002,.015), -1:(.04,.10), 0:(.13,.18), 1:(.27,.42),
        2:(.48,.66), 3:(.66,.84), 5:(.86,.98)}
    anchors = [{"ev":e,"Y":float(y[np.argmin(abs(ev-e))]),"window":w} for e,w in windows.items()]
    slope = float(np.log2(y[np.argmin(abs(ev-1/32))]/y[np.argmin(abs(ev+1/32))])*16)
    checks = {"neutral_windows":all(a["window"][0] <= a["Y"] <= a["window"][1] for a in anchors),
        "neutral_monotone":bool(np.all(np.diff(y)>0)), "gray_slope":1.15 <= slope <= 1.70}
    rows = dense["rows"]["full"]
    pre = np.array([r["precast_oklab"] for r in rows])
    post = np.array([r["output_oklab"] for r in rows])
    drift = (post[:,1:]-pre[:,1:])/pre[:,:1]
    magnitude = float(np.linalg.norm(drift,axis=1).max())
    rate = float(np.linalg.norm(np.diff(drift,axis=0)*32,axis=1).max())
    checks["cast_bounds"] = magnitude <= .0035 and rate <= .0035
    inp = color.to_lab([r["input"] for r in data["rows"]["cast-off"]])
    out = color.to_lab([r["output"] for r in data["rows"]["cast-off"]])
    rel = lambda lab: np.hypot(lab[:,1],lab[:,2])/lab[:,0]
    gain = rel(out)/rel(inp)
    coord = np.asarray(coords)
    warm = (coord[:,0]==0)&(coord[:,1]<=.08)&(coord[:,2]>=30)&(coord[:,2]<=75)
    checks["low_chroma_warm_gain"] = bool(np.max(gain[warm]) <= 1.35)
    output_hue = np.rad2deg(np.arctan2(out[:,2],out[:,1]))
    hue_steps = np.rad2deg(np.angle(np.exp(1j*np.deg2rad(np.roll(output_hue.reshape(-1,72),-1,axis=1)
        -output_hue.reshape(-1,72)))))
    checks["hue_wrap_no_folds"] = bool(np.min(hue_steps)>0 and np.max(hue_steps)<10)
    source = np.array([[0,0,0],[-1,-1,-1],[-.1,.2,4],[8,.3,.2],[.02,.1,.4]],np.float32)
    stress = native_samples(source)
    for name in NAMES:
        r = stress["rows"][name]
        checks[name+"_signed_hdr_black"] = (r[0]["output"]==[0,0,0] and r[1]["output"]==[-1,-1,-1]
            and np.isfinite([p["output"] for p in r]).all()
            and min(r[2]["output"])<0 and max(r[3]["output"])>1)
    shifted, prescaled = native_samples(source,2.), native_samples(source*4)
    alone = native_samples(source[-1:],2.)
    checks["exposure_equivalence_locality"] = all(
        [r["output"] for r in shifted["rows"][n]] == [r["output"] for r in prescaled["rows"][n]]
        and shifted["rows"][n][-1] == alone["rows"][n][0] for n in NAMES)
    checks["identity_exact"] = np.array_equal([r["output"] for r in data["rows"]["identity"]],color.swatches(coords))
    atlas = []
    for name in ("identity","tone","full"):
        pixels = np.asarray([r["output"] for r in data["rows"][name]],np.float32)
        shown = view.render(pixels.reshape(-1,1,3))[:,0].reshape(25,72,3)
        atlas.append(panel(np.repeat(np.repeat(shown,8,axis=0),8,axis=1),name+" | EV -4,-2,0,+2,+4"))
    write_png(output/"atlas.png",np.concatenate(atlas,axis=0))
    result = {"samples_per_control":len(coords),"profiles":profiles,"replay_errors":errors,
        "neutral_anchors":anchors,"gray_logY_slope":slope,"cast_max_norm":magnitude,"cast_max_rate":rate,
        "low_chroma_warm_max_gain":float(gain[warm].max()),"hue_step_degrees_range":[float(hue_steps.min()),float(hue_steps.max())],
        "checks":{k:bool(v) for k,v in checks.items()},"passed":all(checks.values())}
    save_json(output/"numerical.json",result)
    if not result["passed"]:
        raise ValueError("Gold qualification failed: "+str([k for k,v in checks.items() if not v]))
    return result


def numerical_v2(view, output):
    coords = [(float(e),float(c),float(h)) for e in (-4,-2,0,2,4)
        for c in (.03,.08,.16,.30,.60) for h in range(0,360,5)]
    source = color.swatches(coords)
    data = native_samples(source,revision=2)
    errors = verify_replay(data)
    profiles = data["profiles"]
    checks = {}
    base = native_samples([[.18,.18,.18]])["profiles"]["full"]
    checks["v1_unchanged"] = profiles["baseline"]==base
    for name in V2_NAMES:
        checks[name+"_tone_fixed"] = profiles[name]["tone_ev_curve"]==base["tone_ev_curve"]
        checks[name+"_toned_pixels_exact"] = [r["toned"] for r in data["rows"][name]]==[r["toned"] for r in data["rows"]["baseline"]]
    casts = lambda p: [z["cast_per_lightness"] for z in p["zones_shadow_mid_highlight"]]
    def without_cast(p):
        value = copy.deepcopy(p)
        value.pop("id")
        for z in value["zones_shadow_mid_highlight"]:
            z["cast_per_lightness"] = [0,0]
        return value
    checks["ablation_ownership"] = (without_cast(profiles["cast"])==without_cast(base)
        and without_cast(profiles["palette"])==without_cast(profiles["combined"])
        and casts(profiles["palette"])==casts(base)
        and casts(profiles["cast"])==casts(profiles["combined"]))
    ev = np.arange(-8,5.001,1/32)
    ramp = (.18*np.exp2(ev[:,None])*np.ones((1,3))).astype(np.float32)
    dense = native_samples(ramp,revision=2)
    verify_replay(dense)
    rows = dense["rows"]["combined"]
    pre = np.array([r["precast_oklab"] for r in rows])
    post = np.array([r["output_oklab"] for r in rows])
    drift = (post[:,1:]-pre[:,1:])/pre[:,:1]
    norms = np.linalg.norm(drift,axis=1)
    rate = float(np.linalg.norm(np.diff(drift,axis=0)*32,axis=1).max())
    at = lambda e: int(np.argmin(abs(ev-e)))
    checks["cast_magnitude_rate"] = bool(norms.max()<=.025 and rate<=.015)
    checks["cast_exposure_shape"] = bool(.012<=norms[at(0)]<=.025 and norms[at(-5)]<.003 and norms[at(5)]<.010)
    viewed = {}
    for name in V2_NAMES:
        rgb = np.asarray([r["output"] for r in dense["rows"][name]],np.float32).reshape(-1,1,3)
        before = baseline.array_sha256(rgb)
        viewed[name] = view.render(rgb)
        if baseline.array_sha256(rgb)!=before:
            raise ValueError("V2 viewing mutated material")
    neutral_delta = (viewed["cast"][at(0),0]-viewed["baseline"][at(0),0])*255
    checks["visible_gray_warmth"] = bool(-15<=neutral_delta[2]<=-2 and neutral_delta[0]>0)
    linear = finishing.grain.decode_srgb(np.clip(viewed["combined"],0,1))[:,0]
    y = linear@np.array([.2126,.7152,.0722])
    windows = {-3:(.002,.015),-1:(.04,.10),0:(.13,.18),1:(.27,.42),2:(.48,.66),3:(.66,.84),5:(.86,.98)}
    anchors = [{"ev":e,"Y":float(y[at(e)]),"window":w} for e,w in windows.items()]
    slope = float(np.log2(y[at(1/32)]/y[at(-1/32)])*16)
    checks["neutral_tone_windows"] = all(a["window"][0]<=a["Y"]<=a["window"][1] for a in anchors)
    checks["neutral_monotone_gray_slope"] = bool(np.all(np.diff(y)>0) and 1.15<=slope<=1.70)
    rows = data["rows"]["palette"]
    inp = color.to_lab(source)
    lab = np.array([r["precast_oklab"] for r in rows])
    rel = lambda a: np.hypot(a[:,1],a[:,2])/a[:,0]
    gain = rel(lab)/rel(inp)
    coordinates = np.array(coords)
    lookup = {c:i for i,c in enumerate(coords)}
    targets = {30:(1.20,1.65),90:(1.20,1.65),240:(1.15,1.60)}
    families = [{"hue":h,"gain":float(gain[lookup[(0.,.16,float(h))]]),"window":w} for h,w in targets.items()]
    checks["palette_family_targets"] = all(f["window"][0]<=f["gain"]<=f["window"][1] for f in families)
    warm = (coordinates[:,0]==0)&(coordinates[:,1]<=.08)&(coordinates[:,2]>=30)&(coordinates[:,2]<=75)
    checks["low_chroma_warm_gain"] = bool(gain[warm].max()<=1.30)
    angles = np.arctan2(lab[:,2],lab[:,1]).reshape(-1,72)
    steps = np.rad2deg(np.angle(np.exp(1j*(np.roll(angles,-1,axis=1)-angles))))
    checks["hue_wrap_order"] = bool(steps.min()>0 and steps.max()<10)
    sweep_coords = [(float(e),float(c),float(h)) for e in (-4,0,4)
        for h in range(0,360,30) for c in np.linspace(.02,.6,30)]
    sweeps = native_samples(color.swatches(sweep_coords),revision=2)
    sweep_lab = np.array([r["precast_oklab"] for r in sweeps["rows"]["palette"]])
    cr = rel(sweep_lab).reshape(-1,30)
    checks["ordered_compression"] = bool(np.all(np.diff(cr,axis=1)>0) and np.all(np.diff(cr,axis=1)[:,-1]<np.diff(cr,axis=1)[:,11]))
    stress_source = np.array([[0,0,0],[-1,-1,-1],[-.1,.2,4],[8,.3,.2],[.02,.1,.4]],np.float32)
    stress = native_samples(stress_source,revision=2)
    shifted = native_samples(stress_source,2.,revision=2)
    scaled = native_samples(stress_source*4,revision=2)
    alone = native_samples(stress_source[-1:],2.,revision=2)
    for name in V2_NAMES:
        r = stress["rows"][name]
        checks[name+"_signed_hdr_black"] = (r[0]["output"]==[0,0,0] and r[1]["output"]==[-1,-1,-1]
            and np.isfinite([t["output"] for t in r]).all() and min(r[2]["output"])<0 and max(r[3]["output"])>1)
        checks[name+"_exposure_locality"] = ([t["output"] for t in shifted["rows"][name]]==[t["output"] for t in scaled["rows"][name]]
            and shifted["rows"][name][-1]==alone["rows"][name][0])
    panels = [panel(np.repeat(np.repeat(viewed[n][::8],8,axis=0),256,axis=1),n+" | neutral EV -8..+5") for n in V2_NAMES]
    write_png(output/"neutral-loci.png",np.concatenate(panels,axis=1))
    result = {"profiles":profiles,"checks":{k:bool(v) for k,v in checks.items()},"passed":all(checks.values()),
        "samples_per_control":len(coords),"replay_errors":errors,"neutral_anchors":anchors,"gray_logY_slope":slope,
        "neutral_EV0_delta_RGB_8bit":neutral_delta.tolist(),"cast_max_norm":float(norms.max()),"cast_max_rate":rate,
        "palette_families":families,"low_chroma_warm_max_gain":float(gain[warm].max()),
        "hue_step_range": [float(steps.min()),float(steps.max())]}
    save_json(output/"numerical.json",result)
    if not result["passed"]:
        raise ValueError("Gold v2 targets failed: "+str([k for k,v in checks.items() if not v]))
    return result


def photograph(case, output, view, profiles, mode, revision=1):
    placement = PLACEMENTS[case]
    recipes = {1:RECIPES,2:V2_RECIPES,3:V3_RECIPES,4:V4_RECIPES,5:V5_RECIPES,6:V6_RECIPES,7:V7_RECIPES,8:V8_RECIPES,9:V9_RECIPES,10:V10_RECIPES}[revision]
    visible = ("identity","tone","cast-off","full") if revision==1 else V2_NAMES
    selected = "full" if revision==1 else "combined"
    technical = output/case
    evs = (-2,-1,0,1,2,3) if mode=="brackets" else (0,)
    variants = ([{"id":n,"recipe":recipes[n],"film_ev":placement} for n in visible]
        if mode=="photos" else [{"id":"ev"+str(i),"recipe":recipes[selected],"film_ev":placement+e} for i,e in enumerate(evs)])
    controls = {}
    if mode=="finish":
        variants = [{"id":"base","recipe":recipes[selected],"film_ev":placement}]
    def request(header):
        if mode=="finish":
            controls.update(finishing.spatial(header,FINISH))
            variants.append({"id":"finish","recipe":recipes[selected],"film_ev":placement,"spatial":controls})
        return {"long_edge":512 if mode!="brackets" else 384,"crop_edge":128,
            "trace_samples":True,"trace_crop_samples":True,"variants":variants}
    regions,timing = raw.run_case(Path("E:/new_raws")/CASES[case],technical,"on",bounded=True,
        regions=ROIS.get(case),clip_policy="auto",camera_color="inverse-color-matrix",
        technical_long_edge=32,character=request)
    native = json.loads((technical/"report.json").read_text())
    images, fixed_images, stats = {}, {}, []
    retention = {}
    try:
        for entry in native["character"]:
            name,region = entry["variant"],entry["region"]
            variant = next(v for v in variants if v["id"]==name)
            control = name if mode=="photos" else selected
            if entry["profile"] != profiles[control] or entry["recipe"]!=variant["recipe"]:
                raise ValueError("RAW profile differs from synthetic Gold contract")
            pixels = load_crop(technical,entry["filename"])
            scene = finishing.verify_spatial(entry,native["scene_input"],placement,controls) if name=="finish" else native["scene_input"]
            # The generic verifier recognizes the legacy recipe name, while Gold's
            # explicitly versioned identity has the same exact bypass contract.
            verify_character({**entry,"recipe":"identity"} if control=="identity" else entry,scene,pixels)
            if entry["film_ev"] != (0 if name=="finish" else variant["film_ev"]):
                raise ValueError("Incorrect exposure ownership")
            for t in entry["sample_traces"]:
                x,y = t["proxy_xy"]
                if not np.array_equal(t["output"],pixels[y,x]):
                    raise ValueError("RAW trace/pixel mismatch")
            sample_check = native_samples([t["input"] for t in entry["sample_traces"]],entry["film_ev"],revision)
            replay_rows = sample_check["rows"][control]
            if not np.array_equal([r["output"] for r in replay_rows],[t["output"] for t in entry["sample_traces"]]):
                raise ValueError("Whole-image response differs from isolated pixel response")
            # Brackets include a declared inverse EV readout, not a brightness fit.
            readout_ev = -(variant["film_ev"]-placement) if mode=="brackets" else 0.
            shown = view.render((pixels.astype(float)*2.**readout_ev).astype(np.float32))
            if mode=="brackets":
                fixed_images[name,region] = view.render(pixels)
            if name=="finish":
                shown,evidence = finishing.readout(shown,native["scene_input"],output/(case+"-"+region+"-grain"),
                    FINISH,regions[int(region[4:])][:2] if region.startswith("crop") else None)
            images[name,region] = shown
            stats.append({"variant":name,"region":region,"film_ev":variant["film_ev"]-placement,
                "native_total_ev":variant["film_ev"],"readout_ev":readout_ev,
                "display_range":[float(shown.min()),float(shown.max())],
                "grain":evidence if name=="finish" else None})
        for region in sorted({r for _,r in images}):
            if mode=="photos" and region=="overview" and revision>=3:
                write_png(output/(case+"-candidate.png"),images[selected,region])
            labels = {v["id"]:(f"film {v['film_ev']-placement:+g} / readout {placement-v['film_ev']:+g} EV"
                if mode=="brackets" else v["id"]) for v in variants}
            panels = [panel(images[v["id"],region],labels[v["id"]]) for v in variants]
            columns = 3 if mode=="brackets" else 2
            rows = [np.concatenate(panels[i:i+columns],axis=1) for i in range(0,len(panels),columns)]
            write_png(output/(case+"-"+region+".png"),np.concatenate(rows,axis=0))
            if mode=="brackets":
                panels = [panel(fixed_images[v["id"],region],f"film {v['film_ev']-placement:+g} / readout 0 EV") for v in variants]
                write_png(output/(case+"-"+region+"-fixed.png"),np.concatenate([
                    np.concatenate(panels[i:i+columns],axis=1) for i in range(0,len(panels),columns)],axis=0))
        return {"case":case,"placement_ev":placement,"seconds":timing["seconds"],"source_identity":native["scene_input"]["source_identity"],
            "regions":regions,"outputs":stats,"visual_review":"pending","crop_edge":128,
            "spatial":controls,"finish":FINISH if mode=="finish" else None,"retention":retention}
    finally:
        retention["pruned_proxies"] = prune_proxies(technical)
        retention["native_report_archive"] = archive_report(technical)


def run(output, cases, mode, revision=1):
    if type(revision) is not int or revision not in (1,2,3,4,5,6,7,8,9,10):
        raise ValueError("Gold revision must be 1 through 10")
    if revision>=3 and mode=="numerical":
        raise ValueError("Visual candidates use photos with their neutral ramp")
    if mode not in ("numerical","photos","brackets","finish") or (mode!="numerical" and not cases):
        raise ValueError("Choose a known mode and nonempty photographic cases")
    if len(set(cases))!=len(cases) or any(c not in CASES for c in cases):
        raise ValueError("Choose distinct known cases")
    output = research_storage.validate_output(REPO,output)
    view = baseline.AcesView()
    output.mkdir()
    frozen = {str(p):digest(p) for p in (Path(__file__),cast.EXE,raw.EXE)}
    report = {"schema":"dfee.gold200-reference.v1","status":"running","mode":mode,"revision":revision,
        "evidence":"authored_appearance_not_measured_stock","app_changed":False,"view":view.provenance,
        "producer_sha256":frozen,"cases":[],"visual_review":"pending"}
    try:
        if revision>=3:
            ev = np.linspace(-6,5,353)
            ramp = native_samples(.18*np.exp2(ev[:,None])*np.ones((1,3)),revision=revision)
            verify_replay(ramp)
            panels = []
            for name in V2_NAMES:
                pixels = np.asarray([r["output"] for r in ramp["rows"][name]],np.float32)[None,:,:]
                shown = view.render(pixels)
                panels.append(panel(np.repeat(shown,80,axis=0),name+" | EV -6..+5"))
            write_png(output/"neutral-ramp.png",np.concatenate(panels,axis=0))
            save_json(output/"neutral-ramp.json",{"ev":ev.tolist(),"profiles":ramp["profiles"],
                "rows":ramp["rows"],"interpretation":"authored crossover, not measured film chemistry"})
        if mode=="numerical":
            report["numerical"] = numerical(view,output) if revision==1 else numerical_v2(view,output)
        else:
            profiles = native_samples([[.18,.18,.18]],revision=revision)["profiles"]
            for case in cases:
                LOG.info("Gold %s: %s",mode,case)
                report["cases"].append(photograph(case,output,view,profiles,mode,revision))
                save_json(output/"report.json",report)
        if frozen != {p:digest(Path(p)) for p in frozen}:
            raise ValueError("Gold producer changed during qualification")
        report["status"] = "complete"
    except Exception as error:
        report.update(status="failed",error=str(error))
        # Decode failures can occur before photograph's local cleanup begins.
        report["failure_cleanup"] = []
        for case in cases:
            technical = output/case
            if technical.is_dir() and not research_storage.is_link(technical):
                record = {"case":case,"pruned_proxies":prune_proxies(technical)}
                if (technical/"report.json").is_file():
                    record["native_report_archive"] = archive_report(technical)
                report["failure_cleanup"].append(record)
        raise
    finally:
        save_json(output/"report.json",report)


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--mode",choices=("numerical","photos","brackets","finish"),default="numerical")
    parser.add_argument("--revision",type=int,choices=(1,2,3,4,5,6,7,8,9,10),default=1)
    parser.add_argument("--cases",nargs="*",choices=tuple(CASES),default=None)
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO,format="%(asctime)s %(levelname)s %(message)s")
    run(args.output,args.cases if args.cases is not None else list(color.CASES),args.mode,args.revision)
