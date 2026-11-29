"""Qualify existing exposure-dependent casts; controls are NOT Gold 200 parameters."""

import argparse
import json
import logging
from pathlib import Path
import subprocess
import sys

import numpy as np
from PIL import Image, ImageDraw

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import raw_baseline_reference as baseline
from tools import float_raw_reference as raw
from tools import research_storage
from tools.character_foundation_reference import ColorMetrology
from tools.clipped_highlight_reference import digest, load_crop, panel
from tools.film_character_reference import write_png
from tools.halation_reference import save_json
from tools.kodachrome64_shoulder_reference import archive_report
from tools.tone_readout_reference import prune_proxies

EXE = REPO / "cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_character_cast_reference.exe"
NAMES = ("off", "constant", "exposure", "disabled")
VISIBLE = NAMES[:3]
LOG = logging.getLogger("gold200-cast-foundation")
PHOTOS = {
    "flower": ("9503186366.rw2", 2.),
    "portrait": ("free raws from www.signatureedits.com - tag @signatureeditsco DAO_5332.nef", 1.),
}


def native_samples(samples, film_ev=0., tone=False):
    values = np.asarray(samples, np.float32)
    if (values.ndim != 2 or values.shape[1] != 3 or not 1 <= len(values) <= 20000
            or not np.isfinite(values).all() or np.max(np.abs(values)) > 1e20
            or type(film_ev) not in (int, float) or not np.isfinite(film_ev)
            or abs(film_ev) > 16 or type(tone) is not bool):
        raise ValueError("Invalid finite RGB, exposure or tone controls")
    result = subprocess.run([str(EXE), "--samples"], input=json.dumps({
        "schema": "dfee.cast-samples.v1", "samples": values.tolist(),
        "film_ev": film_ev, "tone": tone}), text=True, capture_output=True, check=True)
    data = json.loads(result.stdout)
    if (data.get("schema") != "dfee.cast-controls.v1" or set(data["rows"]) != set(NAMES)
            or set(data["profiles"]) != set(NAMES) or data.get("film_ev") != film_ev
            or data.get("tone") is not tone or data.get("stock_calibrated") is not False
            or data.get("app_changed") is not False):
        raise ValueError("Unexpected native cast response")
    exposed = (values.astype(float) * 2.**film_ev).astype(np.float32)
    for name in NAMES:
        rows = data["rows"][name]
        if len(rows) != len(values):
            raise ValueError("Missing cast samples")
        if (not np.array_equal([r["input"] for r in rows], values)
                or not np.array_equal([r["exposed"] for r in rows], exposed)):
            raise ValueError("Cast study altered source or applied exposure incorrectly")
    return data


def weights(ev):
    ev = np.asarray(ev, float)
    centres = np.array([-4.5, -3, -1.5, 0, 1.5, 3, 4.5])
    w = np.exp(-((ev[:, None]-centres)/.85)**2/2)
    w[ev <= -4.5, 0] = 1
    w[ev >= 4.5, 6] = 1
    return np.column_stack((w[:, 0]+w[:, 1]+w[:, 2]/2,
        w[:, 2]/2+w[:, 3]+w[:, 4]/2, w[:, 4]/2+w[:, 5]+w[:, 6]))/w.sum(axis=1)[:, None]


def swatches(meter):
    directions = [(0., 0.)] + [(c, float(h)) for c in (.025, .08, .25, .6) for h in range(0, 360, 5)]
    matrix = np.asarray(meter.provenance["scene_to_XYZ_D65"])
    coordinates, samples = [], []
    for ev in np.arange(-8, 6.01, .5):
        for chroma, hue in directions:
            angle = np.deg2rad(hue)
            xyz = meter.colour.Oklab_to_XYZ([.55, .55*chroma*np.cos(angle), .55*chroma*np.sin(angle)])
            rgb = np.linalg.solve(matrix, xyz)
            y = rgb @ baseline.PROPHOTO_TO_PCS[1]
            if y <= 0:
                raise ValueError("Authored swatch has nonpositive exposure")
            samples.append(rgb * (.18*2.**float(ev)/y))
            coordinates.append((float(ev), chroma, hue))
    return coordinates, np.asarray(samples, np.float32)


