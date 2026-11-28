"""One hash-pinned, minimal contrib-OpenCV worker environment; no global changes."""

import argparse
import hashlib
import importlib.metadata
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0,str(REPO))
from tools import install_film_research_venv as shared
from tools import research_storage
from tools.halation_reference import save_json

ROOT = shared.ROOT
TARGET = ROOT/"acutance-reference-venv"
PYTHON = TARGET/"Scripts/python.exe"
WHEELS = {"numpy":shared.WHEELS["numpy"],"opencv-contrib-python-headless":(
    "4.13.0.92","opencv_contrib_python_headless-4.13.0.92-cp37-abi3-win_amd64.whl",
    "dcbb12d04ae74f5dcd782e3b166e1894c6fbdfaaf30866588746205d2a0cde5a")}
LIMIT = 256*1024**2


def environment(scratch=None):
    env = dict(os.environ,PYTHONNOUSERSITE="1",PIP_DISABLE_PIP_VERSION_CHECK="1")
    env.pop("PYTHONPATH",None)
    env.pop("PYTHONHOME",None)
    if scratch:
        env.update(TEMP=str(scratch),TMP=str(scratch))
    return env


def runtime():
    import cv2
    import numpy
    marker = json.loads((TARGET/"installation.json").read_text())
    if (Path(sys.prefix).resolve()!=TARGET.resolve() or sys.prefix==sys.base_prefix
            or marker["wheels"]!={k:list(v) for k,v in WHEELS.items()}):
        raise ValueError("Worker must use its pinned isolated environment")
    for name,module in (("numpy",numpy),("opencv-contrib-python-headless",cv2)):
        if (importlib.metadata.version(name)!=WHEELS[name][0]
                or not Path(module.__file__).resolve().is_relative_to(TARGET.resolve())):
            raise ValueError("Unexpected worker distribution or import path")
    if not hasattr(getattr(cv2,"ximgproc",None),"guidedFilter"):
        raise ValueError("Pinned guided-filter implementation unavailable")
    return {"prefix":sys.prefix,"opencv":cv2.__version__,"numpy":numpy.__version__,
        "wheels":marker["wheels"],"cv2_path":cv2.__file__,"guided_filter":True}


def verify():
    result = subprocess.run([str(PYTHON),"-I",str(Path(__file__)),"--verify"],
        text=True,capture_output=True,check=True,env=environment())
    subprocess.run([str(PYTHON),"-I","-m","pip","check"],check=True,
        capture_output=True,env=environment())
    return json.loads(result.stdout)


def install(output):
    if sys.platform!="win32" or sys.version_info[:2]!=(3,13):
        raise ValueError("Worker lock requires Windows CPython 3.13")
    output = research_storage.validate_output(REPO,output)
    for path in (TARGET,*TARGET.parents):
        if research_storage.is_link(path):
            raise ValueError("Refusing linked dependency path")
        if path==REPO:
            break
    if shutil.disk_usage(REPO).free < 5*1024**3+LIMIT+128*1024**2:
        raise ValueError("Keep 5 GiB free plus declared dependency/install headroom")
    marker = TARGET/"installation.json"
    if TARGET.exists() and not marker.is_file():
        raise ValueError("Incomplete existing environment; inspect rather than overwrite")
    if not TARGET.exists():
        ROOT.mkdir(parents=True,exist_ok=True)
        with tempfile.TemporaryDirectory(prefix="acutance-install-",dir=ROOT) as temp:
            scratch = Path(temp)
            subprocess.run([sys._base_executable,"-I","-m","venv",str(TARGET)],
                check=True,env=environment(scratch))
            paths,sources = [],{}
            for name,(version,filename,digest) in WHEELS.items():
                metadata = json.loads(shared.fetch(f"https://pypi.org/pypi/{name}/{version}/json",2*1024**2))
                match = [r for r in metadata["urls"] if r["filename"]==filename]
                if len(match)!=1 or match[0]["digests"]["sha256"]!=digest:
                    raise ValueError("PyPI wheel metadata disagrees with lock")
                payload = shared.fetch(match[0]["url"],64*1024**2)
                if hashlib.sha256(payload).hexdigest()!=digest:
                    raise ValueError("Wheel hash verification failed")
                path = scratch/filename
                path.write_bytes(payload)
                paths.append(str(path))
                sources[name] = match[0]["url"]
            subprocess.run([str(PYTHON),"-I","-m","pip","install","--no-index","--no-deps",
                "--no-cache-dir","--no-compile",*paths],check=True,env=environment(scratch))
            save_json(marker,{"schema":"dfee.acutance-worker-environment.v1","wheels":WHEELS,
                "sources":sources,"system_site_packages":False})
    actual = verify()
    size = research_storage.tree_bytes(TARGET)
    if size>LIMIT:
        raise ValueError("Worker exceeds 256 MiB installed budget")
    output.mkdir()
    save_json(output/"report.json",{"verification":actual,"installed_bytes":size,
        "installed_budget_bytes":LIMIT,"global_or_shared_environment_changed":False,
        "wheel_downloads_retained":False})
    print(json.dumps({"installed_bytes":size,"interpreter":str(PYTHON)}))


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",type=Path)
    parser.add_argument("--verify",action="store_true")
    args = parser.parse_args()
    if args.verify:
        print(json.dumps(runtime()))
    elif args.output:
        install(args.output)
    else:
        parser.error("Expected --output or --verify")
