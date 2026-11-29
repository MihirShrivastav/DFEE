"""Fixed-exposure K64 tone/density ablation; run through research_storage.py."""

import argparse
import copy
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
from tools import kodachrome64_holdout_reference as holdout
from tools.readout_grain_reference import decode_srgb
from tools.halation_reference import save_json

palette = holdout.palette
NAMES = ("baseline", "tone", "color", "combined")
LOG = logging.getLogger("k64-punch")
REFERENCES = {
    "church": "https://upload.wikimedia.org/wikipedia/commons/c/c3/Bora_Bora%2C_local_church_-_French_Polynesia.jpg",
    "car": "https://thumb.wikimedia.org/wikipedia/commons/thumb/3/35/Carlos_Reutemann_Walkins_Glen_Ferrari_1978.jpg/960px-Carlos_Reutemann_Walkins_Glen_Ferrari_1978.jpg",
    "portrait": "https://thumb.wikimedia.org/wikipedia/commons/thumb/5/53/Lama_in_the_Gandan_Monastery_in_Ulan_Bator%2C_Mongolia%2C_1981.jpg/500px-Lama_in_the_Gandan_Monastery_in_Ulan_Bator%2C_Mongolia%2C_1981.jpg",
    "night": "https://thumb.wikimedia.org/wikipedia/commons/thumb/c/cb/Radio_City_Music_Hall_Night_-_June_19%2C_1984.jpg/960px-Radio_City_Music_Hall_Night_-_June_19%2C_1984.jpg",
}


def native_samples(samples, revision=2):
    if revision not in (1, 2):
        raise ValueError("Expected study revision 1 or 2")
    values = np.asarray(samples, np.float32)
    if (values.ndim != 2 or values.shape[1] != 3 or not 1 <= len(values) <= 20000
            or not np.isfinite(values).all() or np.max(np.abs(values)) > 1e20):
        raise ValueError("Expected 1-20000 finite RGB triples")
    prefix = "dfee.k64-punch2" if revision == 2 else "dfee.k64-punch"
    result = subprocess.run([str(palette.color.tone.EXE), "--punch2-samples" if revision == 2 else "--punch-samples"],
        input=json.dumps({"schema": prefix + "-samples.v1", "samples": values.tolist()}),
        text=True, capture_output=True, check=True)
    data = json.loads(result.stdout)
    if (data.get("schema") != prefix + "-controls.v1"
            or set(data["profiles"]) != set(NAMES) or set(data["rows"]) != set(NAMES)):
        raise ValueError("Unexpected native punch contract")
    for name in NAMES:
        rows = data["rows"][name]
        if len(rows) != len(values) or any(not np.array_equal(r["input"], v)
                or not np.array_equal(r["exposed"], v) for r, v in zip(rows, values, strict=True)):
            raise ValueError("Native controls altered input/exposure")
    return data