def verify_algebra(data):
    maxima = {}
    for name in NAMES:
        rows = data["rows"][name]
        pre = np.asarray([r["precast_oklab"] for r in rows])
        actual = np.asarray([r["output_oklab"] for r in rows])
        expected = pre.copy()
        valid = np.array([not r["bypass"] and r["exposure_ev"] is not None for r in rows]) & (pre[:, 0] > 0)
        ev = np.array([r["exposure_ev"] if r["exposure_ev"] is not None else 0. for r in rows])
        exposed = np.asarray([r["exposed"] for r in rows])
        y = exposed @ baseline.PROPHOTO_TO_PCS[1]
        positive = y > 0
        if np.max(np.abs(ev[positive]-np.log2(y[positive]/.18)), initial=0.) > 1e-10:
            raise ValueError("Reported exposure differs from independent source luminance")
        native_weights = np.asarray([r["weights"] for r in rows])
        if np.max(np.abs(native_weights[positive]-weights(ev[positive])), initial=0.) > 3e-6:
            raise ValueError("Reported exposure weights differ from independent blend")
        zone = np.asarray(data["profiles"][name]["zone_cast_per_lightness"])
        if name != "disabled":
            k = weights(ev) @ zone
            expected[valid, 1:] += pre[valid, :1] * k[valid]
        error = float(np.max(np.abs(actual-expected)/np.maximum(1., np.abs(expected))))
        if not np.isfinite(actual).all() or error > 3e-6:
            raise ValueError(f"Independent cast/weight replay failed: {name}: {error}")
        maxima[name] = error
    return maxima


def numerical(view):
    meter = ColorMetrology()
    coords, source = swatches(meter)
    data = native_samples(source)
    replay = verify_algebra(data)
    for name in ("off", "disabled"):
        if not np.array_equal([r["output"] for r in data["rows"][name]], source):
            raise ValueError("Zero/disabled cast is not exact")
    ev = np.arange(-8, 6.001, 1/32)
    ramp = (.18*np.exp2(ev[:, None])*np.ones((1, 3))).astype(np.float32)
    dense = native_samples(ramp)
    verify_algebra(dense)
    loci, slopes = {}, {}
    for name in VISIBLE:
        rows = dense["rows"][name]
        pre = np.asarray([r["precast_oklab"] for r in rows])
        out = np.asarray([r["output_oklab"] for r in rows])
        drift = (out[:, 1:]-pre[:, 1:])/pre[:, :1]
        rate = np.diff(drift, axis=0)/(1/32)
        if np.max(np.linalg.norm(drift, axis=1)) > .01 or np.max(np.linalg.norm(rate, axis=1)) > .012:
            raise ValueError("Diagnostic cast exceeds predeclared magnitude/rate bounds")
        loci[name] = {"ev": ev[::8].tolist(), "increment_a_b_over_L": drift[::8].tolist()}
        slopes[name] = float(np.max(np.linalg.norm(rate, axis=1)))
    # A changed upstream tone must not select the cast from post-tone brightness.
    tone = native_samples(ramp, tone=True)
    verify_algebra(tone)
    for name in NAMES:
        if [r["weights"] for r in tone["rows"][name]] != [r["weights"] for r in dense["rows"][name]]:
            raise ValueError("Tone changed source-exposure cast selection")
    stress = native_samples([[0, 0, 0], [-1, -1, -1], [-.1, .2, 4], [8, .3, .2], [.999, 1, .96]])
    verify_algebra(stress)
    for name in NAMES:
        rows = stress["rows"][name]
        if rows[0]["output"] != [0, 0, 0] or rows[1]["output"] != [-1, -1, -1]:
            raise ValueError("Black/signed bypass failure")
        if max(rows[2]["output"]) <= 1:
            raise ValueError("HDR transport was clipped")
    # A power-of-two source shift exactly matches the native creative EV shift.
    base = np.array([[.18, .18, .18], [.02, .1, .4]], np.float32)
    shifted, prescaled = native_samples(base, 2.), native_samples(base*4)
    alone = native_samples(base[:1], 2.)
    for name in NAMES:
        if ([r["output"] for r in shifted["rows"][name]] != [r["output"] for r in prescaled["rows"][name]]
                or alone["rows"][name][0] != shifted["rows"][name][0]):
            raise ValueError("Exposure sum equivalence/locality failed")
    viewed = {}
    compensation = {}
    unshifted = native_samples(base)
    for name in VISIBLE:
        original = np.asarray([r["output"] for r in unshifted["rows"][name]])
        compensated = np.asarray([r["output"] for r in shifted["rows"][name]])/4
        compensation[name] = float(np.max(np.abs(original-compensated)))
    if max(compensation[n] for n in ("off", "constant")) > 2e-7 or compensation["exposure"] <= 1e-5:
        raise ValueError("Late exposure unexpectedly erases drift or changes constant cast")
    for name in VISIBLE:
        image = np.asarray([r["output"] for r in data["rows"][name]], np.float32).reshape(-1, 1, 3)
        before = baseline.array_sha256(image)
        shown = view.render(image)
        if before != baseline.array_sha256(image):
            raise ValueError("Viewing mutated scene samples")
        viewed[name] = shown[:, 0]
    return {"profiles": data["profiles"], "sample_count_per_control": len(coords),
        "matched_coordinate_replay_max_error": replay, "metrology": meter.provenance,
        "neutral_loci": loci, "maximum_cast_rate_per_ev": slopes,
        "compensated_material_max_delta": compensation,
        "bounds": {"increment_norm": .01, "rate_norm_per_ev": .012,
            "evidence": "authored_diagnostic_bounds_not_film_measurements"},
        "checks": {k: True for k in ("zero_disabled_exact", "black_signed_hdr", "independent_weights_and_cast_replay",
            "pre_tone_selection", "exposure_sum_equivalence", "locality", "view_source_immutable")}}, coords, viewed


