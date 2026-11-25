"""Pinned upstream float Bayer demosaicing: isolated synthetic qualification only."""

import argparse
import hashlib
import json
import logging
from pathlib import Path
import subprocess
import sys
import time
import urllib.request

import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import opposed_reference as opposed
from tools import research_storage
from tools.halation_reference import save_json

COMMIT = opposed.COMMIT
BASE = opposed.BASE
VENDOR = opposed.VENDOR
EXE = opposed.BUILD / "Release/dfee_float_demosaic_reference.exe"
PROTOCOL = "dfee.float-demosaic.v1"
EXTRACTED_SHA256 = "3b03c392fe1a8d9e5e24a12f34c424c91d706a5816a2b128828871f1a498277f"
PHASES = {"RGGB": [[0, 1], [1, 2]], "GRBG": [[1, 0], [2, 1]],
          "GBRG": [[1, 2], [0, 1]], "BGGR": [[2, 1], [1, 0]]}
SOURCES = {
    "src/iop/demosaicing/rcd.c": "e36a4a9827bf3b3d06d7c543af072d23055fd86a8115236c85ec737ec70c91ed",
    "src/iop/demosaicing/ppg.c": "01ec9ed0feec4c004abc842c6b506cf07b6c45a4510a46f1ac816384d92ad53d",
    "src/iop/demosaicing/basics.c": "56951325c6b6b25ad9b9048d6e62e72ea4d1cda3577c7cc56f2b0419538a67b9",
    "src/common/math.h": "74354b19316ac70372d5216eda7c691401859b14d33e86c446ab4f5583f46f42",
    "src/common/darktable.h": "a152069e57cacc7650acbd0fa63729638abc64917a01a64303939c79f9ba998b",
    "LICENSE": opposed.SOURCES["LICENSE"],
}
SOURCE_NAMES = {remote: ("LICENSE" if remote == "LICENSE" else f"demosaic_{Path(remote).name}")
                for remote in SOURCES}
LOG = logging.getLogger("float-demosaic")


def sha(data):
    return hashlib.sha256(data).hexdigest()


def extract(sources):
    """Exact pinned source spans, including the actual median and interpolation helpers."""
    take = opposed.function_slice
    basics = take(sources["basics.c"], "#define SWAP(a, b)", "#define SWAPmed")
    ppg = sources["ppg.c"].split("// clang-format off")[0]
    rcd = take(sources["rcd.c"], "/*\n    This file is part of darktable,", "#ifdef HAVE_OPENCL")
    # The box3 fallback is unrelated to the qualified Bayer RCD route; keep it
    # intact as upstream source and provide its standard CFA lookup shim.
    tile = take(sources["darktable.h"], "#ifndef DT_RCD_TILESIZE", "#ifndef DT_LMMSE_TILESIZE")
    math = sources["math.h"]
    clip = next(line for line in math.splitlines() if line.startswith("#define CLIP(x)"))
    interpolation = take(math, "static inline float sqrf(", "// Kahan summation algorithm")
    return (tile + "\n" + clip + "\n" + interpolation + basics + "\n" + ppg + "\n" + rcd).encode()


def prepare(output):
    if research_storage.is_link(VENDOR) or any(research_storage.is_link(p) for p in VENDOR.parents):
        raise ValueError("Linked source cache")
    VENDOR.mkdir(parents=True, exist_ok=True)
    sources = {}
    for remote, expected in SOURCES.items():
        path = VENDOR / SOURCE_NAMES[remote]
        legacy = VENDOR / Path(remote).name
        if research_storage.is_link(path) or (path.exists() and not path.is_file()):
            raise ValueError("Unsafe source cache file")
        # Source cache names must not shadow system headers such as <math.h>.
        if remote != "LICENSE" and not path.exists() and legacy.exists():
            if research_storage.is_link(legacy) or sha(legacy.read_bytes()) != expected:
                raise ValueError("Unsafe legacy cache migration")
            legacy.replace(path)
        data = path.read_bytes() if path.exists() else urllib.request.urlopen(BASE + remote, timeout=60).read()
        if sha(data) != expected:
            raise ValueError(f"Pinned source hash mismatch: {remote}")
        if not path.exists():
            path.write_bytes(data)
        sources[Path(remote).name] = data.decode("utf-8")
    generated = extract(sources)
    if sha(generated) != EXTRACTED_SHA256:
        raise ValueError("Unexpected pinned extraction hash")
    include = VENDOR / "pinned_demosaic.inc"
    if research_storage.is_link(include) or research_storage.is_link(VENDOR / "demosaic-manifest.json"):
        raise ValueError("Linked generated source or manifest")
    if include.exists() and include.read_bytes() != generated:
        raise ValueError("Extracted source changed; do not silently overwrite")
    if not include.exists():
        include.write_bytes(generated)
    manifest = {"schema": "dfee.float-demosaic-source.v1", "upstream_commit": COMMIT,
                "sources": SOURCES, "cache_files": SOURCE_NAMES,
                "extracted_sha256": sha(generated), "tile_size": 112,
                "license": "GPL-3.0-or-later; isolated research only", "shipping_dependency": False,
                "extraction": "exact RCD CPU, PPG, pre-median, interpolation and tile-definition spans"}
    save_json(VENDOR / "demosaic-manifest.json", manifest)
    save_json(output / "report.json", manifest)