def numerical(view, revision=2):
    coordinates = palette.color.atlas_coordinates()
    source = palette.color.swatches(coordinates)
    data = native_samples(source, revision)
    profiles = data["profiles"]
    original = palette.native_samples([[.18, .18, .18]])["profiles"]["candidate"]
    if profiles["baseline"] != original:
        raise ValueError("Frozen v2 baseline changed")
    expected = copy.deepcopy(profiles["baseline"])
    expected["id"] = profiles["tone"]["id"]
    expected["tone_ev_curve"] = profiles["tone"]["tone_ev_curve"]
    if expected != profiles["tone"]:
        raise ValueError("Tone-only control changed color")
    if profiles["color"]["tone_ev_curve"] != original["tone_ev_curve"]:
        raise ValueError("Color-only control changed tone")
    expected = copy.deepcopy(profiles["color"])
    expected["id"] = profiles["combined"]["id"]
    expected["tone_ev_curve"] = profiles["tone"]["tone_ev_curve"]
    if expected != profiles["combined"]:
        raise ValueError("Combined control is not the exact union")
    measurements = {}
    for name in NAMES:
        rows = data["rows"][name]
        for stage, replay in palette.color.replay(rows, profiles[name]).items():
            actual = np.asarray([r[stage] for r in rows])
            if not np.isfinite(actual).all() or np.max(np.abs(actual-replay)/np.maximum(1, np.abs(replay))) > 5e-6:
                raise ValueError(f"Independent stage replay failed: {name}/{stage}")
        scene = np.asarray([r["output"] for r in rows], np.float32)
        shown = view.render(scene.reshape(-1, 1, 3))[:, 0]
        measurements[name] = palette.body.family_diagnostics(coordinates, scene, shown,
            palette.shoulder.audit.ColorMetrology())
    ev = np.arange(-12, 12.001, .125)
    ramp = .18 * np.exp2(ev[:, None]) * np.ones((1, 3))
    ramps = native_samples(ramp, revision)
    neutral = {}
    for name in NAMES:
        scene = np.asarray([r["output"] for r in ramps["rows"][name]], np.float32)
        displayed = view.render(scene.reshape(-1, 1, 3))[:, 0]
        linear = decode_srgb(np.clip(displayed, 0, 1).reshape(-1, 1, 3))[:, 0]
        y = linear @ np.array([.2126, .7152, .0722])
        delta = np.diff(y)
        photographic = (ev[:-1] >= -8) & (ev[1:] <= 5)
        if not np.all(delta >= 0) or not np.all(delta[photographic] > 0):
            raise ValueError(f"Nonmonotonic displayed neutral: {name}")
        neutral[name] = {"ev": ev.tolist(), "display_linear_Y": y.tolist(),
            "strict_interval_ev": [-8, 5], "display_white_plateau_allowed": True}
    stress = native_samples([[0, 0, 0], [-1, -1, -1], [-.1, .2, 4], [8, .3, .2]], revision)
    for name in NAMES:
        rows = stress["rows"][name]
        if (rows[0]["output"] != [0, 0, 0] or rows[1]["output"] != [-1, -1, -1]
                or not np.isfinite([r["output"] for r in rows]).all()):
            raise ValueError("Black/signed/HDR failure")
    return {"profiles": profiles, "families": measurements, "neutral": neutral,
        "swatches_per_control": len(coordinates), "stage_replay": "passed",
        "ablation_isolation": "passed", "black_signed_hdr": "passed"}


def references(output):
    records = []
    for name, url in REFERENCES.items():
        request = urllib.request.Request(url, headers={"User-Agent": "DFEE-film-research/1.0"})
        with urllib.request.urlopen(request, timeout=90) as response:
            payload = response.read(2 * 1024**2 + 1)
        if len(payload) > 2 * 1024**2 or not payload.startswith(b"\xff\xd8"):
            raise ValueError("Reference must be a JPEG no larger than 2 MiB")
        path = output / f"reference-{name}.jpg"
        path.write_bytes(payload)
        records.append({"url": url, "file": path.name,
            "sha256": palette.shoulder.digest(path), "visual_review": "pending",
            "scope": "qualitative scan reference, not matched exposure or film calibration"})
    return records


def run(output, cases, with_references=False, revision=2, pair=False):
    output = holdout.research_storage.validate_output(REPO, output)
    if not cases or len(set(cases)) != len(cases) or any(c not in palette.color.CASES for c in cases):
        raise ValueError("Expected distinct known cases")
    output.mkdir()
    report = {"schema": "dfee.k64-punch-reference.v1", "status": "running",
        "app_changed": False, "default_changed": False, "stock_calibrated": False,
        "references": [], "photographs": [], "visual_review": "pending", "revision": revision,
        "controls": ["baseline", "combined"] if pair else list(NAMES),
        "producer_sha256": {str(p.relative_to(REPO)): palette.shoulder.digest(p)
            for p in (Path(__file__), holdout.raw.EXE, palette.color.tone.EXE)}}
    try:
        if with_references:
            report["references"] = references(output)
        view = palette.color.baseline.AcesView()
        report["view"] = view.provenance
        report["numerical"] = numerical(view, revision)
        save_json(output / "report.json", report)
        for case in cases:
            LOG.info("Compare %s at unchanged explicit exposure", case)
            names = report["controls"]
            result = holdout.photograph(Path("E:/new_raws") / palette.color.CASES[case],
                output, {n: report["numerical"]["profiles"][n] for n in names}, view,
                palette.color.PLACEMENTS[case],
                recipes={n: f"kodachrome64-punch-{n}0{revision}" for n in names}, columns=2)
            report["photographs"].append({"case": case, **result})
            save_json(output / "report.json", report)
        report["status"] = "complete"
    except Exception:
        report["status"] = "failed"
        LOG.exception("K64 punch study failed")
        raise
    finally:
        save_json(output / "report.json", report)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cases", nargs="+", default=["flower", "portrait", "reflective", "night"])
    parser.add_argument("--references", action="store_true")
    parser.add_argument("--revision", type=int, choices=(1, 2), default=2)
    parser.add_argument("--pair", action="store_true", help="Only render baseline and combined controls")
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(levelname)s %(message)s")
    run(args.output, args.cases, args.references, args.revision, args.pair)
