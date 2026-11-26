"""Create/reuse one isolated CPython 3.13 film-research venv on the research volume."""

import argparse
import hashlib
import json
import logging
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import urllib.request
import venv

REPO = Path(__file__).resolve().parents[1]
ROOT = REPO / "cpp_engine/out/build/windows-msvc-vcpkg/research-python"
TARGET = ROOT / "film-reference-venv"
PYTHON = TARGET / "Scripts/python.exe"
LIMIT = 768 * 1024**2
WHEELS = {
    "typing_extensions": ("4.15.0", "typing_extensions-4.15.0-py3-none-any.whl", "f0fa19c6845758ab08074a0cfa8b7aecb71c999ca73d62883bc25cc018c4e548"),
    "numpy": ("2.4.6", "numpy-2.4.6-cp313-cp313-win_amd64.whl", "c4fc99836233ea196540b17ab0983aff60ed07941751930f5f4d05bc3b3b7359"),
    "scipy": ("1.17.1", "scipy-1.17.1-cp313-cp313-win_amd64.whl", "37425bc9175607b0268f493d79a292c39f9d001a357bebb6b88fdfaff13f6448"),
    "numba": ("0.64.0", "numba-0.64.0-cp313-cp313-win_amd64.whl", "396f43c3f77e78d7ec84cdfc6b04969c78f8f169351b3c4db814b97e7acf4245"),
    "llvmlite": ("0.46.0", "llvmlite-0.46.0-cp313-cp313-win_amd64.whl", "67438fd30e12349ebb054d86a5a1a57fd5e87d264d2451bcfafbbbaa25b82a35"),
    "PyMuPDF": ("1.26.4", "pymupdf-1.26.4-cp39-abi3-win_amd64.whl", "0b6345a93a9afd28de2567e433055e873205c52e6b920b129ca50e836a3aeec6"),
    "PyYAML": ("6.0.3", "pyyaml-6.0.3-cp313-cp313-win_amd64.whl", "79005a0d97d5ddabfeeea4cf676af11e647e41d81c9a7722a193022accdb6b7c"),
    "opencv-python-headless": ("4.13.0.92", "opencv_python_headless-4.13.0.92-cp37-abi3-win_amd64.whl", "77a82fe35ddcec0f62c15f2ba8a12ecc2ed4207c17b0902c7a3151ae29f37fb6"),
}
MODULES = {"typing_extensions": "typing_extensions", "numpy": "numpy", "scipy": "scipy", "numba": "numba", "llvmlite": "llvmlite",
           "PyMuPDF": "pymupdf", "PyYAML": "yaml", "opencv-python-headless": "cv2"}


def fetch(url, limit):
    with urllib.request.urlopen(url, timeout=120) as response:
        data = response.read(limit+1)
    if len(data) > limit:
        raise ValueError("Download exceeds declared wheel budget")
    return data


def environment(scratch=None):
    env = dict(os.environ, PYTHONNOUSERSITE="1", PIP_DISABLE_PIP_VERSION_CHECK="1",
               NUMBA_CACHE_DIR=str(ROOT / "numba-cache"), NUMBA_NUM_THREADS="8")
    env.pop("PYTHONPATH", None)
    env.pop("PYTHONHOME", None)
    if scratch:
        env.update(TEMP=str(scratch), TMP=str(scratch))
    return env


