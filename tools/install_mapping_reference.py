"""Hash-pinned, research-only spektrafilm assets/dependencies; no app installation."""

import argparse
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

REPO = Path(__file__).resolve().parents[1]
BUILD = REPO / "cpp_engine/out/build/windows-msvc-vcpkg"
PIN = "3bb2c2d2801ff68b92019cf1dbcbb133d60832bc"
VENDOR = BUILD / "research-vendor" / ("spektrafilm-" + PIN[:12])
DEPS = BUILD / "research-python/mapping-reference-v1"
SOURCES = {
    "LICENSE": ("f288702d2fa16d3cdf0035b15a9fcbc552cd88e7", 35149),
    "SPEKTRAFILM_LICENSE.txt": ("303ba46793ae40c11442d6b94609165325570a91", 23677),
    "README.md": ("7db21329026302e4108a88d3622dc01bbdcd93ab", 19637),
    "src/spektrafilm/config.py": ("3478508cf0a9426cb67294dd33dcbff39e9feec7", 552),
    "src/spektrafilm/utils/spectral_upsampling.py": ("bb75f8a00d00eb02ba571c6cfdbec88a8c0194cb", 18881),
    "src/spektrafilm/utils/fast_interp_lut.py": ("a98208467c42af5b7661246b4c3409f2945ad3ed", 32358),
    "src/spektrafilm/model/illuminants.py": ("5feacaec729f371eea48ea5e69da3291bcf7123e", 2289),
    "src/spektrafilm/data/luts/spectral_upsampling/irradiance_xy_tc.npy":
        ("7b81b9d23f8f4c599c6b2ae3d949e9a2d6f3c38a", 5972096),
}
WHEELS = {
    "colour-science": ("0.4.6", "colour_science-0.4.6-py3-none-any.whl", "4cd90e6d500c16f3c24225da57031e1944de52fec6b484f5bb3d4ea7d0cfee08"),
    "opt_einsum": ("3.4.0", "opt_einsum-3.4.0-py3-none-any.whl", "69bb92469f86a1565195ece4ac0323943e83477171b91d24c35afe028a90d7cd"),
}
POLICY = {
    "purpose": "private offline evaluation only; not linked, installed or redistributed with Film Lab",
    "code_notice": "Upstream GPLv3; retain complete unmodified files and LICENSE",
    "data_notice": "Retain SPEKTRAFILM_LICENSE.txt and README with the table; no film profiles reused",
    "attribution": "spektrafilm by Andrea Volpato; spectral table/sample-code provenance credited to hanatos upstream",
    "decision": "research evaluation under repository-declared notices; no shipping license compatibility conclusion",
    "shipping_gate": "file-specific spectral-table provenance/terms and derived-output obligations remain unqualified",
}


def fetch(url, limit):
    with urllib.request.urlopen(url, timeout=60) as response:
        data = response.read(limit + 1)
    if len(data) > limit:
        raise ValueError("Download exceeds declared limit")
    return data


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def verify_sources():
    result = {}
    for name, (blob, size) in SOURCES.items():
        path = VENDOR / name
        data = path.read_bytes()
        actual = hashlib.sha1(f"blob {len(data)}\0".encode() + data).hexdigest()
        if len(data) != size or actual != blob:
            raise ValueError(f"Pinned source mismatch: {name}")
        result[name] = {"git_blob_sha1": blob, "sha256": sha256(data), "bytes": size}
    return result


def load_dependencies():
    marker = json.loads((DEPS / "installation.json").read_text())
    if marker["wheels"] != {k: list(v) for k, v in WHEELS.items()}:
        raise ValueError("Unexpected mapping dependency lock")
    sys.path.insert(0, str(DEPS))
    for name, version in (("colour", "0.4.6"), ("opt_einsum", "3.4.0")):
        module = importlib.import_module(name)
        if module.__version__ != version or not Path(module.__file__).resolve().is_relative_to(DEPS):
            raise ValueError(f"Dependency loaded outside pinned directory: {name}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if args.output.exists() or not args.output.resolve().is_relative_to(REPO / "test-outputs"):
        raise ValueError("Choose a new research output directory")
    for target in (VENDOR, DEPS):
        for parent in (target, *target.parents):
            if parent.is_symlink() or parent.is_junction():
                raise ValueError("Refuse linked research dependency paths")
            if parent == REPO:
                break
    if shutil.disk_usage(REPO).free < 5 * 1024**3 + 64 * 1024**2:
        raise ValueError("Keep free-space reserve plus dependency budget")
    args.output.mkdir(parents=True)
    # Record the limited reuse decision before fetching any upstream artifact.
    (args.output / "reuse-decision.json").write_text(json.dumps(POLICY, indent=2)+"\n", encoding="ascii")
    VENDOR.mkdir(parents=True, exist_ok=True)
    for name, (blob, size) in SOURCES.items():
        path = VENDOR / name
        if not path.exists():
            logging.info("Fetching pinned reference %s", name)
            data = fetch(f"https://raw.githubusercontent.com/andreavolpato/spektrafilm/{PIN}/{name}", size)
            if len(data) != size or hashlib.sha1(f"blob {size}\0".encode()+data).hexdigest() != blob:
                raise ValueError("Upstream byte identity mismatch")
            path.parent.mkdir(parents=True, exist_ok=True)
            with path.open("xb") as stream:
                stream.write(data)
    manifest = verify_sources()
    if not (DEPS / "installation.json").exists():
        if DEPS.exists():
            raise ValueError("Incomplete dependency install; inspect rather than overwrite")
        DEPS.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix="mapping-install-", dir=DEPS.parent) as temporary:
            wheels = []
            for package, (version, filename, digest) in WHEELS.items():
                metadata = json.loads(fetch(f"https://pypi.org/pypi/{package}/{version}/json", 1024**2))
                matches = [item for item in metadata["urls"] if item["filename"] == filename]
                if len(matches) != 1 or matches[0]["digests"]["sha256"] != digest:
                    raise ValueError("Wheel lock differs from PyPI metadata")
                binary = fetch(matches[0]["url"], 4 * 1024**2)
                if sha256(binary) != digest:
                    raise ValueError("Wheel hash mismatch")
                wheel = Path(temporary) / filename
                wheel.write_bytes(binary)
                wheels.append(str(wheel))
            subprocess.run([sys.executable, "-m", "pip", "install", "--no-index", "--no-deps", "--no-cache-dir",
                            "--no-compile", "--target", str(DEPS), *wheels], check=True,
                           env=dict(os.environ, TMP=temporary, TEMP=temporary, PIP_DISABLE_PIP_VERSION_CHECK="1"))
        (DEPS / "installation.json").write_text(json.dumps({"wheels": WHEELS}, indent=2)+"\n", encoding="ascii")
    load_dependencies()
    owned_bytes = sum(p.stat().st_size for root in (VENDOR, DEPS) for p in root.rglob("*") if p.is_file())
    if owned_bytes > 64 * 1024**2:
        raise ValueError("Reference installation exceeds 64 MiB owned budget")
    (args.output / "installation.json").write_text(json.dumps({"pin": PIN, "sources": manifest,
        "wheels": WHEELS, "owned_bytes": owned_bytes, "reuse": POLICY}, indent=2)+"\n", encoding="ascii")
    print(json.dumps({"owned_bytes": owned_bytes, "vendor": str(VENDOR), "dependencies": str(DEPS)}))


if __name__ == "__main__":
    logging.basicConfig(level=logging.INFO)
    main()
