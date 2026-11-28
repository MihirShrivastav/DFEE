"""Authored source-grid/tile and viewing-order checks, not photographic parity."""

import argparse
from dataclasses import replace
from pathlib import Path
import sys

import cv2
import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0,str(REPO))
from tools import kodachrome64_acutance_reference as study
from tools import readout_acutance_reference as detail
from tools.readout_grain_reference import decode_srgb,display_boundary,encode_srgb
from tools.halation_reference import save_json
from tools import research_storage


def tiled(source,config,core=256):
    """Frame origin (0,0), native source pixels; actual frame edges stay clamped."""
    detail.bounded_linear(source)
    if type(core) is not int or core<1:
        raise ValueError("Positive integer core size required")
    height,width = source.shape[:2]
    output = np.empty_like(source)
    regions = []
    halo = config.halo()
    for top in range(0,height,core):
        for left in range(0,width,core):
            bottom,right = min(top+core,height),min(left+core,width)
            y0,x0,y1,x1 = max(0,top-halo),max(0,left-halo),min(height,bottom+halo),min(width,right+halo)
            values,_ = detail.evaluate(source[y0:y1,x0:x1],[config])
            output[top:bottom,left:right] = values[0,top-y0:bottom-y0,left-x0:right-x0]
            regions.append({"source_core_xyxy":[left,top,right,bottom],"source_halo_xyxy":[x0,y0,x1,y1]})
    return output,regions


def difference(a,b):
    delta = a.astype(np.float64)-b
    return {"maximum_linear_channel_delta":float(np.abs(delta).max()),
            "rms_linear_channel_delta":float(np.sqrt(np.mean(delta*delta)))}


def run(output):
    output = research_storage.validate_output(REPO,output)
    configs,manifest = study.controls()
    config = configs[2]
    view = study.color.baseline.AcesView()
    yy,xx = np.indices((512,512))
    level = .18*2.**(-5+10*xx/511)
    texture = 1+.12*np.sin(2*np.pi*xx/5)*np.cos(2*np.pi*yy/7)
    source = (level*texture)[:,:,None]*np.array([1.,.6,.3])
    source[256:,:, :] *= np.array([.3,1.,1.7])
    source = source.astype(np.float32)
    original_hash = study.color.baseline.array_sha256(source)
    encoded = view.render(source)
    display = decode_srgb(display_boundary(encoded)[0])
    full,_ = detail.evaluate(display,[config])
    tile,regions = tiled(display,config)
    tile_error = difference(full[0],tile)
    if tile_error["maximum_linear_channel_delta"]>manifest["synthetic_gates"]["tile_max_delta_linear"]:
        raise ValueError("Authored source-grid tile gate failed")
    rows = []
    output.mkdir()
    for edge in (384,256):
        size = (edge,edge)
        source_first_off = cv2.resize(display,size,interpolation=cv2.INTER_AREA)
        source_first_on = cv2.resize(full[0],size,interpolation=cv2.INTER_AREA)
        reduced_scene = cv2.resize(source,size,interpolation=cv2.INTER_AREA)
        proxy = decode_srgb(display_boundary(view.render(reduced_scene))[0])
        # Radius rounding is explicit; it is not a proof of nonlinear equivalence.
        proxy_config = replace(config,radius=max(1,round(config.radius*edge/512)))
        proxy_on,_ = detail.evaluate(proxy,[proxy_config])
        rows.append({"edge":edge,"output_radius":proxy_config.radius,
            "view_order_difference_off":difference(source_first_off,proxy),
            "source_first_filter_effect":difference(source_first_on,source_first_off),
            "output_grid_filter_effect":difference(proxy_on[0],proxy),
            "filter_effect_disagreement":difference(source_first_on-source_first_off,proxy_on[0]-proxy)})
        study.shoulder.write_png(output/f"sampling-{edge}.png",np.concatenate([
            study.shoulder.panel(encode_srgb(image),label) for image,label in (
                (source_first_off,"source-view then reduce / off"),
                (source_first_on,"source-view then filter then reduce"),
                (proxy_on[0],"reduce scene then view then filter"))],axis=1))
    if original_hash!=study.color.baseline.array_sha256(source):
        raise ValueError("Source mutated")
    save_json(output/"report.json",{"schema":"dfee.acutance-sampling.v1","passed":True,
        "scope":"authored 512-square ProPhoto scene through ACES; no K64 characterization or full-RAW parity claim",
        "source_origin":[0,0],"source_shape":list(source.shape),"source_sha256":original_hash,
        "source_radius_pixels":config.radius,"source_radius_frame_fraction":config.radius/512,
        "controls":manifest,"view":view.provenance,"tile_difference":tile_error,"tiles":regions,"rows":rows,
        "decision":"tile equivalence qualified on this fixture; viewing/downsampling/filter order remains distinct"})
    print({"tile_error":tile_error,"rows":rows})


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",required=True,type=Path)
    run(parser.parse_args().output)
