"""Pinned, isolated darktable CPU-kernel research. Never imports or changes app defaults."""

import argparse
import hashlib
import json
import logging
from pathlib import Path
import subprocess
import sys
import urllib.request

import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import research_storage
from tools.halation_reference import save_json

COMMIT = "3c17b2976793303c186a5f64e8c9635ecf8b15d3"
BASE = f"https://raw.githubusercontent.com/darktable-org/darktable/{COMMIT}/"
SOURCES = {
    "src/iop/hlreconstruct/opposed.c": "d38cff77d2dd37ea314811f4644dc469a96984ec482ba85a798f7c0aaa33af71",
    "src/iop/hlreconstruct/segbased.c": "100b71bb13b8165de97f0b791e01dfb66f9c14f1eae19039edfbb21377cfc25c",
    "LICENSE": "8ceb4b9ee5adedde47b31e975c1d90c73ad27b6b165a1dcd80c7c545eb65b903",
}
BUILD = REPO / "cpp_engine/out/build/windows-msvc-vcpkg"
VENDOR = BUILD / "research-vendor/darktable-opposed"
EXE = BUILD / "Release/dfee_opposed_reference.exe"
EXTRACTED_SHA256 = "d7131f349ecec4f8e6a00af521f2893e35d5f3600652698a33493da491d5d708"
LOG = logging.getLogger("opposed-reference")


def sha(data):
    return hashlib.sha256(data).hexdigest()


def function_slice(source, start, end):
    """Exact pinned function spans, not an algorithm translation or general C parser."""
    if source.count(start) != 1 or source.count(end) != 1:
        raise ValueError("Pinned source markers changed")
    first, last = source.index(start), source.index(end)
    if last <= first:
        raise ValueError("Invalid source span")
    return source[first:last]


def prepare(output):
    if research_storage.is_link(VENDOR) or any(research_storage.is_link(p) for p in VENDOR.parents):
        raise ValueError("Linked dependency destination")
    VENDOR.mkdir(parents=True, exist_ok=True)
    sources = {}
    for remote, expected in SOURCES.items():
        path = VENDOR / Path(remote).name
        data = path.read_bytes() if path.exists() else urllib.request.urlopen(BASE + remote, timeout=60).read()
        if sha(data) != expected:
            raise ValueError(f"Pinned source hash mismatch: {remote}")
        if not path.exists():
            path.write_bytes(data)
        sources[remote] = data.decode("utf-8")
    opposed, segments = sources["src/iop/hlreconstruct/opposed.c"], sources["src/iop/hlreconstruct/segbased.c"]
    header = opposed[:opposed.index("/* The refavg")]
    parts = [
        function_slice(opposed, "static dt_hash_t _opposed_hash", "static inline float _calc_linear_refavg"),
        function_slice(opposed, "static inline size_t _raw_to_cmap", "// A slightly modified version for sraws"),
        function_slice(segments, "static inline float _calc_refavg", "static void _initial_gradients"),
        function_slice(opposed, "static float *_process_opposed", "#ifdef HAVE_OPENCL"),
    ]
    generated = (header + "\n" + "\n".join(parts)).encode("utf-8")
    if sha(generated) != EXTRACTED_SHA256:
        raise ValueError("Unexpected extracted source hash")
    include = VENDOR / "pinned_opposed.inc"
    if include.exists() and include.read_bytes() != generated:
        raise ValueError("Cached extracted functions differ; do not silently overwrite")
    if not include.exists():
        include.write_bytes(generated)
    manifest = {"schema": "dfee.opposed-source.v1", "upstream_commit": COMMIT,
                "license": "GPL-3.0-or-later; standalone research executable only",
                "sources": SOURCES, "extracted_sha256": sha(generated),
                "extraction": "four exact source spans, unmodified CPU arithmetic",
                "cache": str(VENDOR), "shipping_dependency": False}
    save_json(VENDOR / "manifest.json", manifest)
    save_json(output / "report.json", manifest)


def cfa_colors(shape):
    yy, xx = np.indices(shape)
    return np.where(yy % 2, np.where(xx % 2, 2, 1), np.where(xx % 2, 1, 0))


