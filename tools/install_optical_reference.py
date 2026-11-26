"""Selective research-only optical reference assets; never a shipping dependency."""

import argparse
import hashlib
import json
import logging
from pathlib import Path
import shutil
import sys

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import install_mapping_reference as mapping

SOURCES = {
    "data/profiles/kodak_portra_800.json": ("c05fefb7940de296bf79e823073a2382f5c2a6d9", 206916),
    "data/filters/neutral_print_filters.json": ("d6fb4ec4ed7ed51fa262f8e7520f46123eb51c28", 22195),
    "utils/gamut_compression.py": ("9783e7fcfc2909c4acdf2da53595c5404645dde9", 53504),
    "model/color_filters.py": ("73849be82f7e32e21cd9bf3e116ba244a931188b", 14155),
    "data/filters/heat_absorbing/schott/KG3.csv": ("83e70275273ac0b9466d2a9d97dd52facc264b26", 5609),
    "runtime/stages/filming.py": ("b58759160dfa9dd45b5528b09b24ffafb5493b66", 7239),
    "runtime/stages/printing.py": ("93859d705507276638653850338086dc64c6157c", 5721),
    "profiles/io.py": ("0cee91f0df1229ef553be7a78cef4baf0d5ccd71", 14940),
    "model/develop.py": ("938ff7045c87ca77c0182f7608b66093ae87f421", 3408),
    "utils/conversions.py": ("2ca9cfc6138278a9fb8c32c0ca191e384b2cff6e", 2947),
    "utils/fast_interp.py": ("bddcef872b1280fab2d9b9a1157ecc943d990fb2", 7246),
    "data/profiles/kodak_ektachrome_100.json": ("8d187efca11b985fc54b56c8f9cb643ba523ccf0", 208738),
    "data/profiles/kodak_portra_400.json": ("39f0fb62a8a55cdc3b9d22157cf72438bfab2199", 207169),
    "data/profiles/kodak_portra_endura.json": ("2f007f0ff276da104c4ca1fcb9f355558e64fb9a", 205481),
}
ROOT = mapping.VENDOR / "src/spektrafilm"
POLICY = {
    "purpose": "approved private offline optical comparison only; no app profile adoption",
    "code": "GPLv3 upstream; retain unmodified files and LICENSE",
    "profiles": "Andrea Volpato spektrafilm profiles CC BY-SA 4.0; retain embedded metadata and complete SPEKTRAFILM_LICENSE.txt",
    "modifications": "none to vendor files; selected original functions invoked by separate research harness",
    "compatibility": "shipping/redistribution and derived-profile obligations require separate review; isolation is not an exemption",
}


def verify():
    mapping.verify_sources()
    if shutil.disk_usage(REPO).free < 5*1024**3 + sum(size for _, size in SOURCES.values()):
        raise ValueError("Keep 5 GiB free plus the selective asset budget")
    result = {}
    for name, (blob, size) in SOURCES.items():
        data = (ROOT / name).read_bytes()
        if len(data) != size or hashlib.sha1(f"blob {size}\0".encode()+data).hexdigest() != blob:
            raise ValueError(f"Optical source identity mismatch: {name}")
        result[name] = {"bytes": size, "git_blob_sha1": blob, "sha256": hashlib.sha256(data).hexdigest()}
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if args.output.exists() or not args.output.resolve().is_relative_to(REPO / "test-outputs"):
        raise ValueError("Choose a new child of test-outputs")
    mapping.verify_sources()
    for parent in (ROOT, *ROOT.parents):
        if parent.is_symlink() or parent.is_junction():
            raise ValueError("Refuse linked vendor paths")
        if parent == REPO:
            break
    args.output.mkdir(parents=True)
    (args.output / "reuse-decision.json").write_text(json.dumps(POLICY, indent=2)+"\n", encoding="ascii")
    for name, (blob, size) in SOURCES.items():
        path = ROOT / name
        if not path.exists():
            logging.info("Fetching pinned optical asset: %s", name)
            data = mapping.fetch(f"https://raw.githubusercontent.com/andreavolpato/spektrafilm/{mapping.PIN}/src/spektrafilm/{name}", size)
            if len(data) != size or hashlib.sha1(f"blob {size}\0".encode()+data).hexdigest() != blob:
                raise ValueError("Optical download differs from pin")
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
    result = verify()
    (args.output / "installation.json").write_text(json.dumps({"pin": mapping.PIN, "assets": result}, indent=2)+"\n", encoding="ascii")
    print(json.dumps({"assets": len(result), "bytes": sum(v["bytes"] for v in result.values())}))


if __name__ == "__main__":
    logging.basicConfig(level=logging.INFO)
    main()
