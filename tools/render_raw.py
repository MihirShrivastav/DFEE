"""Render one RAW with a frozen authored stock, automatically storage-guarded."""

import argparse
from datetime import datetime, timezone
import hashlib
import json
import logging
import math
from pathlib import Path
import re
import sys
import uuid

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0,str(REPO))
from tools import research_storage

PYTHON = REPO/"cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe"
CONTRACT = REPO/"docs/scene-to-film/render-stock-contract-v1.json"
LOG = logging.getLogger("render-raw")


def profile_hash(profile):
    return hashlib.sha256(json.dumps(profile,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()


def stock_contract(stock):
    data = json.loads(CONTRACT.read_text())
    if data.get("schema")!="dfee.render-stock-contract.v1" or stock not in data.get("stocks",{}):
        raise ValueError("Choose stock portra800 or k64")
    return data["stocks"][stock]


def validate_options(filename,stock,exposure,size):
    stock_contract(stock)
    if type(exposure) not in (int,float) or not math.isfinite(exposure) or not -12<=exposure<=12:
        raise ValueError("Exposure must be finite within [-12,12] EV")
    if type(size) is not int or not 128<=size<=1024:
        raise ValueError("Size must be an integer long edge from 128 to 1024 pixels")
    source = Path(filename).expanduser()
    if not source.is_file() and source.name==str(source):
        source = Path("E:/new_raws")/source
    if not source.is_file():
        raise ValueError(f"RAW file not found: {filename}")
    return source.resolve()


def output_path(source,stock,output=None):
    if output is None:
        name = re.sub(r"[^a-zA-Z0-9_-]","-",source.stem)[:48]
        stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
        output = REPO/"test-outputs"/f"render-{name}-{stock}-{stamp}-{uuid.uuid4().hex[:6]}"
    else:
        output = Path(output)
        if not output.is_absolute():
            output = REPO/output
    return research_storage.validate_output(REPO,output)


def validate_entry(entry,contract,ev,region="overview"):
    if (entry.get("variant")!="selected" or entry.get("recipe")!=contract["recipe"]
            or entry.get("region")!=region or entry.get("film_ev")!=ev
            or entry.get("profile",{}).get("id")!=contract["profile_id"]
            or profile_hash(entry.get("profile"))!=contract["profile_sha256"]
            or len(entry.get("sample_traces",[]))!=9):
        raise ValueError("Native stock profile, placement or trace contract changed; do not silently substitute a look")


def render(source,stock,exposure,size,output):
    import numpy as np
    from tools import float_raw_reference as raw
    from tools import raw_baseline_reference as baseline
    from tools.film_character_reference import verify_character,write_png
    from tools.clipped_highlight_reference import digest,load_crop
    from tools.halation_reference import save_json
    from tools.kodachrome64_shoulder_reference import archive_report
    from tools.tone_readout_reference import prune_proxies

    contract = stock_contract(stock)
    view = baseline.AcesView()
    frozen = {str(p):digest(p) for p in (Path(__file__),CONTRACT,raw.EXE)}
    output.mkdir()
    technical = output/"technical"
    report = {"schema":"dfee.raw-film-render.v1","status":"running","source":str(source),
        "stock":stock,"stock_contract":contract,"input_exposure_ev":exposure,"view_ev":0,"readout_ev":0,
        "requested_long_edge":size,"output_encoding":"8-bit sRGB PNG; ACES encoded once",
        "effects":{"grain":False,"halation":False,"bloom":False,"acutance":False},
        "view":view.provenance,"producer_sha256":frozen,"app_changed":False}
    try:
        LOG.info("Rendering %s with %s, input %+g EV, long edge %d",source.name,contract["label"],exposure,size)
        # The established native IPC requires at least one review ROI.
        _,transport = raw.run_case(source,technical,"on",regions=[[0,0,16,16]],bounded=True,clip_policy="auto",
            camera_color="inverse-color-matrix",technical_long_edge=32,
            character={"long_edge":size,"crop_edge":128,"trace_samples":True,"trace_crop_samples":True,
                "variants":[{"id":"selected","recipe":contract["recipe"],"film_ev":exposure}]})
        native = json.loads((technical/"report.json").read_text())
        entries = native["character"]
        if len(entries)!=2 or {e["region"] for e in entries}!={"overview","crop0"}:
            raise ValueError("Expected one selected overview and one temporary protocol crop")
        for candidate in entries:
            validate_entry(candidate,contract,exposure,candidate["region"])
        entry = next(e for e in entries if e["region"]=="overview")
        scene = load_crop(technical,entry["filename"])
        verify_character(entry,native["scene_input"],scene)
        before = baseline.array_sha256(scene)
        for trace in entry["sample_traces"]:
            x,y = trace["proxy_xy"]
            if not np.array_equal(scene[y,x],trace["output"]):
                raise ValueError("Native traced output differs from rendered pixels")
            if not np.allclose(trace["exposed"],np.asarray(trace["input"])*2.**exposure,rtol=1e-12,atol=1e-12):
                raise ValueError("Unexpected input exposure")
        display = view.render(scene)
        if before!=baseline.array_sha256(scene):
            raise ValueError("Display viewing changed the underlying scene")
        report.update(source_identity=native["scene_input"]["source_identity"],
            source_geometry=native["scene_input"]["geometry"],scene_sha256=before,
            output_wh=[scene.shape[1],scene.shape[0]],decode_seconds=transport["seconds"],
            display_range=[float(display.min()),float(display.max())],
            png_clamp_max_delta=max(0.,-float(display.min()),float(display.max())-1.))
        # Release disk-heavy float proxies before writing the final PNG.
        report["pruned_proxies"] = prune_proxies(technical)
        write_png(output/"render.png",display)
        report["render_sha256"] = digest(output/"render.png")
        if frozen!={p:digest(Path(p)) for p in frozen}:
            raise ValueError("Renderer or stock contract changed during rendering")
        report["status"] = "complete"
        print(f"Render: {output/'render.png'}",flush=True)
    except Exception as error:
        report.update(status="unsupported" if isinstance(error,raw.UnsupportedCase) else "failed",error=str(error))
        LOG.exception("Could not render %s",source.name)
        raise
    finally:
        if technical.is_dir() and not research_storage.is_link(technical):
            report.setdefault("pruned_proxies",[]).extend(prune_proxies(technical))
            if (technical/"report.json").is_file():
                report["native_report_archive"] = archive_report(technical)
        save_json(output/"report.json",report)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("filename",help="RAW path, or a filename in E:/new_raws")
    parser.add_argument("--stock",required=True,choices=("portra800","k64"))
    parser.add_argument("--exposure",type=float,default=0.,help="Early input exposure in EV; default 0, no auto placement")
    parser.add_argument("--size",type=int,default=1024,help="Long edge, 128..1024; default 1024 (not full-resolution export)")
    parser.add_argument("--output",type=Path,help="New directory under test-outputs; default unique generated name")
    parser.add_argument("--worker",action="store_true",help=argparse.SUPPRESS)
    args = parser.parse_args(argv)
    try:
        source = validate_options(args.filename,args.stock,args.exposure,args.size)
        output = output_path(source,args.stock,args.output)
        if args.worker:
            render(source,args.stock,args.exposure,args.size,output)
            return 0
        if not PYTHON.is_file():
            raise ValueError(f"Shared research interpreter missing: {PYTHON}; see docs/scene-to-film/render-raw.md")
        command = [str(PYTHON),str(Path(__file__).resolve()),str(source),"--stock",args.stock,
            "--exposure",str(args.exposure),"--size",str(args.size),"--output",str(output),"--worker"]
        limit_mib = max(4,math.ceil(args.size**2*12/research_storage.MIB)+2)
        return research_storage.run(REPO,output,command,limit_mib*research_storage.MIB)
    except (ValueError,RuntimeError,OSError) as error:
        LOG.error("%s",error)
        return 1


if __name__=="__main__":
    logging.basicConfig(level=logging.INFO,format="%(asctime)s %(levelname)s %(message)s")
    raise SystemExit(main())