def provenance():
    manifest = json.loads((VENDOR / "demosaic-manifest.json").read_text())
    if (manifest["sources"] != SOURCES or manifest["upstream_commit"] != COMMIT
            or manifest["cache_files"] != SOURCE_NAMES or manifest["tile_size"] != 112
            or manifest["extracted_sha256"] != EXTRACTED_SHA256):
        raise ValueError("Unexpected pinned demosaic provenance")
    sources = {}
    for remote, expected in SOURCES.items():
        data = (VENDOR / SOURCE_NAMES[remote]).read_bytes()
        if sha(data) != expected:
            raise ValueError("Pinned source changed")
        sources[Path(remote).name] = data.decode()
    generated = extract(sources)
    if (sha(generated) != EXTRACTED_SHA256
            or (VENDOR / "pinned_demosaic.inc").read_bytes() != generated):
        raise ValueError("Extracted demosaic code changed")
    return manifest


def colors(shape, phase):
    if phase not in PHASES:
        raise ValueError("Unsupported Bayer phase")
    yy, xx = np.indices(shape)
    return np.asarray(PHASES[phase], dtype=np.uint8)[yy % 2, xx % 2]


def fnv(data):
    value = 14695981039346656037
    for byte in data:
        value = ((value ^ byte) * 1099511628211) & ((1 << 64) - 1)
    return f"{value:016x}"


def run_kernel(field, phase="RGGB", scale=1, poison=True, fail_allocation=0, full_frame=False):
    field = np.asarray(field)
    if (type(full_frame) is not bool or field.ndim != 2
            or any(n < 32 or n > (16384 if full_frame else 2048) for n in field.shape)
            or field.size > 64000000
            or field.dtype.kind not in "fiu" or not np.isfinite(field).all()
            or np.any(field < 0) or np.any(field > 64) or phase not in PHASES
            or not isinstance(scale, (int, float, np.integer, np.floating)) or isinstance(scale, (bool, np.bool_))
            or not np.isfinite(scale) or not .125 <= scale <= 8
            or not isinstance(poison, bool) or type(fail_allocation) is not int
            or not 0 <= fail_allocation <= 32):
        raise ValueError("Invalid float demosaic input or controls")
    source = np.ascontiguousarray(field, dtype="<f4")
    payload = source.tobytes()
    command = [str(EXE), PROTOCOL, str(source.shape[1]), str(source.shape[0]), phase,
               str(float(scale)), str(int(poison)), str(fail_allocation)]
    if full_frame:
        command.append("full-frame-v1")
    result = subprocess.run(command, input=payload, capture_output=True, check=True)
    if len(result.stdout) != source.size * 3 * 4:
        raise ValueError("Float RGB protocol length mismatch")
    trace = json.loads(result.stderr)
    if (trace.get("protocol") != PROTOCOL or not trace.get("source_unchanged")
            or not trace.get("buffer_guards_intact") or trace.get("source_fnv1a64") != fnv(payload)
            or trace.get("width") != source.shape[1] or trace.get("height") != source.shape[0]
            or trace.get("phase") != phase or np.float32(trace.get("scale")) != np.float32(scale)
            or trace.get("scratch_poison") != poison):
        raise ValueError("Unexpected float demosaic trace")
    output = np.frombuffer(result.stdout, dtype="<f4").reshape(*source.shape, 3).copy()
    if not np.isfinite(output).all() or np.any(output < 0):
        raise ValueError("Invalid float RGB output")
    trace["source_sha256"] = sha(payload)
    return output, trace


