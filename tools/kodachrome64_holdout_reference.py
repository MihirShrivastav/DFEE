"""Evaluate unseen RAWs with frozen K64 controls; launch through research_storage."""

import argparse
import json
import logging
from pathlib import Path
import sys

import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import kodachrome64_palette_reference as palette
from tools import research_storage
from tools.halation_reference import save_json

shoulder = palette.shoulder
raw = palette.color.tone.raw
LOG = logging.getLogger("k64-holdout")
RECIPES = {"no-film": "identity", "baseline": "kodachrome64-body-mild01",
           "candidate": "kodachrome64-character02"}


def validate_sources(sources, film_ev):
    if type(film_ev) not in (int, float) or not np.isfinite(film_ev) or abs(film_ev) > 16:
        raise ValueError("Film EV must be finite within [-16,16]")
    paths = [Path(p).resolve(strict=True) for p in sources]
    if (not paths or len(set(paths)) != len(paths)
            or len({p.stem.lower() for p in paths}) != len(paths)
            or any(not p.is_file() or p.suffix.lower() not in
                   {".arw", ".nef", ".rw2", ".raf", ".cr2", ".cr3", ".dng"} for p in paths)):
        raise ValueError("Select distinct RAW files with unique stems")
    return paths


def verify_entry(entry, pixels, scene_input, profiles, film_ev, recipes=None):
    recipes = RECIPES if recipes is None else recipes
    name = entry["variant"]
    if (name not in recipes or entry["recipe"] != recipes[name]
            or entry["film_ev"] != film_ev):
        raise ValueError("Holdout changed recipe or exposure")
    if name != "no-film" and any(entry["profile"][k] != v for k, v in profiles[name].items()):
        raise ValueError("Holdout changed frozen profile")
    if name == "no-film" and entry["profile"]["id"] != "authored:control-identity.v1":
        raise ValueError("Unexpected no-film control")
    shoulder.verify_character(entry, scene_input, pixels)
    traces = entry.get("sample_traces", [])
    if len(traces) != 9:
        raise ValueError("Missing holdout pixel traces")
    for trace in traces:
        x, y = trace["proxy_xy"]
        if not np.array_equal(trace["output"], pixels[y, x]):
            raise ValueError("Holdout trace/pixel mismatch")
        shoulder.audit.validate_trace(trace, entry["profile"], film_ev)
        if name == "no-film" and trace["output"] != trace["exposed"]:
            raise ValueError("No-film control altered exposed samples")


