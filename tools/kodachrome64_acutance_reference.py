"""Guarded v2-frozen readout-detail evaluation; no native/app acutance promotion."""

import argparse
from dataclasses import asdict, replace
import gzip
import json
import logging
from pathlib import Path
import sys

import cv2
import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0,str(REPO))
from tools import readout_acutance_reference as detail
from tools import kodachrome64_palette_reference as palette
from tools import research_storage
from tools.halation_reference import save_json

shoulder,color = palette.shoulder,palette.color
CONFIG = REPO/"docs/scene-to-film/kodachrome64-acutance-study-v1.json"
LOG = logging.getLogger("k64-acutance")
CASES = {
    "studio":("portrait",1.,((.25,.35),(.60,.40))),
    "sunlit":("3183888274",2.,((.38,.76),(.44,.40))),
    "foliage":("6757255219",2.,((.72,.22),(.43,.56))),
    "night":("night",1.,((.30,.30),(.70,.12)))}


def controls():
    manifest = json.loads(CONFIG.read_text())
    if (manifest["schema"]!="dfee.k64-acutance-study.v1" or manifest["profile"]!="authored:kodachrome64-character.v2"
            or manifest["arms"]!=["off","gaussian","guided"]):
        raise ValueError("Unexpected acutance experiment manifest")
    result = [detail.Controls(method=name,**manifest["controls"]) for name in manifest["arms"]]
    for config in result:
        config.validate()
    return result,manifest


def gray(y):
    return np.repeat(np.asarray(y,np.float32)[:,:,None],3,axis=2)


