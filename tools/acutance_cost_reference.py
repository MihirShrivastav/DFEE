"""Measure isolated readout-worker time and peak working set; not a RAW benchmark."""

import argparse
import json
from pathlib import Path
import subprocess
import sys
import time

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0,str(REPO))
from tools import readout_acutance_reference as detail
from tools import research_storage
from tools.halation_reference import save_json


def peak_working_set():
    import ctypes
    from ctypes import wintypes

    class Counters(ctypes.Structure):
        _fields_ = [("cb",wintypes.DWORD),("PageFaultCount",wintypes.DWORD),
                    *[(name,ctypes.c_size_t) for name in (
                        "PeakWorkingSetSize","WorkingSetSize","QuotaPeakPagedPoolUsage",
                        "QuotaPagedPoolUsage","QuotaPeakNonPagedPoolUsage","QuotaNonPagedPoolUsage",
                        "PagefileUsage","PeakPagefileUsage")]]

    kernel = ctypes.WinDLL("kernel32",use_last_error=True)
    psapi = ctypes.WinDLL("psapi",use_last_error=True)
    kernel.GetCurrentProcess.restype = wintypes.HANDLE
    psapi.GetProcessMemoryInfo.argtypes = [wintypes.HANDLE,ctypes.POINTER(Counters),wintypes.DWORD]
    psapi.GetProcessMemoryInfo.restype = wintypes.BOOL
    counters = Counters()
    counters.cb = ctypes.sizeof(counters)
    if not psapi.GetProcessMemoryInfo(kernel.GetCurrentProcess(),ctypes.byref(counters),counters.cb):
        raise ctypes.WinError(ctypes.get_last_error())
    return counters.PeakWorkingSetSize


def measure(method):
    import cv2
    import numpy as np
    runtime = detail.dependency.runtime()
    cv2.setNumThreads(1)
    manifest = json.loads((REPO/"docs/scene-to-film/kodachrome64-acutance-study-v1.json").read_text())
    config = detail.Controls(method=method,**manifest["controls"])
    x = np.arange(1024)
    values = .18+.025*np.sin(2*np.pi*x/8)+np.random.default_rng(64).normal(0,.002,(1024,1024))
    source = np.repeat(values.astype(np.float32)[:,:,None],3,axis=2)
    del values
    before = peak_working_set()
    times = []
    for _ in range(3):
        start = time.perf_counter()
        image,_ = detail.apply_linear(source,config)
        times.append(time.perf_counter()-start)
        del image
    peak = peak_working_set()
    return {"method":method,"shape":list(source.shape),"seconds":times,
            "median_seconds":float(np.median(times)),"peak_before_filter_bytes":before,
            "peak_process_bytes":peak,"additional_peak_bytes":max(0,peak-before),"runtime":runtime}


def run(output):
    output = research_storage.validate_output(REPO,output)
    output.mkdir()
    rows = []
    for name in ("off","gaussian","guided"):
        process = subprocess.run([str(detail.dependency.PYTHON),"-I",str(Path(__file__)),"--worker",name],
            capture_output=True,text=True,check=True,env=detail.dependency.environment())
        rows.append(json.loads(process.stdout))
    save_json(output/"report.json",{"schema":"dfee.acutance-cost.v1","rows":rows,
        "scope":"1024-square authored linear display fixture; three repetitions; single OpenCV thread",
        "limits":"Peak working set includes allocator/import history, not isolated filter allocation. Co-running laptop work affects timing. Pipe and RAW/ACES costs excluded."})
    print(json.dumps([{k:v for k,v in row.items() if k not in ("runtime","seconds")} for row in rows]))


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",type=Path)
    parser.add_argument("--worker",choices=("off","gaussian","guided"))
    args = parser.parse_args()
    if args.worker:
        print(json.dumps(measure(args.worker)))
    elif args.output:
        run(args.output)
    else:
        parser.error("Expected --output or --worker")