def run_kernel(camera_cfa, colors, gains, threshold):
    field = np.asarray(camera_cfa, np.float32)
    colors = np.asarray(colors)
    if (field.ndim != 2 or any(n < 36 or n > 1024 or n % 6 for n in field.shape)
            or colors.shape != field.shape or colors.dtype.kind not in "iu"
            or not np.array_equal(colors, cfa_colors(field.shape))
            or not np.isfinite(field).all()
            or np.any(field < 0) or not np.isfinite(threshold) or threshold <= 0 or threshold > 2):
        raise ValueError("Malformed CFA input")
    gains = np.asarray(gains, np.float32)
    if (gains.shape != (3,) or not np.isfinite(gains).all() or np.any(gains < .001)
            or np.any(gains > 1) or abs(float(gains.max())-1) > 1e-6):
        raise ValueError("Malformed WB gains")
    balanced = np.ascontiguousarray(field * gains[colors], dtype="<f4")
    command = [str(EXE), str(field.shape[1]), str(field.shape[0]), str(float(threshold)),
               *[str(float(g)) for g in gains]]
    result = subprocess.run(command, input=balanced.tobytes(), capture_output=True, check=True)
    if len(result.stdout) != balanced.nbytes:
        raise ValueError("Kernel protocol length mismatch")
    output = np.frombuffer(result.stdout, dtype="<f4").reshape(field.shape).copy()
    if not np.isfinite(output).all():
        raise ValueError("Nonfinite upstream result")
    below_threshold = balanced < np.float32(threshold) * gains[colors]
    if not np.array_equal(output[below_threshold].view("<u4"), balanced[below_threshold].view("<u4")):
        raise ValueError("Upstream altered a below-threshold CFA site")
    return output / gains[colors], result.stderr.decode().strip()