def synthetic(configs,manifest):
    h,w = 128,256
    x = np.arange(w)
    rng = np.random.default_rng(6401)
    step = np.tile(np.where(x<w//2,.1,.6),(h,1)).astype(np.float32)
    fixtures = {
        "constant":gray(np.full((h,w),.18)),
        "step":gray(step),
        "blurred":gray(cv2.GaussianBlur(step,(0,0),5.)),
        "noise":gray(.18+rng.normal(0,.002,(h,w))),
        "shadow-noise":gray(.002+rng.normal(0,.0002,(h,w))),
        "detail":gray(np.tile(.18+.025*np.sin(2*np.pi*x/8),(h,1))),
        "ramp":gray(np.tile(np.linspace(0,1,w),(h,1)))}
    impulse = np.full((h,w),.18,np.float32)
    impulse[h//2,w//2] = .7
    fixtures["impulse"] = gray(impulse)
    fixtures["color"] = fixtures["detail"]*np.array([.05,1.,.5],np.float32)
    yy,xx = np.indices((h,w))
    coverage = np.clip(xx-w/2+(yy-h/2)/4+.5,0,1)
    fixtures["slanted-edge"] = gray(.1+.5*coverage)
    fixtures["weak-step"] = gray(np.tile(np.where(x<w//2,.18,.20),(h,1)))
    frequencies = (4,8,16,32,64)
    for period in frequencies:
        fixtures[f"sine-{period}"] = gray(np.tile(.18+.025*np.sin(2*np.pi*x/period),(h,1)))
    metrics,checks,panels = {},[],[]
    gates = manifest["synthetic_gates"]
    def check(name,passed,**values):
        checks.append({"name":name,"passed":bool(passed),**values})
    for name,source in fixtures.items():
        before = source.copy()
        images,response = detail.evaluate(source,configs)
        check(name+"-immutable",np.array_equal(source,before))
        check(name+"-off-exact",np.array_equal(images[0],source))
        row = []
        stats = {}
        for config,image,report in zip(configs,images,response["reports"],strict=True):
            y = image.astype(np.float64)@detail.Y_WEIGHTS
            original_y = source.astype(np.float64)@detail.Y_WEIGHTS
            stats[config.method] = {"minimum_Y":float(y.min()),"maximum_Y":float(y.max()),
                "std_Y":float(y.std()),"max_delta_Y":float(np.max(np.abs(y-original_y))),
                "worker":report}
            check(name+"-bounded-"+config.method,np.isfinite(image).all() and image.min()>=0 and image.max()<=1)
            shown = np.where(image<=.0031308,12.92*image,1.055*image**(1/2.4)-.055).astype(np.float32)
            row.append(shoulder.panel(shown,name+" / "+config.method))
        if name=="constant":
            check("constant-active-exact",all(np.array_equal(v,source) for v in images))
        elif name in ("step","weak-step","slanted-edge"):
            lo,hi = float(original_y.min()),float(original_y.max())
            for method in ("gaussian","guided"):
                stats[method]["overshoot_fraction"] = max(0.,stats[method]["maximum_Y"]-hi,lo-stats[method]["minimum_Y"])/(hi-lo)
            check("guided-"+name+"-overshoot",stats["guided"]["overshoot_fraction"]<=gates["guided_step_overshoot_fraction"])
        elif name in ("noise","shadow-noise"):
            for method in ("gaussian","guided"):
                stats[method]["noise_std_ratio"] = stats[method]["std_Y"]/stats["off"]["std_Y"]
            check("guided-"+name,stats["guided"]["noise_std_ratio"]<=gates["guided_noise_std_ratio_max"])
        elif name=="blurred":
            check("guided-blurred-edge",stats["guided"]["max_delta_Y"]<=gates["guided_blurred_edge_max_delta_Y"])
        elif name=="detail":
            gain = stats["guided"]["std_Y"]/stats["off"]["std_Y"]
            check("guided-resolved-detail-gain",1.03<=gain<=1.4,gain=gain)
        elif name=="color":
            source_sum = source.sum(axis=2,keepdims=True)
            normalized = source/source_sum
            delta = max(float(np.max(np.abs(image/image.sum(axis=2,keepdims=True)-normalized))) for image in images)
            check("chromaticity",delta<=3e-7,maximum=delta)
        if name.startswith("sine-"):
            for image,config in zip(images,configs,strict=True):
                stats[config.method]["interior_std_gain"] = float(
                    (image.astype(np.float64)@detail.Y_WEIGHTS)[:,16:-16].std()/original_y[:,16:-16].std())
            check(name+"-bounded-gain",.999<=stats["guided"]["interior_std_gain"]<=1.4)
        if name in ("step","weak-step","slanted-edge","blurred","impulse","ramp"):
            for image,config in zip(images,configs,strict=True):
                profile_y = (image.astype(np.float64)@detail.Y_WEIGHTS)[h//2]
                delta = profile_y-original_y[h//2]
                affected = np.flatnonzero(np.abs(delta)>1e-6)
                stats[config.method]["center_profile_Y"] = profile_y.tolist()
                stats[config.method]["negative_gradient_count"] = int((np.diff(profile_y)<-1e-6).sum())
                stats[config.method]["affected_columns"] = affected.tolist()
            if name=="ramp":
                check("guided-ramp-monotonic",stats["guided"]["negative_gradient_count"]==0)
        metrics[name] = stats
        panels.append(np.concatenate(row,axis=1))
    # Finite-neighborhood tile equivalence, not resolution/downsampling parity.
    source = gray(.18+rng.normal(0,.01,(96,128)))
    full,_ = detail.evaluate(source,[configs[2]])
    tiled = np.empty_like(source)
    halo = configs[2].halo()
    for top in (0,48):
        for left in (0,64):
            y0,x0 = max(0,top-halo),max(0,left-halo)
            y1,x1 = min(96,top+48+halo),min(128,left+64+halo)
            tile,_ = detail.evaluate(source[y0:y1,x0:x1],[configs[2]])
            tiled[top:top+48,left:left+64] = tile[0,top-y0:top-y0+48,left-x0:left-x0+64]
    error = float(np.max(np.abs(full[0]-tiled)))
    check("guided-halo-tiles",error<=gates["tile_max_delta_linear"],maximum=error,halo=halo)
    return {"passed":all(c["passed"] for c in checks),"checks":checks,"metrics":metrics,
        "scope":"authored digital fixtures, not measured film MTF"},np.concatenate(panels,axis=0)


def photo(output,case,configs,profile,view):
    key,ev,points = CASES[case]
    if case in ("studio","night"):
        prior_path = REPO/"test-outputs/k64-palette2-20261129"/key/"report.json.gz"
        source = Path("E:/new_raws")/color.CASES[key]
    else:
        prior_path = REPO/"test-outputs/k64-new-raws-final-20261129"/key/"report.json.gz"
        source = Path("E:/new_raws")/(key+(".arw" if case=="sunlit" else ".rw2"))
    prior = json.loads(gzip.decompress(prior_path.read_bytes()))
    geometry = prior["scene_input"]["geometry"]
    w,h = geometry["full_frame_width"],geometry["full_frame_height"]
    regions = [[min(w-384,max(0,round(w*x)-192)),min(h-384,max(0,round(h*y)-192)),384,384] for x,y in points]
    technical = output/case
    LOG.info("%s: one full RAW decode; frozen v2, %+g EV; explicit native crops %s",case,ev,regions)
    _,transport = color.tone.raw.run_case(source,technical,"on",bounded=True,clip_policy="auto",
        camera_color="inverse-color-matrix",technical_long_edge=32,regions=regions,
        character={"long_edge":768,"crop_edge":384,"trace_samples":True,"trace_crop_samples":True,
            "variants":[{"id":"v2","recipe":"kodachrome64-character02","film_ev":ev}]})
    native = json.loads((technical/"report.json").read_text())
    for k in ("source_identity","statistics","geometry"):
        if native["scene_input"][k]!=prior["scene_input"][k]:
            raise ValueError("Acutance trial changed technical camera input")
    buffers = {}
    for entry in native["character"]:
        if (entry["variant"]!="v2" or entry["recipe"]!="kodachrome64-character02" or entry["film_ev"]!=ev
                or entry["region"] not in ("overview","crop0","crop1") or entry["region"] in buffers
                or any(entry["profile"][k]!=v for k,v in profile.items())):
            raise ValueError("Acutance trial changed local character/grid")
        pixels = shoulder.load_crop(technical,entry["filename"])
        shoulder.verify_character(entry,native["scene_input"],pixels)
        if len(entry.get("sample_traces",[]))!=9:
            raise ValueError("Missing character pixel traces")
        for trace in entry["sample_traces"]:
            x,y = trace["proxy_xy"]
            if not np.array_equal(trace["output"],pixels[y,x]):
                raise ValueError("Character trace/pixel mismatch")
            shoulder.audit.validate_trace(trace,entry["profile"],ev)
        buffers[entry["region"]] = pixels
    if len(buffers)!=3:
        raise ValueError("Missing overview/native crops")
    pruned = shoulder.prune_proxies(technical)
    archived = shoulder.archive_report(technical)
    reports = []
    for region,scene in buffers.items():
        before = color.baseline.array_sha256(scene)
        encoded = view.render(scene)
        images,worker = detail.apply_readout(encoded,configs)
        if not np.array_equal(images[0],encoded) or before!=color.baseline.array_sha256(scene):
            raise ValueError("Off/immutable scene contract failed")
        shoulder.write_png(output/f"{case}-{region}.png",np.concatenate([
            shoulder.panel(image,c.method) for image,c in zip(images,configs,strict=True)],axis=1))
        reports.append({"region":region,"shape":list(scene.shape),"scene_sha256":before,
            "off_encoded_sha256":color.baseline.array_sha256(encoded),"worker":worker})
    return {"case":case,"source":str(source),"source_identity":native["scene_input"]["source_identity"],
        "film_ev":ev,"view_ev":0,"regions":regions,"decode_seconds":transport["seconds"],
        "pruned_proxies":pruned,"native_report_archive":archived,"outputs":reports,
        "scope":"output-grid readout experiment; native crops 384, overview 768; no source-scale parity claim",
        "visual_review":"pending"}


def run(output,photos=False):
    configs,manifest = controls()
    output = research_storage.validate_output(REPO,output)
    runtime = detail.dependency.verify()
    paths = (Path(__file__),Path(detail.__file__),CONFIG,color.tone.raw.EXE,palette.PARAMS,
             detail.dependency.TARGET/"installation.json")
    frozen = {str(p):shoulder.digest(p) for p in paths}
    output.mkdir()
    report = {"schema":"dfee.k64-acutance-reference.v1","status":"running","app_changed":False,
        "stock_calibrated":False,"manifest":manifest,"runtime":runtime,"producer_sha256":frozen,
        "photographs":[],"decision":"hold_pending_review"}
    try:
        report["synthetic"],atlas = synthetic(configs,manifest)
        shoulder.write_png(output/"synthetic.png",atlas)
        save_json(output/"report.json",report)
        if not report["synthetic"]["passed"]:
            raise ValueError("Acutance synthetic gate failed; no RAWs launched")
        if photos:
            view = color.baseline.AcesView()
            report["view"] = view.provenance
            profile = palette.native_samples([[.18,.18,.18]])["profiles"]["candidate"]
            for case in CASES:
                report["photographs"].append(photo(output,case,configs,profile,view))
                save_json(output/"report.json",report)
        if frozen!={p:shoulder.digest(Path(p)) for p in frozen}:
            raise ValueError("Producer/control changed during evaluation")
        report["status"] = "complete"
    except Exception:
        report["status"] = "failed"
        LOG.exception("Acutance evaluation failed")
        raise
    finally:
        save_json(output/"report.json",report)


def probe(output):
    """Small declared synthetic control grid, never per-photo coefficient fitting."""
    configs,manifest = controls()
    output = research_storage.validate_output(REPO,output)
    output.mkdir()
    rows = []
    for epsilon in (.0004,.0001):
        for threshold in (.004,.006,.008):
            candidate = replace(configs[2],regularization=epsilon,threshold=threshold)
            result,_ = synthetic([configs[0],replace(candidate,method="gaussian"),candidate],manifest)
            rows.append({"controls":asdict(candidate),"passed":result["passed"],
                "failed_checks":[c for c in result["checks"] if not c["passed"]],
                "detail_gain":result["metrics"]["detail"]["guided"]["std_Y"]/result["metrics"]["detail"]["off"]["std_Y"],
                "weak_overshoot":result["metrics"]["weak-step"]["guided"]["overshoot_fraction"]})
            save_json(output/"report.json",{"schema":"dfee.acutance-control-probe.v1","rows":rows,
                "scope":"six predeclared synthetic-only controls; no photo-specific fit"})
    print(json.dumps(rows))


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--photos",action="store_true")
    parser.add_argument("--probe",action="store_true")
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO,format="%(asctime)s %(levelname)s %(message)s")
    if args.probe and args.photos:
        parser.error("Probe is synthetic only")
    probe(args.output) if args.probe else run(args.output,args.photos)