def photograph(source, output, profiles, view, film_ev, *, recipes=None, regions=None, columns=None):
    recipes = RECIPES if recipes is None else recipes
    columns = len(recipes) if columns is None else columns
    if (not recipes or any(not isinstance(n,str) or not 1<=len(n)<=40
            or any(c not in "abcdefghijklmnopqrstuvwxyz0123456789-" for c in n) for n in recipes)
            or type(columns) is not int or columns < 1 or len(recipes) % columns
            or set(profiles) != set(recipes)-{"no-film"}):
        raise ValueError("Invalid holdout controls/grid")
    evs = ({name:film_ev for name in recipes} if type(film_ev) in (int,float) else dict(film_ev))
    if (set(evs) != set(recipes) or any(type(v) not in (int,float) or not np.isfinite(v)
            or abs(v)>16 for v in evs.values())):
        raise ValueError("Invalid holdout film exposures")
    technical = output/source.stem
    LOG.info("%s: frozen controls %s", source.name,evs)
    regions, transport = raw.run_case(source, technical, "on", bounded=True,
        clip_policy="auto", camera_color="inverse-color-matrix", technical_long_edge=32,regions=regions,
        character={"long_edge":384, "crop_edge":128, "trace_samples":True,
            "trace_crop_samples":True, "variants":[{"id":name, "recipe":recipe,
                "film_ev":evs[name]} for name, recipe in recipes.items()]})
    native = json.loads((technical/"report.json").read_text())
    images, inputs, summaries = {}, {}, []
    expected_regions = {"overview", *(f"crop{i}" for i in range(min(2,len(regions))))}
    for entry in native["character"]:
        name, region = entry["variant"], entry["region"]
        if region not in expected_regions or (name,region) in images:
            raise ValueError("Unexpected holdout image grid")
        pixels = shoulder.load_crop(technical, entry["filename"])
        verify_entry(entry,pixels,native["scene_input"],profiles,evs[name],recipes)
        source_traces = [t["input"] for t in entry["sample_traces"]]
        if region in inputs and inputs[region] != source_traces:
            raise ValueError("Controls used different scene samples")
        inputs[region] = source_traces
        before = palette.color.baseline.array_sha256(pixels)
        shown = view.render(pixels)
        if before != palette.color.baseline.array_sha256(pixels):
            raise ValueError("View mutated scene samples")
        images[name,region] = shoulder.panel(shown,name)
        summaries.append({"variant":name,"region":region,"scene_sha256":before,
            "display_min":float(shown.min()),"display_max":float(shown.max())})
    if len(images) != len(recipes)*len(expected_regions):
        raise ValueError("Missing holdout images")
    pruned = shoulder.prune_proxies(technical)
    archive = shoulder.archive_report(technical)
    for region in sorted(expected_regions):
        panels = [images[name,region] for name in recipes]
        rows = [np.concatenate(panels[i:i+columns],axis=1) for i in range(0,len(panels),columns)]
        shoulder.write_png(output/f"{source.stem}-{region}.png",
            np.concatenate(rows,axis=0))
    return {"source":str(source),"status":"complete",
        "film_ev":film_ev if type(film_ev) in (int,float) else None,"variant_film_ev":evs,
        "readout_ev":0,"view_ev":0,"seconds":transport["seconds"],
        "source_identity":native["scene_input"]["source_identity"],"regions":regions,
        "crop_note":"See explicit regions; character crop edge 128. Regions larger than 128 are reduced, not native-scale or semantic qualification",
        "outputs":summaries,"pruned_proxies":pruned,"native_report_archive":archive,
        "visual_review":"pending"}


def run(output, sources, film_ev=2.):
    sources = validate_sources(sources,film_ev)
    output = research_storage.validate_output(REPO,output)
    view = palette.color.baseline.AcesView()
    controls = palette.native_samples([[.18,.18,.18]])["profiles"]
    profiles = {name:controls[name] for name in ("baseline","candidate")}
    frozen = {str(p):shoulder.digest(p) for p in (raw.EXE,palette.color.tone.EXE,palette.PARAMS)}
    output.mkdir()
    report = {"schema":"dfee.k64-holdout-reference.v1","status":"running",
        "app_changed":False,"stock_calibrated":False,"film_ev":film_ev,
        "exposure_note":"Declared shared placement, not camera radiometric calibration or per-photo fitting",
        "view":view.provenance,"producer_sha256":frozen,
        "runner_sha256":shoulder.digest(Path(__file__)),"photographs":[]}
    try:
        for source in sources:
            try:
                result = photograph(source,output,profiles,view,film_ev)
            except raw.UnsupportedCase as error:
                LOG.warning("Unsupported RAW %s: %s",source.name,error)
                result = {"source":str(source),"status":"unsupported","reason":str(error)}
            report["photographs"].append(result)
            save_json(output/"report.json",report)
        if frozen != {p:shoulder.digest(Path(p)) for p in frozen}:
            raise ValueError("Producer or parameters changed during evaluation")
        report["status"] = ("complete" if all(p["status"] == "complete" for p in report["photographs"])
                            else "complete_with_unsupported")
    except Exception:
        report["status"] = "failed"
        LOG.exception("Holdout evaluation failed")
        raise
    finally:
        save_json(output/"report.json",report)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--raw",type=Path,nargs="+",required=True)
    parser.add_argument("--film-ev",type=float,default=2.)
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO,format="%(asctime)s %(levelname)s %(message)s")
    run(args.output,args.raw,args.film_ev)