def charts(output, report, coords, viewed):
    lookup = {c: i for i, c in enumerate(coords)}
    families = [("neutral", 0., 0.), ("skin-coordinate", .08, 45.), ("red", .25, 30.),
        ("yellow", .25, 105.), ("green", .25, 135.), ("cyan", .25, 195.),
        ("blue", .25, 255.), ("magenta", .25, 330.)]
    panels = []
    for name in VISIBLE:
        image = np.zeros((len(families)*24, 17*24, 3), np.float32)
        for y, (_, c, h) in enumerate(families):
            for x, ev in enumerate(np.arange(-4, 4.01, .5)):
                image[y*24:(y+1)*24, x*24:(x+1)*24] = viewed[name][lookup[float(ev), c, h]]
        panels.append(panel(image, f"{name}: diagnostic, not Gold; EV -4..+4"))
    write_png(output/"cast-atlas.png", np.concatenate(panels, axis=0))
    chart = Image.new("RGB", (960, 330), "white")
    draw = ImageDraw.Draw(chart)
    for column, name in enumerate(VISIBLE):
        left, top, width, height = column*320+35, 40, 260, 240
        draw.text((left, 12), name+" | delta a/L red, b/L blue", fill="black")
        draw.rectangle((left, top, left+width, top+height), outline="black")
        draw.line((left, top+height/2, left+width, top+height/2), fill="#aaaaaa")
        locus = report["neutral_loci"][name]
        for axis, color in enumerate(("#b32424", "#2459a6")):
            points = [(left+(e+8)/14*width, top+height/2-v[axis]/.008*height/2)
                for e, v in zip(locus["ev"], locus["increment_a_b_over_L"], strict=True)]
            draw.line(points, fill=color, width=2)
        draw.text((left, 290), "EV -8..+6; vertical -0.008..+0.008", fill="black")
    chart.save(output/"neutral-cast-locus.png")


