"""Matched Portra 800 / K64 tone-color comparison, without spatial effects."""

import argparse
import gzip
import json
import logging
from pathlib import Path
import sys

import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0,str(REPO))
from tools import kodachrome64_palette_reference as k64
from tools import research_storage
from tools.halation_reference import save_json

color,helpers = k64.color,k64.shoulder
LOG = logging.getLogger("stock-pair")
RECIPES = {"portra":"finished-tone01","k64":"kodachrome64-character02"}
CASES = ("portrait","flower","reflective","night")
PORTRA_REFERENCE = REPO/"test-outputs/finished-tone-five-20261127/portrait/technical/report.json"
K64_REFERENCE = REPO/"test-outputs/k64-palette2-20261129/portrait/report.json.gz"


def validate_records(records,profiles,ev):
    if set(records)!=set(RECIPES):
        raise ValueError("Missing or duplicated stock comparison arm")
    for key,recipe in RECIPES.items():
        entry = records[key]
        if entry["recipe"]!=recipe or entry["film_ev"]!=ev or entry["profile"]!=profiles[key]:
            raise ValueError("Stock profile or exposure changed")
        if len(entry.get("sample_traces",[]))!=9:
            raise ValueError("Expected nine native sample traces")
    for a,b in zip(records["portra"]["sample_traces"],records["k64"]["sample_traces"],strict=True):
        if any(a[k]!=b[k] for k in ("input","exposed","proxy_xy")):
            raise ValueError("Stock arms do not share scene samples and exposure")
        if not np.allclose(a["exposed"],np.asarray(a["input"])*2.**ev,rtol=1e-12,atol=1e-12):
            raise ValueError("Unexpected scene exposure scaling")


def run(output,cases):
    if not cases or len(set(cases))!=len(cases) or any(c not in CASES for c in cases):
        raise ValueError("Select unique supported comparison cases")
    output = research_storage.validate_output(REPO,output)
    prior = json.loads(PORTRA_REFERENCE.read_text())
    candidates = [r["profile"] for r in prior["character"] if r["recipe"]==RECIPES["portra"]]
    if not candidates or any(p!=candidates[0] for p in candidates):
        raise ValueError("Accepted Portra reference missing or inconsistent")
    retained = json.loads(gzip.decompress(K64_REFERENCE.read_bytes()))
    profiles = {"portra":candidates[0],"k64":next(r["profile"] for r in retained["character"]
        if r["recipe"]==RECIPES["k64"])}
    sampled = k64.native_samples([[.18,.18,.18]])["profiles"]["candidate"]
    if any(profiles["k64"][k]!=v for k,v in sampled.items()):
        raise ValueError("Retained K64 differs from current versioned controls")
    paths = (Path(__file__),color.tone.raw.EXE,k64.PARAMS,PORTRA_REFERENCE,K64_REFERENCE)
    frozen = {str(p):helpers.digest(p) for p in paths}
    view = color.baseline.AcesView()
    output.mkdir()
    report = {"schema":"dfee.stock-pair-reference.v1","status":"running","app_changed":False,
        "profiles":profiles,"producer_sha256":frozen,"view":view.provenance,
        "comparison":"same technical decode, early exposure, geometry and ACES; no brightness matching",
        "effects":{"grain":False,"halation":False,"bloom":False,"acutance":False},"cases":[]}
    try:
        for case in cases:
            ev = color.PLACEMENTS[case]
            x,y,_,_ = k64.body.ROIS[case]
            box = [x-32,y-32,192,192]
            technical = output/case
            LOG.info("%s: one decode, both stocks %+g EV, overview 640, native crop %s",case,ev,box)
            _,transport = color.tone.raw.run_case(Path("E:/new_raws")/color.CASES[case],technical,"on",
                bounded=True,clip_policy="auto",camera_color="inverse-color-matrix",technical_long_edge=32,
                regions=[box],character={"long_edge":640,"crop_edge":192,"trace_samples":True,
                    "trace_crop_samples":True,"variants":[{"id":key,"recipe":recipe,"film_ev":ev}
                        for key,recipe in RECIPES.items()]})
            native = json.loads((technical/"report.json").read_text())
            images,checks = {},[]
            for region in ("overview","crop0"):
                entries = [e for e in native["character"] if e["region"]==region]
                records = {e["variant"]:e for e in entries}
                if len(entries)!=len(records):
                    raise ValueError("Duplicated comparison records")
                validate_records(records,profiles,ev)
                panels = []
                shape = None
                for key,label in (("portra","Portra 800"),("k64","Kodachrome 64")):
                    entry = records[key]
                    scene = helpers.load_crop(technical,entry["filename"])
                    helpers.verify_character(entry,native["scene_input"],scene)
                    if shape is not None and scene.shape!=shape:
                        raise ValueError("Stocks have different image geometry")
                    shape = scene.shape
                    before = color.baseline.array_sha256(scene)
                    for trace in entry["sample_traces"]:
                        px,py = trace["proxy_xy"]
                        if not np.array_equal(trace["output"],scene[py,px]):
                            raise ValueError("Trace output differs from pixels")
                    display = view.render(scene)
                    if before!=color.baseline.array_sha256(scene):
                        raise ValueError("View mutated scene")
                    caption = label if region=="crop0" else f"{label} | input {ev:+g} EV"
                    panels.append(helpers.panel(display,caption))
                    checks.append({"region":region,"stock":key,"shape":list(shape),"scene_sha256":before})
                images[region] = np.concatenate(panels,axis=1)
            pruned = helpers.prune_proxies(technical)
            archived = helpers.archive_report(technical)
            for region,image in images.items():
                helpers.write_png(output/f"{case}-{region}.png",image)
            report["cases"].append({"id":case,"source_identity":native["scene_input"]["source_identity"],
                "input_ev":ev,"view_ev":0,"readout_ev":0,"crop_xywh":box,"checks":checks,
                "pruned_proxies":pruned,"native_archive":archived,"decode_seconds":transport["seconds"],
                "visual_review":"pending"})
            save_json(output/"report.json",report)
        if frozen!={p:helpers.digest(Path(p)) for p in frozen}:
            raise ValueError("Comparison producers changed")
        report["status"] = "complete"
    except Exception:
        report["status"] = "failed"
        LOG.exception("Stock comparison failed")
        raise
    finally:
        save_json(output/"report.json",report)


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",required=True,type=Path)
    parser.add_argument("--cases",nargs="+",choices=CASES,default=list(CASES))
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO,format="%(asctime)s %(levelname)s %(message)s")
    run(args.output,args.cases)
