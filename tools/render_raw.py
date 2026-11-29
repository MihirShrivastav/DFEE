"""Render one RAW with a frozen authored stock, automatically storage-guarded."""

import argparse
from datetime import datetime, timezone
import hashlib
import json
import logging
import math
import os
from pathlib import Path
import re
import shutil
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
        raise ValueError("Choose stock portra800, k64 or gold200")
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


def exposure_controls(placement,film,readout):
    """Keep scene placement/creative exposure separate from readout compensation."""
    if any(type(v) not in (int,float) or not math.isfinite(v) or abs(v)>12
           for v in (placement,film,readout)):
        raise ValueError("Exposure controls must be finite within [-12,12] EV")
    total = placement+film
    if abs(total)>16:
        raise ValueError("Combined input and film exposure must stay within [-16,16] EV")
    return total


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


def export_path(source,stock,output=None):
    root = REPO/"user-exports"
    path = Path(output) if output is not None else root/output_path(source,stock).name
    if not path.is_absolute():
        path = REPO/path
    path = Path(os.path.abspath(path))
    if path==root or root not in path.parents:
        raise ValueError("Export must be a new directory under user-exports")
    for ancestor in (path,*path.parents):
        if research_storage.is_link(ancestor):
            raise ValueError("Refusing linked export path")
        if ancestor==REPO:
            break
    root.mkdir(exist_ok=True)
    if path.exists() or not path.parent.is_dir():
        raise ValueError("Export directory must be new and its parent must exist")
    return path


