"""Install one hash-pinned offline OCIO dependency, never into global Python."""

import hashlib
import importlib
import json
import logging
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import urllib.request


VERSION = "2.6.0"
WHEEL = "opencolorio-2.6.0-cp313-cp313-win_amd64.whl"
SHA256 = "9f389e858b7cb075a4fa6a0ab893b2cecd0267ac582d6d9992c755d69209a80c"
REPO = Path(__file__).resolve().parents[1]
TARGET = REPO / "cpp_engine/out/build/windows-msvc-vcpkg/research-python/ocio-2.6.0"
LIMIT = 32 * 1024 ** 2
LOG = logging.getLogger("baseline-dependency")


def tree_bytes(directory):
    total = 0
    for parent, dirs, files in os.walk(directory, followlinks=False):
        for name in dirs + files:
            path = Path(parent) / name
            if path.is_symlink() or path.is_junction():
                raise ValueError("Dependency directory contains a link")
        total += sum((Path(parent) / name).stat().st_size for name in files)
    return total


def verify_install():
    marker = json.loads((TARGET / "installation.json").read_text(encoding="utf-8"))
    if marker.get("wheel_sha256") != SHA256 or marker.get("version") != VERSION:
        raise ValueError("Unexpected dependency provenance")
    sys.path.insert(0, str(TARGET))
    ocio = importlib.import_module("PyOpenColorIO")
    if ocio.__version__ != VERSION or not Path(ocio.__file__).resolve().is_relative_to(TARGET.resolve()):
        raise ValueError("OCIO did not load from the pinned research directory")
    size = tree_bytes(TARGET)
    if size > LIMIT:
        raise ValueError("Dependency exceeds its 32 MiB installed budget")
    return size


def install():
    if sys.platform != "win32" or sys.version_info[:2] != (3, 13) or sys.maxsize <= 2 ** 32:
        raise RuntimeError("This lock targets Windows x64 CPython 3.13")
    for parent in (TARGET, *TARGET.parents):
        if parent.is_symlink() or parent.is_junction():
            raise ValueError("Refusing linked dependency path")
        if parent == REPO:
            break
    if TARGET.exists():
        LOG.info("existing install verified: %.2f MiB", verify_install() / 1024 ** 2)
        return
    if shutil.disk_usage(REPO).free < 5 * 1024 ** 3 + LIMIT:
        raise RuntimeError("Keep 5 GiB free plus the dependency budget")
    TARGET.parent.mkdir(parents=True, exist_ok=True)
    metadata = json.load(urllib.request.urlopen(f"https://pypi.org/pypi/opencolorio/{VERSION}/json", timeout=30))
    candidates = [item for item in metadata["urls"] if item["filename"] == WHEEL]
    if len(candidates) != 1 or candidates[0]["digests"]["sha256"] != SHA256:
        raise ValueError("Pinned wheel does not match official PyPI metadata")
    candidate = candidates[0]
    if candidate["size"] > 8 * 1024 ** 2:
        raise ValueError("Unexpected wheel size")
    LOG.info("downloading %s", WHEEL)
    with urllib.request.urlopen(candidate["url"], timeout=60) as response:
        binary = response.read(8 * 1024 ** 2 + 1)
    if len(binary) != candidate["size"] or hashlib.sha256(binary).hexdigest() != SHA256:
        raise ValueError("Wheel integrity verification failed")
    # Temporary wheel and pip scratch files stay on D:, not in the user's C: cache.
    with tempfile.TemporaryDirectory(prefix="ocio-install-", dir=TARGET.parent) as temporary:
        wheel = Path(temporary) / WHEEL
        wheel.write_bytes(binary)
        env = dict(os.environ, TMP=temporary, TEMP=temporary, PIP_DISABLE_PIP_VERSION_CHECK="1")
        subprocess.run([sys.executable, "-m", "pip", "install", "--no-index", "--no-deps",
                        "--no-cache-dir", "--no-compile", "--target", str(TARGET), str(wheel)],
                       env=env, check=True)
    (TARGET / "installation.json").write_text(json.dumps({
        "schema": "dfee.baseline-dependency.v1", "version": VERSION, "wheel": WHEEL,
        "wheel_sha256": SHA256, "source": candidate["url"],
        "purpose": "offline_reference_only_not_installer_dependency"}, indent=2) + "\n", encoding="utf-8")
    LOG.info("installed and verified: %.2f MiB", verify_install() / 1024 ** 2)


if __name__ == "__main__":
    logging.basicConfig(level=logging.INFO, format="%(name)s:%(levelname)s:%(message)s")
    try:
        install()
    except Exception:
        LOG.exception("Installation failed; no global Python changes were requested")
        raise SystemExit(1)
