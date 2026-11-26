"""Pinned X-Trans kernels and explicit upstream opposed bounds backport; offline only."""

import argparse
import json
from pathlib import Path
import subprocess
import sys
import urllib.request

import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import float_demosaic_reference as bayer
from tools import opposed_reference as opposed
from tools import research_storage
from tools.halation_reference import save_json

EXE = opposed.BUILD / "Release/dfee_float_xtrans_reference.exe"
BOUNDS_EXE = opposed.BUILD / "Release/dfee_opposed_bounds_reference.exe"
PROTOCOL = "dfee.float-xtrans.v1"
BOUNDS_COMMIT = "8dc85d38b1fc0597aa76af3328bd44b4fadae978"
SOURCES = {
    "demosaic_xtrans.c": (opposed.BASE + "src/iop/demosaicing/xtrans.c",
        "c44d80214c75b8b502549214be84c5899bb28bb55fbb23eed180d38be90a8bc4"),
    "demosaic_vng.c": (opposed.BASE + "src/iop/demosaicing/vng.c",
        "63e51376a7b3a51147f18a45aa8c577fa134560564f04af18c9459a7ca5f317f"),
    "opposed_bounds_upstream.c": (
        f"https://raw.githubusercontent.com/darktable-org/darktable/{BOUNDS_COMMIT}/src/iop/hlreconstruct/opposed.c",
        "87ad20a06a3c21c3f47216ad152cbf3536c7c63e762963eba38cc0117062e886"),
}
XTRANS_BODY_SHA = "27ace026d3ed1ca575a721be81e92a2c419261c45f92f005c938f987255cd47d"
BOUNDS_SHA = "beb50a1d57757977d0d1dc6d3f0109add1d90d3375178d163a1c785f488a8c43"
TILE = np.array([[1, 0, 1, 1, 2, 1], [2, 1, 2, 0, 1, 0], [1, 0, 1, 1, 2, 1],
                 [1, 2, 1, 1, 0, 1], [0, 1, 0, 2, 1, 2], [1, 2, 1, 1, 0, 1]], np.uint8)


def encode_tile(tile):
    tile = np.asarray(tile)
    if (tile.shape != (6, 6) or tile.dtype.kind not in "iu"
            or not any(np.array_equal(tile, np.roll(TILE, (y, x), (0, 1))) for y in range(6) for x in range(6))):
        raise ValueError("Unsupported X-Trans layout; expected an exact phase of the qualified 6x6 tile")
    return "XT" + "".join(map(str, tile.reshape(-1).tolist()))


