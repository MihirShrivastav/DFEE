"""Isolated CPU readout-detail adapter. No scene-linear or shipping integration."""

import argparse
from dataclasses import asdict, dataclass
import json
from pathlib import Path
import subprocess
import sys
import time

import cv2
import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0,str(REPO))
from tools import install_acutance_reference as dependency

Y_WEIGHTS = np.array([.2126,.7152,.0722],np.float64)
PROTOCOL = "dfee.acutance-worker.v1"


@dataclass(frozen=True)
class Controls:
    method: str = "guided"
    radius: int = 2
    amount: float = .35
    regularization: float = .0004
    threshold: float = .007
    shadow_floor_y: float = .01

    def validate(self):
        if self.method not in ("off","gaussian","guided") or type(self.radius) is not int or not 1<=self.radius<=8:
            raise ValueError("Invalid method or integer radius")
        for name,lo,hi in (("amount",0,.6),("regularization",1e-8,.01),
                          ("threshold",0,.02),("shadow_floor_y",0,.05)):
            v = getattr(self,name)
            if type(v) not in (int,float) or not np.isfinite(v) or not lo<=v<=hi:
                raise ValueError("Invalid acutance control: "+name)

    def halo(self):
        return self.radius*(2 if self.method=="guided" else 1)


def bounded_linear(rgb):
    values = np.asarray(rgb)
    if (values.dtype!=np.float32 or values.ndim!=3 or values.shape[2]!=3
            or not 1<=min(values.shape[:2]) or values.shape[0]*values.shape[1]>2048**2
            or not np.isfinite(values).all() or values.min()<0 or values.max()>1):
        raise ValueError("Expected finite float32 bounded linear display RGB, not signed/HDR scene RGB")
    return values


def apply_linear(rgb,controls):
    """Standard base/detail enhancement with shared soft threshold and luminance guard."""
    controls.validate()
    rgb = bounded_linear(rgb)
    started = time.perf_counter()
    if controls.method=="off" or controls.amount==0:
        return rgb.copy(),{"identity":True,"controls":asdict(controls),"seconds":time.perf_counter()-started}
    y = rgb.astype(np.float64)@Y_WEIGHTS
    light = np.cbrt(y).astype(np.float32)
    if controls.method=="guided":
        if not hasattr(getattr(cv2,"ximgproc",None),"guidedFilter"):
            raise ValueError("Use the isolated contrib worker; guidedFilter is unavailable here")
        base = cv2.ximgproc.guidedFilter(light,light,controls.radius,controls.regularization,
                                        dDepth=cv2.CV_32F,scale=1.)
    else:
        base = cv2.GaussianBlur(light,(2*controls.radius+1,)*2,controls.radius/2,
                               borderType=cv2.BORDER_REFLECT_101)
    residual = light.astype(np.float64)-base
    detail = np.sign(residual)*np.maximum(np.abs(residual)-controls.threshold,0.)
    weight = np.divide(y,y+controls.shadow_floor_y,out=np.zeros_like(y),where=y+controls.shadow_floor_y>0)
    requested_y = np.maximum(light+controls.amount*weight*detail,0.)**3
    requested_y[detail==0] = y[detail==0]
    requested_gain = np.divide(requested_y,y,out=np.ones_like(y),where=y>0)
    maximum = rgb.max(axis=2).astype(np.float64)
    gain_limit = np.divide(1.,maximum,out=np.ones_like(maximum),where=maximum>0)
    gain = np.minimum(requested_gain,gain_limit)
    # Scalar linear-RGB gain retains chromaticity; no per-channel clipping/recoloring.
    result = (rgb.astype(np.float64)*gain[:,:,None]).astype(np.float32)
    result[y==0] = rgb[y==0]
    bounded_linear(result)
    return result,{"identity":False,"controls":asdict(controls),"seconds":time.perf_counter()-started,
        "composition":"scalar_linear_RGB_gain_limited_by_display_gamut_headroom",
        "luminance_domain":"cube_root_linear_sRGB_Y_not_Oklab_or_emulsion_density",
        "threshold_domain":"authored_cube_root_Y_units_not_measured_sensor_noise",
        "headroom_limited_pixels":int((requested_gain>gain_limit).sum()),
        "changed_pixels":int(np.any(result!=rgb,axis=2).sum()),
        "maximum_linear_channel_delta":float(np.max(np.abs(result-rgb)))}


def worker():
    runtime = dependency.runtime()
    cv2.setNumThreads(1)
    header = json.loads(sys.stdin.buffer.readline(65537))
    shape = header.get("shape")
    if (header.get("protocol")!=PROTOCOL or not isinstance(shape,list) or len(shape)!=3
            or any(type(x) is not int or x<1 for x in shape) or shape[2]!=3
            or shape[0]*shape[1]>2048**2 or not 1<=len(header.get("controls",[]))<=4):
        raise ValueError("Malformed worker request")
    size = shape[0]*shape[1]*3*4
    payload = sys.stdin.buffer.read(size+1)
    if len(payload)!=size:
        raise ValueError("Truncated or trailing worker payload")
    rgb = np.frombuffer(payload,dtype="<f4").reshape(shape)
    results,reports = [],[]
    for config in header["controls"]:
        output,report = apply_linear(rgb,Controls(**config))
        results.append(output)
        reports.append(report)
    sys.stdout.buffer.write(json.dumps({"protocol":PROTOCOL,"shape":shape,
        "runtime":runtime,"reports":reports}).encode()+b"\n")
    for output in results:
        sys.stdout.buffer.write(output.astype("<f4",copy=False).tobytes())


def evaluate(rgb,controls):
    rgb = bounded_linear(rgb)
    controls = tuple(controls)
    if not 1<=len(controls)<=4:
        raise ValueError("Expected one to four comparison arms")
    for config in controls:
        config.validate()
    header = {"protocol":PROTOCOL,"shape":list(rgb.shape),"controls":[asdict(c) for c in controls]}
    result = subprocess.run([str(dependency.PYTHON),"-I",str(Path(__file__)),"--worker"],
        input=json.dumps(header).encode()+b"\n"+rgb.astype("<f4",copy=False).tobytes(),
        capture_output=True,check=True,env=dependency.environment())
    line,separator,payload = result.stdout.partition(b"\n")
    response = json.loads(line)
    if (not separator or response.get("protocol")!=PROTOCOL or response.get("shape")!=list(rgb.shape)
            or len(response.get("reports",[]))!=len(controls) or len(payload)!=rgb.nbytes*len(controls)):
        raise ValueError("Malformed acutance response")
    images = np.frombuffer(payload,dtype="<f4").reshape(len(controls),*rgb.shape).copy()
    for image,report,config in zip(images,response["reports"],controls,strict=True):
        bounded_linear(image)
        if report["controls"]!=asdict(config):
            raise ValueError("Worker changed filter controls")
        if (config.method=="off" or config.amount==0) and not np.array_equal(image,rgb):
            raise ValueError("Worker off is not exact")
    return images,response


def apply_readout(encoded,controls):
    """ACES already encoded its output. Active arms decode/encode exactly once."""
    from tools.readout_grain_reference import display_boundary,decode_srgb,encode_srgb
    controls = tuple(controls)
    bounded,boundary = display_boundary(encoded)
    linear = decode_srgb(bounded)
    images,response = evaluate(linear,controls)
    result = [np.asarray(encoded).copy() if c.method=="off" or c.amount==0 else encode_srgb(image)
              for c,image in zip(controls,images,strict=True)]
    response["display_boundary"] = boundary
    return result,response


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--worker",action="store_true",required=True)
    parser.parse_args()
    worker()