def publish(work,destination):
    """Publish only a completed image/settings pair; never overwrite user files."""
    destination = export_path(Path("unused"),"k64",destination)
    image = work/"render.png"
    report = json.loads((work/"report.json").read_text())
    if report["status"]!="complete" or research_storage.is_link(image):
        raise ValueError("Cannot export an incomplete render or linked image")
    digest = hashlib.sha256(image.read_bytes()).hexdigest()
    if digest!=report["render_sha256"]:
        raise ValueError("Export image does not match completed render")
    if shutil.disk_usage(destination.parent).free<research_storage.MIN_FREE+image.stat().st_size+1024**2:
        raise ValueError("Keep at least 5 GiB free when publishing exports")
    destination.mkdir()
    shutil.copyfile(image,destination/"render.png")
    if hashlib.sha256((destination/"render.png").read_bytes()).hexdigest()!=digest:
        raise ValueError("Export copy verification failed; processing image retained")
    report["research_evidence_directory"] = str(work)
    (destination/"settings.json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
    (work/"export.json").write_text(json.dumps({"destination":str(destination),"render_sha256":digest,
        "research_png_removed_after_verified_export":True},indent=2)+"\n",encoding="utf-8")
    image.unlink()
    print(f"Render: {destination/'render.png'}",flush=True)


def validate_entry(entry,contract,ev,region="overview"):
    if (entry.get("variant")!="selected" or entry.get("recipe")!=contract["recipe"]
            or entry.get("region")!=region or entry.get("film_ev")!=ev
            or entry.get("profile",{}).get("id")!=contract["profile_id"]
            or profile_hash(entry.get("profile"))!=contract["profile_sha256"]
            or len(entry.get("sample_traces",[]))!=9):
        raise ValueError("Native stock profile, placement or trace contract changed; do not silently substitute a look")


def render(source,stock,exposure,size,output,finish_mode="stock",film_exposure=0.,readout_exposure=0.):
    import numpy as np
    from tools import float_raw_reference as raw
    from tools import raw_baseline_reference as baseline
    from tools.film_character_reference import verify_character,write_png
    from tools.clipped_highlight_reference import digest,load_crop
    from tools.halation_reference import save_json
    from tools.kodachrome64_shoulder_reference import archive_report
    from tools.tone_readout_reference import prune_proxies
    from tools import kodachrome64_finish as finishing

    contract = stock_contract(stock)
    total_exposure = exposure_controls(exposure,film_exposure,readout_exposure)
    if finish_mode not in ("stock","off"):
        raise ValueError("Finish must be stock or off")
    enabled = bool(contract.get("finish")) and finish_mode=="stock"
    finish_config = contract.get("finish") if enabled else None
    if enabled and finish_config.get("status")!="frozen_authored_finish":
        raise ValueError("Stock finishing configuration is not frozen")
    view = baseline.AcesView()
    frozen = {str(p):digest(p) for p in (Path(__file__),CONTRACT,raw.EXE)}
    output.mkdir()
    technical = output/"technical"
    report = {"schema":"dfee.raw-film-render.v1","status":"running","source":str(source),
        "stock":stock,"stock_contract":contract,"input_exposure_ev":exposure,"view_ev":0,"readout_ev":readout_exposure,
        "film_exposure_ev":film_exposure,"total_early_exposure_ev":total_exposure,
        "requested_long_edge":size,"output_encoding":"8-bit sRGB PNG; ACES encoded once",
        "effects":{"grain":enabled,"halation":enabled,"bloom":enabled,"acutance":False},
        "finish":finish_config,
        "view":view.provenance,"producer_sha256":frozen,"app_changed":False}
    try:
        LOG.info("Rendering %s with %s, placement %+g / film %+g / readout %+g EV, long edge %d",
            source.name,contract["label"],exposure,film_exposure,readout_exposure,size)
        character = {"long_edge":size,"crop_edge":128,"trace_samples":True,"trace_crop_samples":True,
            "variants":[{"id":"selected","recipe":contract["recipe"],"film_ev":total_exposure}]}
        spatial_controls = {}
        def request(header):
            spatial_controls.update(finishing.spatial(header,finish_config))
            character["variants"][0]["spatial"] = spatial_controls
            return character
        # The established native IPC requires at least one review ROI.
        _,transport = raw.run_case(source,technical,"on",regions=[[0,0,16,16]],bounded=True,clip_policy="auto",
            camera_color="inverse-color-matrix",technical_long_edge=32,
            character=request if enabled else character)
        native = json.loads((technical/"report.json").read_text())
        entries = native["character"]
        if len(entries)!=2 or {e["region"] for e in entries}!={"overview","crop0"}:
            raise ValueError("Expected one selected overview and one temporary protocol crop")
        for candidate in entries:
            validate_entry(candidate,contract,0 if enabled else total_exposure,candidate["region"])
            if enabled:
                finishing.verify_spatial(candidate,native["scene_input"],total_exposure,spatial_controls)
        entry = next(e for e in entries if e["region"]=="overview")
        scene = load_crop(technical,entry["filename"])
        verify_character(entry,entry["spatial_scene"] if enabled else native["scene_input"],scene)
        before = baseline.array_sha256(scene)
        for trace in entry["sample_traces"]:
            x,y = trace["proxy_xy"]
            if not np.array_equal(scene[y,x],trace["output"]):
                raise ValueError("Native traced output differs from rendered pixels")
            if not np.allclose(trace["exposed"],np.asarray(trace["input"])*2.**entry["film_ev"],rtol=1e-12,atol=1e-12):
                raise ValueError("Unexpected input exposure")
        # Avoid even a redundant copy on old zero-compensation commands.
        view_input = scene if readout_exposure==0 else (scene.astype(float)*2.**readout_exposure).astype(np.float32)
        display = view.render(view_input)
        if before!=baseline.array_sha256(scene):
            raise ValueError("Display viewing changed the underlying scene")
        report.update(source_identity=native["scene_input"]["source_identity"],
            source_geometry=native["scene_input"]["geometry"],scene_sha256=before,
            output_wh=[scene.shape[1],scene.shape[0]],decode_seconds=transport["seconds"],
            display_range=[float(display.min()),float(display.max())],
            png_clamp_max_delta=max(0.,-float(display.min()),float(display.max())-1.))
        # Release disk-heavy float proxies before writing the final PNG.
        report["pruned_proxies"] = prune_proxies(technical)
        if enabled:
            display,report["finish_readout"] = finishing.readout(display,native["scene_input"],
                output/"finish-readout",finish_config)
            report["spatial_controls"] = spatial_controls
        write_png(output/"render.png",display)
        report["render_sha256"] = digest(output/"render.png")
        if frozen!={p:digest(Path(p)) for p in frozen}:
            raise ValueError("Renderer or stock contract changed during rendering")
        report["status"] = "complete"
        LOG.info("Processing complete: %s",output)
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
    parser.add_argument("--stock",required=True,choices=("portra800","k64","gold200"))
    parser.add_argument("--exposure",type=float,default=0.,help="Early input exposure in EV; default 0, no auto placement")
    parser.add_argument("--film-exposure",type=float,default=0.,help="Creative film exposure in EV, added before stock response")
    parser.add_argument("--readout-exposure",type=float,default=0.,help="Readout compensation in EV, after stock response and before viewing")
    parser.add_argument("--size",type=int,default=1024,help="Long edge, 128..1024; default 1024 (not full-resolution export)")
    parser.add_argument("--finish",choices=("stock","off"),default="stock",help="Reviewed stock finish (default) or tone/color only")
    parser.add_argument("--output",type=Path,help="New export directory under user-exports; default unique generated name")
    parser.add_argument("--worker",action="store_true",help=argparse.SUPPRESS)
    args = parser.parse_args(argv)
    try:
        source = validate_options(args.filename,args.stock,args.exposure,args.size)
        exposure_controls(args.exposure,args.film_exposure,args.readout_exposure)
        if args.worker:
            output = output_path(source,args.stock,args.output)
            render(source,args.stock,args.exposure,args.size,output,args.finish,args.film_exposure,args.readout_exposure)
            return 0
        destination = export_path(source,args.stock,args.output)
        output = output_path(source,args.stock)
        if not PYTHON.is_file():
            raise ValueError(f"Shared research interpreter missing: {PYTHON}; see docs/scene-to-film/render-raw.md")
        command = [str(PYTHON),str(Path(__file__).resolve()),str(source),"--stock",args.stock,
            "--exposure",str(args.exposure),"--film-exposure",str(args.film_exposure),
            "--readout-exposure",str(args.readout_exposure),"--size",str(args.size),
            "--finish",args.finish,"--output",str(output),"--worker"]
        limit_mib = max(4,math.ceil(args.size**2*12/research_storage.MIB)+2)
        code = research_storage.run(REPO,output,command,limit_mib*research_storage.MIB)
        if code==0:
            publish(output,destination)
        return code
    except (ValueError,RuntimeError,OSError) as error:
        LOG.error("%s",error)
        return 1


if __name__=="__main__":
    logging.basicConfig(level=logging.INFO,format="%(asctime)s %(levelname)s %(message)s")
    raise SystemExit(main())