def metrics(rgb, field, phase):
    yy, xx = np.indices(field.shape)
    sampled = rgb[yy, xx, colors(field.shape, phase)]
    return {"minimum_rgb": rgb.min(axis=(0, 1)).astype(float).tolist(),
            "maximum_rgb": rgb.max(axis=(0, 1)).astype(float).tolist(),
            "observed_site_max_error": float(np.abs(sampled - field).max()),
            "above_one_channels": int(np.count_nonzero(rgb > 1)),
            "output_sha256": sha(rgb.astype("<f4").tobytes())}


def evaluate(output):
    manifest = provenance()
    report = {"schema": "dfee.float-demosaic-controls.v1", "status": "running",
              "upstream": manifest, "protocol": PROTOCOL, "cases": [], "failures": [],
              "executable_sha256": sha(EXE.read_bytes()), "runner_sha256": sha(Path(__file__).read_bytes()),
              "kernel_shim_sha256": sha((REPO / "cpp_engine/tools/float_demosaic_kernel.c").read_bytes()),
              "worker_sha256": sha((REPO / "cpp_engine/tools/float_demosaic_reference.cpp").read_bytes()),
              "normalization": "fixed unit scale, no per-image maximum normalization",
              "reconstruction_applied": False, "app_changed": False,
              "scope": "authored Bayer only, not X-Trans or actual RAW qualification",
              "tile_size": 112, "tile_valid_stride": 92,
              "memory_checks": "64-byte allocation guards, NaN output fill, scratch poison, not a sanitizer"}
    started = time.perf_counter()
    profiles = []
    spatial_reviews = []

    def record(name, field, phase, truth=None):
        source = field.copy()
        rgb, trace = run_kernel(field, phase)
        if not np.array_equal(field, source):
            raise ValueError("Python input mutated")
        item = {"name": name, "phase": phase, "shape": list(field.shape),
                "metrics": metrics(rgb, field, phase), "trace": trace}
        if truth is not None:
            error = np.abs(rgb - truth)
            item["truth_max_error"] = float(error.max())
            item["truth_mean_error"] = float(error.mean())
            if not np.allclose(rgb, truth, atol=2e-5, rtol=2e-5):
                report["failures"].append({"name": name, "phase": phase, "reason": "uniform field changed"})
            if not np.count_nonzero(truth) and np.count_nonzero(rgb):
                report["failures"].append({"name": name, "phase": phase, "reason": "black not exactly zero"})
        if item["metrics"]["observed_site_max_error"] > 2e-5 * max(1, float(field.max())):
            report["failures"].append({"name": name, "phase": phase, "reason": "observed CFA sample changed"})
        report["cases"].append(item)
        return rgb

    for phase in PHASES:
        shape = (129, 137)
        cfa = colors(shape, phase)
        for level in (0, .01, .5, 1, 2, 4, 16):
            for tint, color in (("neutral", [1, 1, 1]), ("colored", [.7, .35, 1])):
                truth = np.broadcast_to(np.asarray(color, np.float32) * level, (*shape, 3))
                field = np.take_along_axis(truth, cfa[..., None], axis=2)[..., 0].copy()
                record(f"uniform_{tint}_{level:g}", field, phase, truth)
        yy, xx = np.indices(shape)
        scenes = {
            "neutral_ramp": np.broadcast_to((.01 + 3.99 * xx / (shape[1] - 1))[..., None], (*shape, 3)),
            "neutral_edge": np.broadcast_to(np.where(xx < 66, .02, 4)[..., None], (*shape, 3)),
            "colored_edge": np.where((xx < 66)[..., None], [.99, .05, .99], [1.2, 2.4, 1.44]),
            "fine_texture": (.02 + ((xx * 37 + yy * 19) % 97) / 97 * 3)[..., None] * np.array([.5, 1, .6]),
        }
        for name, truth in scenes.items():
            field = np.take_along_axis(truth, cfa[..., None], axis=2)[..., 0].astype(np.float32)
            rgb = record(name, field, phase)
            repeated, _ = run_kernel(field, phase)
            if not np.array_equal(rgb, repeated):
                report["failures"].append({"name": name, "phase": phase, "reason": "nondeterministic output"})
            unpoisoned, _ = run_kernel(field, phase, poison=False)
            if not np.array_equal(rgb, unpoisoned):
                report["failures"].append({"name": name, "phase": phase, "reason": "scratch initialization affected output"})
            sensitivity = []
            for scale in (.25, 4):
                other, _ = run_kernel(field, phase, scale=scale)
                delta = np.abs(rgb - other)
                sensitivity.append({"normalization_scale": scale, "max_error": float(delta.max()),
                                    "mean_error": float(delta.mean())})
            doubled, _ = run_kernel(field * 2, phase)
            item = report["cases"][-1]
            item["normalization_sensitivity"] = sensitivity
            item["exposure_double_max_error"] = float(np.abs(doubled / 2 - rgb).max())
            if name in ("neutral_edge", "colored_edge"):
                low, high = truth.min(axis=(0, 1)), truth.max(axis=(0, 1))
                outside = np.maximum(low - rgb, rgb - high)
                item["edge_overshoot_rgb"] = np.maximum(0, outside.max(axis=(0, 1))).astype(float).tolist()
                item["edge_upper_overshoot_rgb"] = np.maximum(0, rgb.max(axis=(0, 1)) - high).astype(float).tolist()
                item["edge_undershoot_rgb"] = np.maximum(0, low - rgb.min(axis=(0, 1))).astype(float).tolist()
                affected = np.any(outside > 1e-4, axis=2)
                positions = np.nonzero(affected)[1]
                item["overshoot_x_extent"] = [int(positions.min()), int(positions.max())] if positions.size else None
                item["interior_edge_overshoot_rgb"] = np.maximum(
                    0, outside[13:-13, 13:-13].max(axis=(0, 1))).astype(float).tolist()
            if phase == "RGGB" and name in ("neutral_ramp", "neutral_edge", "colored_edge"):
                row = shape[0] // 2
                profiles.append({"name": name, "row_index": row, "known_row": truth[row].tolist(),
                                 "rendered_row": rgb[row].astype(float).tolist()})
                if name == "colored_edge":
                    profiles.append({"name": "colored_edge_outer_row", "row_index": 0,
                                     "known_row": truth[0].tolist(), "rendered_row": rgb[0].astype(float).tolist()})
            if name == "colored_edge":
                spatial_reviews.append((phase, np.abs(rgb - truth).max(axis=2)))
        for location in ((0, 0), (8, 8), (64, 64), (shape[0] - 1, shape[1] - 1)):
            field = np.zeros(shape, np.float32)
            field[location] = 4
            rgb = record(f"impulse_{location[0]}_{location[1]}", field, phase)
            report["cases"][-1]["impulse_sum_rgb"] = rgb.sum(axis=(0, 1), dtype=np.float64).tolist()
            active_y, active_x = np.nonzero(np.any(rgb > 1e-6, axis=2))
            report["cases"][-1]["impulse_active_extent_xyxy"] = [
                int(active_x.min()), int(active_y.min()), int(active_x.max()), int(active_y.max())]
            report["cases"][-1]["impulse_max_axis_distance"] = int(max(
                np.abs(active_y - location[0]).max(), np.abs(active_x - location[1]).max()))
        for shape in ((32, 32), (33, 35), (111, 113), (112, 112), (113, 115), (203, 205), (217, 223), (511, 517)):
            cfa = colors(shape, phase)
            truth = np.broadcast_to(np.array([2, 1.25, 3], np.float32), (*shape, 3))
            record("odd_partial_tile_uniform", truth[np.indices(shape)[0], np.indices(shape)[1], cfa], phase, truth)
        shape = (337, 359)
        yy, xx = np.indices(shape)
        plane = (.1 + .007 * xx + .004 * yy).astype(np.float32)
        rgb = record("multi_tile_affine_neutral", plane, phase)
        error = np.abs(rgb - plane[..., None]).max(axis=2)
        seams = np.zeros(shape, dtype=bool)
        for seam in range(102, max(shape), 92):
            seams[max(0, seam-1):seam+2, :] = True
            seams[:, max(0, seam-1):seam+2] = True
        interior = (xx >= 13) & (yy >= 13) & (xx < shape[1]-13) & (yy < shape[0]-13)
        report["cases"][-1]["seam_profile"] = {
            "seam_band_interior_max_error": float(error[seams & interior].max()),
            "nonseam_interior_max_error": float(error[~seams & interior].max()),
            "middle_row_error": error[shape[0] // 2].astype(float).tolist()}
        unpoisoned, _ = run_kernel(plane, phase, poison=False)
        if not np.array_equal(rgb, unpoisoned):
            report["failures"].append({"name": "multi_tile_affine_neutral", "phase": phase,
                                       "reason": "scratch initialization affected seam output"})

    report["profiles"] = profiles
    report["review_status"] = "requires_manual_review"
    report["known_limits"] = [
        "Directional demosaicing is not exactly exposure-linear or normalization invariant",
        "Hard colored transitions show interpolation overshoot; quantify borders separately",
        "No reconstructed exposure, actual RAW, X-Trans or camera calibration tested",
    ]
    report["elapsed_seconds"] = time.perf_counter() - started
    report["status"] = "numerical_complete"
    report["decision"] = "HOLD: numerical failure" if report["failures"] else "numerical gates passed; manual profile review required"
    save_json(output / "report.json", report)
    plot_profiles(output, profiles)
    plot_spatial_errors(output, spatial_reviews)
    import cv2
    report["comparisons"] = []
    for name in ("profiles.png", "colored-edge-errors.png"):
        path = output / name
        image = cv2.imread(str(path), cv2.IMREAD_UNCHANGED)
        if image is None or image.ndim != 3 or np.ptp(image) == 0:
            raise ValueError("Unreadable or blank diagnostic figure")
        report["comparisons"].append({"file": name, "sha256": sha(path.read_bytes()),
                                      "bytes": path.stat().st_size, "shape": list(image.shape)})
    report["status"] = "complete" if not report["failures"] else "failed_numerical_gate"
    save_json(output / "report.json", report)
    LOG.info("%s: %d cases, %d failures", report["decision"], len(report["cases"]), len(report["failures"]))
    if report["failures"]:
        raise ValueError(f"Float demosaic qualification has {len(report['failures'])} failures")


def plot_profiles(output, profiles):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    fig, axes = plt.subplots(len(profiles), 1, figsize=(10, 10), constrained_layout=True)
    for axis, profile in zip(axes, profiles):
        truth, rgb = np.asarray(profile["known_row"]), np.asarray(profile["rendered_row"])
        for channel, color in enumerate(("r", "g", "b")):
            axis.plot(truth[:, channel], color=color, linestyle=":", alpha=.5)
            axis.plot(rgb[:, channel], color=color, linewidth=1)
        axis.set_title(f"{profile['name']} (row {profile['row_index']}; dotted truth, solid estimate)")
        axis.set_ylabel("Relative camera exposure")
        axis.grid(alpha=.2)
    fig.savefig(output / "profiles.png", dpi=110)
    plt.close(fig)


def plot_spatial_errors(output, reviews):
    import matplotlib.pyplot as plt
    fig, axes = plt.subplots(2, 2, figsize=(9, 8), constrained_layout=True)
    for axis, (phase, error) in zip(axes.flat, reviews):
        rendered = axis.imshow(error, vmin=0, vmax=1.1, cmap="magma", interpolation="nearest")
        axis.set_title(f"{phase}: max channel error, full frame")
        axis.set_xlabel("CFA column")
        axis.set_ylabel("CFA row")
    fig.colorbar(rendered, ax=axes, label="Absolute relative camera exposure error")
    fig.savefig(output / "colored-edge-errors.png", dpi=110)
    plt.close(fig)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("prepare", "evaluate"))
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    output = research_storage.validate_output(REPO, args.output)
    output.mkdir()
    try:
        LOG.info("%s: %s", args.action, output)
        (prepare if args.action == "prepare" else evaluate)(output)
    except Exception as error:
        save_json(output / "failure.json", {"status": "failed", "error": str(error)})
        LOG.exception("Float demosaic reference failed")
        raise


if __name__ == "__main__":
    logging.basicConfig(level=logging.INFO, format="%(name)s: %(message)s")
    main()