def evaluate(output):
    manifest = json.loads((VENDOR / "manifest.json").read_text())
    if manifest["sources"] != SOURCES or manifest["upstream_commit"] != COMMIT:
        raise ValueError("Unexpected upstream provenance")
    for remote, expected in SOURCES.items():
        if sha((VENDOR / Path(remote).name).read_bytes()) != expected:
            raise ValueError("Cached upstream source changed")
    if (manifest["extracted_sha256"] != EXTRACTED_SHA256
            or sha((VENDOR / "pinned_opposed.inc").read_bytes()) != EXTRACTED_SHA256):
        raise ValueError("Extracted source changed")
    if not EXE.is_file():
        raise ValueError("Build the standalone dfee_opposed_reference target first")
    size = 192
    yy, xx = np.indices((size, size))
    colors = cfa_colors((size,size))
    values = (("moderate_magenta", [.7,.05,.7]), ("near_ceiling_magenta", [.99,.05,.99]),
              ("near_ceiling_equal_codes", [.99,.99,.99]), ("near_ceiling_blue", [.05,.2,.99]),
              ("near_ceiling_red", [.99,.25,.05]), ("authored_skin_like", [.55,.35,.22]),
              ("black", [0,0,0]))
    report = {"schema": "dfee.opposed-controls.v1", "status": "running", "upstream": manifest,
              "executable_sha256": sha(EXE.read_bytes()), "cases": [], "app_changed": False,
              "runner_sha256": sha(Path(__file__).read_bytes()),
              "shim_sha256": sha((REPO / "cpp_engine/tools/opposed_reference.cpp").read_bytes()),
              "numpy_version": np.__version__,
              "metrics_interior_margin_pixels": 16,
              "profiles_include_outer_border": True,
              "domain": "WB-balanced RGGB CFA, before demosaicing; late chromatic correction disabled",
              "thresholds": {"upstream_default": .987, "authored_nominal_ceiling": 1.0},
              "limits": ["Not end-to-end darktable parity", "Authored camera coordinates, not measured spectra",
                         "Real RAW clipping masks and X-Trans are not qualified here"]}
    for white in ([.5,1,.6], [.85,1,.35]):
        gains = 1 / np.asarray(white)
        gains /= gains.max()
        scenes = [(label, np.broadcast_to(rgb, (size,size,3)).copy(), None) for label, rgb in values]
        for name, exposure in (("neutral_partial_clip",1.5), ("neutral_full_clip",2.8)):
            scenes.append((name, np.broadcast_to(np.asarray(white)*exposure, (size,size,3)).copy(), None))
        for phase in range(4):
            field = np.broadcast_to([.99,.05,.99], (size,size,3)).copy()
            field[:,size//2+phase:] = np.asarray(white)*2.8
            scenes.append(("clipped_neutral_next_to_valid_magenta",field,phase))
        exposure_ramp = .1 + 2.7 * xx / (size-1)
        scenes.append(("neutral_exposure_ramp",exposure_ramp[...,None]*np.asarray(white),None))
        two_lights = exposure_ramp[...,None] * np.asarray(white)
        two_lights[size//2:] *= np.array([1,.6,.35])
        scenes.append(("two_different_clipped_colors",two_lights,None))
        for label, truth, phase in scenes:
            known = np.take_along_axis(truth, colors[...,None], axis=2)[...,0]
            # Same authored 12-bit corrected range/rounding as the LibRaw controls.
            observed = (np.rint(np.minimum(known,1)*4095)/4095).astype(np.float32)
            original = observed.tobytes()
            for setting, threshold in report["thresholds"].items():
                estimate, trace = run_kernel(observed,colors,gains,threshold)
                delta = np.abs(estimate-observed)
                interior = np.zeros_like(observed, dtype=bool)
                interior[16:-16,16:-16] = True
                valid = (known < 1) & interior
                before_error = np.abs(observed-known)
                after_error = np.abs(estimate-known)
                item = {"label": label, "edge_phase": phase, "camera_white": white,
                        "threshold_policy": setting, "effective_unbalanced_threshold": threshold,
                        "source_unchanged": observed.tobytes() == original,
                        "changed_valid_sites_above_1e_6": int(np.count_nonzero((delta>1e-6)&valid)),
                        "valid_max_abs_alteration": float(delta[valid].max()) if valid.any() else None,
                        "control_mean_abs_error_against_authored_truth": float(before_error[interior].mean()),
                        "estimate_mean_abs_error_against_authored_truth": float(after_error[interior].mean()),
                        "estimated_camera_sites_above_one": int(np.count_nonzero(estimate>1)),
                        "below_threshold_balanced_sites_bit_exact": True,
                        "upstream_trace": trace}
                clipped = (known >= 1) & interior
                item["clipped_site_mean_abs_error"] = float(after_error[clipped].mean()) if clipped.any() else None
                if label == "two_different_clipped_colors":
                    # Removing the other light is a causality control for global chroma sharing.
                    solo = truth.copy()
                    solo[size//2:] = 0
                    solo_known = np.take_along_axis(solo,colors[...,None],axis=2)[...,0]
                    solo_observed = (np.rint(np.minimum(solo_known,1)*4095)/4095).astype(np.float32)
                    solo_result, _ = run_kernel(solo_observed,colors,gains,threshold)
                    region = np.s_[16:size//2-16,16:-16]
                    item["remote_color_changes_retained_light_max_abs"] = float(
                        np.max(np.abs(estimate[region]-solo_result[region])))
                if label == "neutral_exposure_ramp":
                    item["profile"] = [
                        {"x": x, "camera_truth": [float(known[:,x:x+2][colors[:,x:x+2]==c].mean()) for c in range(3)],
                         "control": [float(observed[:,x:x+2][colors[:,x:x+2]==c].mean()) for c in range(3)],
                         "estimate": [float(estimate[:,x:x+2][colors[:,x:x+2]==c].mean()) for c in range(3)]}
                        for x in range(0,size,2)]
                if not item["source_unchanged"] or (label == "black" and np.any(estimate)):
                    raise ValueError("Source mutation or nonzero black")
                report["cases"].append(item)
            save_json(output / "report.json", report)
    report["decision"] = "hold_for_clipping_evidence_and_real_raw_integration"
    report["profile_chart"] = plot_profiles(report, output)
    report["status"] = "complete"
    save_json(output / "report.json", report)


def plot_profiles(report, output):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    fig, axes = plt.subplots(2,2, figsize=(11,7), sharex=True, sharey=True, constrained_layout=True)
    ramps = [item for item in report["cases"] if item["label"] == "neutral_exposure_ramp"]
    for axis, item in zip(axes.ravel(),ramps):
        data = item["profile"]
        for c, color in enumerate(("#b13636", "#27834b", "#365fa7")):
            x = [p["x"] for p in data]
            axis.plot(x,[p["camera_truth"][c] for p in data],color=color,linestyle=":",linewidth=1)
            axis.plot(x,[p["estimate"][c] for p in data],color=color,linewidth=1.5)
        axis.set_title(f"White {item['camera_white']} / {item['threshold_policy']}", fontsize=9)
        axis.set_xlabel("Native CFA x (two-column means)")
        axis.set_ylabel("Unbalanced camera coordinate")
        axis.grid(alpha=.2)
    fig.suptitle("Authored neutral ramp: dotted truth, solid upstream estimate; not photographic rendering", fontsize=11)
    fig.savefig(output / "ramp-profiles.png",dpi=120)
    plt.close(fig)
    import cv2
    chart = cv2.imread(str(output / "ramp-profiles.png"),cv2.IMREAD_UNCHANGED)
    if chart is None or chart.size == 0 or chart.std() == 0:
        raise ValueError("Blank or missing profile chart")
    return {"file": "ramp-profiles.png", "sha256": sha((output / "ramp-profiles.png").read_bytes()),
            "shape": list(chart.shape), "matplotlib_version": matplotlib.__version__}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("prepare", "evaluate"))
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    output = research_storage.validate_output(REPO, args.output)
    output.mkdir()
    LOG.info("%s: output=%s", args.action, output)
    try:
        (prepare if args.action == "prepare" else evaluate)(output)
    except Exception as error:
        save_json(output / "failure.json", {"status": "failed", "action": args.action, "error": str(error)})
        LOG.exception("%s failed", args.action)
        raise


if __name__ == "__main__":
    logging.basicConfig(level=logging.INFO, format="%(name)s: %(message)s")
    main()