def channels(shape, tile):
    encode_tile(tile)
    h, w = shape
    return np.tile(np.asarray(tile, np.uint8), ((h + 5) // 6, (w + 5) // 6))[:h, :w]


def generated_sources(sources):
    take = opposed.function_slice
    math = (opposed.VENDOR / bayer.SOURCE_NAMES["src/common/math.h"]).read_bytes()
    header = (opposed.VENDOR / bayer.SOURCE_NAMES["src/common/darktable.h"]).read_bytes()
    if bayer.sha(math) != bayer.SOURCES["src/common/math.h"] or bayer.sha(header) != bayer.SOURCES["src/common/darktable.h"]:
        raise ValueError("Shared pinned helpers changed")
    math, header = math.decode(), header.decode()
    x, v = sources["demosaic_xtrans.c"], sources["demosaic_vng.c"]
    parts = [take(math, "static inline void dt_vector_max(", "static inline void dt_vector_max_nan("),
             take(math, "static inline void dt_vector_clipneg(", "static inline void dt_vector_clipneg_nan("),
             take(v, "/* taken from dcraw", "// VNG interpolate adapted"),
             x[:x.index("#undef TS") + len("#undef TS")]]
    body = "\n".join(parts).encode()
    if bayer.sha(body) != XTRANS_BODY_SHA:
        raise ValueError("Pinned Markesteijn extraction changed")
    tile = take(header, "#ifndef DT_MARKESTEIJN_TS", "#ifndef DT_FDC_TS")
    clamp = next(line for line in header.splitlines() if line.startswith("#define CLAMPS("))
    old = (opposed.VENDOR / "pinned_opposed.inc").read_bytes()
    if bayer.sha(old) != opposed.EXTRACTED_SHA256:
        raise ValueError("Pinned opposed extraction changed")
    old = old.decode()
    upstream = sources["opposed_bounds_upstream.c"]
    start, end = "static inline size_t _raw_to_cmap", "static inline char _mask_dilated"
    correction = take(upstream, start, end)
    bounded = old.replace(take(old, start, end), correction)
    if bounded.count("_raw_to_cmap(mwidth, row, col)") != 1:
        raise ValueError("Unexpected opposed call sites")
    bounded = bounded.replace("_raw_to_cmap(mwidth, row, col)", "_raw_to_cmap(mwidth, mheight, row, col)").encode()
    if bayer.sha(bounded) != BOUNDS_SHA:
        raise ValueError("Unexpected bounds-only upstream backport")
    return {"pinned_xtrans.inc": tile.encode() + clamp.encode() + b"\n" + body,
            "pinned_opposed_bounds.inc": bounded}


def provenance():
    sources = {}
    for name, (_, expected) in SOURCES.items():
        path = opposed.VENDOR / name
        if research_storage.is_link(path) or bayer.sha(path.read_bytes()) != expected:
            raise ValueError("Pinned X-Trans/bounds source changed")
        sources[name] = path.read_text(encoding="utf-8")
    generated = generated_sources(sources)
    for name, data in generated.items():
        path = opposed.VENDOR / name
        if research_storage.is_link(path) or path.read_bytes() != data:
            raise ValueError("Generated X-Trans/bounds source changed")
    return {"upstream_commit": opposed.COMMIT, "bounds_commit": BOUNDS_COMMIT, "sources": SOURCES,
            "generated_sha256": {name: bayer.sha(data) for name, data in generated.items()},
            "bounds_scope": "only upstream bounded lookup function and its caller; no other kernel arithmetic changed",
            "xtrans_passes": 3, "tile_size": 122, "single_thread": True, "shipping_dependency": False}


def prepare(output):
    bayer.provenance()
    if research_storage.is_link(opposed.VENDOR) or any(research_storage.is_link(p) for p in opposed.VENDOR.parents):
        raise ValueError("Linked source cache")
    sources = {}
    for name, (url, expected) in SOURCES.items():
        path = opposed.VENDOR / name
        if research_storage.is_link(path):
            raise ValueError("Linked source file")
        data = path.read_bytes() if path.exists() else urllib.request.urlopen(url, timeout=60).read()
        if bayer.sha(data) != expected:
            raise ValueError(f"Pinned source hash mismatch: {name}")
        if not path.exists():
            path.write_bytes(data)
        sources[name] = data.decode()
    for name, data in generated_sources(sources).items():
        path = opposed.VENDOR / name
        if research_storage.is_link(path) or (path.exists() and path.read_bytes() != data):
            raise ValueError("Refusing to overwrite changed generated source")
        if not path.exists():
            path.write_bytes(data)
    save_json(output / "report.json", provenance())


def run_kernel(field, tile, poison=True, fail_allocation=0):
    field = np.asarray(field)
    phase = encode_tile(tile)
    if (field.ndim != 2 or any(n < 36 or n > 16384 for n in field.shape) or field.size > 64000000
            or field.dtype.kind not in "fiu" or not np.isfinite(field).all() or (field < 0).any() or (field > 64).any()
            or type(poison) is not bool or type(fail_allocation) is not int or not 0 <= fail_allocation <= 32):
        raise ValueError("Invalid X-Trans input or controls")
    source = np.ascontiguousarray(field, dtype="<f4")
    payload = source.tobytes()
    command = [str(EXE), PROTOCOL, str(source.shape[1]), str(source.shape[0]), phase,
               "1", str(int(poison)), str(fail_allocation), "full-frame-v1"]
    result = subprocess.run(command, input=payload, capture_output=True, check=True)
    trace = json.loads(result.stderr)
    if (len(result.stdout) != source.size * 12 or trace.get("protocol") != PROTOCOL or trace.get("phase") != phase
            or trace.get("width") != source.shape[1] or trace.get("height") != source.shape[0]
            or not trace.get("source_unchanged") or not trace.get("buffer_guards_intact")
            or trace.get("source_fnv1a64") != bayer.fnv(payload) or trace.get("scratch_poison") != poison
            or trace.get("scale") != 1):
        raise ValueError("X-Trans worker protocol mismatch")
    rgb = np.frombuffer(result.stdout, dtype="<f4").reshape(*source.shape, 3).copy()
    if not np.isfinite(rgb).all() or (rgb < 0).any():
        raise ValueError("Invalid float X-Trans RGB")
    trace["source_sha256"] = bayer.sha(payload)
    return rgb, trace


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prepare", action="store_true", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    output = research_storage.validate_output(REPO, args.output)
    output.mkdir()
    prepare(output)