def apply_controls(image, film_ev=0.):
    flat = np.asarray(image, np.float32).reshape(-1, 3)
    results = {n: np.empty_like(flat) for n in VISIBLE}
    for start in range(0, len(flat), 12000):
        data = native_samples(flat[start:start+12000], film_ev)
        for name in VISIBLE:
            results[name][start:start+12000] = [r["output"] for r in data["rows"][name]]
    return {n: v.reshape(image.shape) for n, v in results.items()}


def photograph(case, output, view):
    filename, placement = PHOTOS[case]
    technical = output/case
    _, timing = raw.run_case(Path("E:/new_raws")/filename, technical, "on", bounded=True,
        clip_policy="auto", camera_color="inverse-color-matrix", technical_long_edge=32,
        regions=[[0, 0, 16, 16]], character={"long_edge":384, "crop_edge":16,
            "variants":[{"id":"source", "recipe":"identity", "film_ev":placement}]})
    native = json.loads((technical/"report.json").read_text())
    entry = next(e for e in native["character"] if e["region"] == "overview")
    source = load_crop(technical, entry["filename"])
    if entry["film_ev"] != placement or not entry["identity_color_bypass"]:
        raise ValueError("Diagnostic source is not the declared identity placement")
    pruned = prune_proxies(technical)
    archive = archive_report(technical)
    rows, statistics = [], []
    for ev in (-2., 0., 2.):
        LOG.info("%s: diagnostic casts at film %+g EV / readout %+g EV", case, ev, -ev)
        controls = apply_controls(source, ev)
        panels = []
        for name in VISIBLE:
            material = controls[name]
            before = baseline.array_sha256(material)
            shown = view.render((material.astype(float)*2.**(-ev)).astype(np.float32))
            if baseline.array_sha256(material) != before:
                raise ValueError("Readout changed material")
            panels.append(panel(shown, f"{name} | film {ev:+g}, readout {-ev:+g}"))
            statistics.append({"control":name, "film_ev":ev, "readout_ev":-ev,
                "material_sha256":before, "viewed_range":[float(shown.min()), float(shown.max())]})
        rows.append(np.concatenate(panels, axis=1))
    write_png(output/f"{case}-diagnostic-casts.png", np.concatenate(rows, axis=0))
    return {"case":case, "source":str(Path("E:/new_raws")/filename), "input_placement_ev":placement,
        "decode_seconds":timing["seconds"], "controls":statistics, "pruned_proxies":pruned,
        "native_report_archive":archive, "visual_review":"pending",
        "scope":"384px proxy-first diagnostic; not Gold look or full-resolution parity"}


def run(output, cases):
    if len(set(cases)) != len(cases) or any(c not in PHOTOS for c in cases):
        raise ValueError("Select distinct known photographic cases")
    output = research_storage.validate_output(REPO, output)
    frozen = {str(p): digest(p) for p in (EXE, Path(__file__), REPO/"docs/scene-to-film/render-stock-contract-v1.json")}
    view = baseline.AcesView()
    output.mkdir()
    report = {"schema":"dfee.gold200-cast-foundation.v1", "status":"running",
        "app_changed":False, "stock_defaults_changed":False, "gold_profile_implemented":False,
        "evidence":"synthetic_cast_controls_not_stock_calibration", "producer_sha256":frozen,
        "view":view.provenance, "photographs":[], "visual_review":"pending"}
    try:
        report["numerical"], coords, viewed = numerical(view)
        charts(output, report["numerical"], coords, viewed)
        save_json(output/"report.json", report)
        for case in cases:
            report["photographs"].append(photograph(case, output, view))
            save_json(output/"report.json", report)
        if frozen != {p: digest(Path(p)) for p in frozen}:
            raise ValueError("Diagnostic producer or stock contract changed during evaluation")
        report["status"] = "complete"
    except Exception:
        report["status"] = "failed"
        LOG.exception("Cast foundation study failed")
        raise
    finally:
        save_json(output/"report.json", report)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cases", nargs="*", choices=tuple(PHOTOS), default=list(PHOTOS))
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(levelname)s %(message)s")
    run(args.output, args.cases)