def verify():
    marker = json.loads((TARGET / "installation.json").read_text())
    if marker["wheels"] != {k: list(v) for k,v in WHEELS.items()}:
        raise ValueError("Research venv lock mismatch")
    code = (
        "import importlib,importlib.metadata as m,json,sys; "
        f"names={MODULES!r}; "
        "print(json.dumps({'prefix':sys.prefix,'base_prefix':sys.base_prefix,"
        "'packages':{k:{'version':m.version(k),'path':importlib.import_module(v).__file__} for k,v in names.items()}}))"
    )
    result = subprocess.run([str(PYTHON), "-I", "-c", code], check=True, env=environment(), text=True, capture_output=True)
    actual = json.loads(result.stdout)
    if Path(actual["prefix"]).resolve() != TARGET.resolve() or actual["prefix"] == actual["base_prefix"]:
        raise ValueError("Interpreter is not the dedicated venv")
    for name, (version, _, _) in WHEELS.items():
        package = actual["packages"][name]
        if package["version"] != version or not Path(package["path"]).resolve().is_relative_to(TARGET.resolve()):
            raise ValueError(f"Package is not isolated/pinned: {name}")
    subprocess.run([str(PYTHON), "-I", "-m", "pip", "check"], check=True, env=environment(), capture_output=True)
    return actual


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if sys.platform != "win32" or sys.version_info[:2] != (3,13):
        raise ValueError("Lock requires Windows x64 CPython 3.13")
    if args.output.exists() or not args.output.resolve().is_relative_to(REPO / "test-outputs"):
        raise ValueError("Choose a new research report directory")
    for parent in (TARGET, *TARGET.parents):
        if parent.is_symlink() or parent.is_junction():
            raise ValueError("Refuse linked venv path")
        if parent == REPO:
            break
    if shutil.disk_usage(REPO).free < 5 * 1024**3 + LIMIT + 256 * 1024**2:
        raise ValueError("Keep 5 GiB reserve plus venv and transient download budgets")
    marker_path = TARGET / "installation.json"
    installed = json.loads(marker_path.read_text()) if marker_path.exists() else None
    old_lock = installed["wheels"] if installed else {}
    for name, lock in old_lock.items():
        if name not in WHEELS or list(WHEELS[name]) != lock:
            raise ValueError("Existing venv lock changed: inspect before replacing dependencies")
    missing = {name: lock for name, lock in WHEELS.items() if name not in old_lock}
    if missing:
        if TARGET.exists() and installed is None:
            raise ValueError("Incomplete existing venv: inspect it; do not create duplicates or overwrite it")
        ROOT.mkdir(parents=True, exist_ok=True)
        if installed is None:
            logging.info("Creating shared isolated venv: %s", TARGET)
            venv.EnvBuilder(with_pip=True, system_site_packages=False).create(TARGET)
        with tempfile.TemporaryDirectory(prefix="film-venv-install-", dir=ROOT) as scratch:
            paths, sources = [], dict(installed["wheel_sources"]) if installed else {}
            for name, (version, filename, digest) in missing.items():
                metadata = json.loads(fetch(f"https://pypi.org/pypi/{name}/{version}/json", 2 * 1024**2))
                matches = [item for item in metadata["urls"] if item["filename"] == filename]
                if len(matches) != 1 or matches[0]["digests"]["sha256"] != digest:
                    raise ValueError("PyPI metadata disagrees with wheel lock")
                logging.info("Fetching verified wheel: %s", filename)
                data = fetch(matches[0]["url"], 64 * 1024**2)
                if hashlib.sha256(data).hexdigest() != digest:
                    raise ValueError("Wheel SHA256 mismatch")
                path = Path(scratch) / filename
                path.write_bytes(data)
                paths.append(str(path))
                sources[name] = matches[0]["url"]
            subprocess.run([str(PYTHON), "-I", "-m", "pip", "install", "--no-index", "--no-deps", "--no-cache-dir",
                            "--no-compile", *paths], check=True, env=environment(scratch))
        (TARGET / "installation.json").write_text(json.dumps({"schema": "dfee.film-research-venv.v1", "wheels": WHEELS,
            "wheel_sources": sources, "system_site_packages": False, "purpose": "shared offline research only"}, indent=2)+"\n", encoding="ascii")
    actual = verify()
    size = sum(p.stat().st_size for p in TARGET.rglob("*") if p.is_file())
    if size > LIMIT:
        raise ValueError("Shared venv exceeds its 768 MiB installed budget")
    args.output.mkdir(parents=True)
    (args.output / "venv.json").write_text(json.dumps({"interpreter": str(PYTHON), "bytes": size,
        "verification": actual, "global_python_changed": False, "wheels_retained": False}, indent=2)+"\n", encoding="ascii")
    print(json.dumps({"interpreter": str(PYTHON), "installed_mib": round(size/1024**2,2)}))


if __name__ == "__main__":
    logging.basicConfig(level=logging.INFO)
    main()
