"""Hash-checked, full-vector coverage audit; never overwrites material fixtures."""

import argparse
import hashlib
import json
from pathlib import Path
import sys
import urllib.request

import fitz
import numpy as np
import yaml

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import extract_e100_reference as e100
from tools.halation_reference import save_json

SOURCES = {
    "portra": ("https://www.kodakprofessional.com/sites/default/files/2025-07/e4050.pdf",
               "70b15171673c5d01505f58ace448995ad72acbe5e401d1966563a61ac0712838"),
    "e100": (e100.URL, e100.SHA256),
}


def vector_points(drawing, allow_cubic=False):
    allowed = ("l", "c") if allow_cubic else ("l",)
    if not drawing["items"] or any(item[0] not in allowed for item in drawing["items"]):
        raise ValueError("Unexpected source path segment")
    points = [list(drawing["items"][0][1])]
    for kind, *controls in drawing["items"]:
        controls = np.asarray(controls, float)
        if max(abs(x-y) for x, y in zip(points[-1], controls[0])) > .002:
            raise ValueError("Discontinuous source path")
        if kind == "l":
            points.append(controls[-1].tolist())
        else:
            for step in range(1, 257):
                t = step/256
                points.append(((1-t)**3*controls[0]+3*(1-t)**2*t*controls[1]
                               +3*(1-t)*t*t*controls[2]+t**3*controls[3]).tolist())
    if np.any(np.diff(np.asarray(points)[:, 0]) <= 0):
        raise ValueError("Source path is not strictly exposure-ordered")
    return np.asarray(points)


def characteristic_vectors(document, stock):
    page = document[2 if stock == "e100" else 3]
    drawings = page.get_drawings()
    if stock == "e100":
        left, right = drawings[54]["rect"].x0, drawings[62]["rect"].x0
        bottom, top = drawings[59]["rect"].y0, drawings[63]["rect"].y0
        x0, xspan = -3, 3
        paths = [drawings[i] for i in (64, 65, 66)]
        indexes = [64, 65, 66]
        if abs(left-368.719) > .002 or abs(right-507.613) > .002:
            raise ValueError("E100 axes changed")
    else:
        left, right, top, bottom = 81.163, 265.612, 102.853, 287.368
        x0, xspan = -4, 5
        indexes = [i for i, p in enumerate(drawings) if 95 < p["rect"].x0 and p["rect"].x1 < 255
                   and 140 < p["rect"].y0 and p["rect"].y1 < 280 and p["rect"].width > 80]
        indexes.sort(key=lambda i: drawings[i]["rect"].y0, reverse=True)
        paths = [drawings[i] for i in indexes]
    if len(paths) != 3:
        raise ValueError("Expected three characteristic curves")
    records = []
    for label, index, path in zip(("red", "green", "blue"), indexes, paths):
        xy = vector_points(path)
        knots = np.column_stack((x0+(xy[:, 0]-left)*xspan/(right-left), (bottom-xy[:, 1])*4/(bottom-top)))
        difference = np.diff(knots[:, 1])
        wrong_direction = (difference > 1e-8).any() if stock == "e100" else (difference < -1e-8).any()
        if wrong_direction:
            raise ValueError("Published path violates expected characteristic direction")
        records.append({"label": label, "path_index": index, "knots": knots.tolist()})
    return records


def probe_coverage(root, stock, records, profile):
    results = []
    for case in ("night", "reflective", "lighthouse"):
        path = root / case / ("overview-"+stock) / "native-probes.json"
        request = json.loads(path.read_text())
        if request["basis"] != profile["input_basis"]:
            raise ValueError("Retained probe basis mismatch")
        expected_prefix = np.array([[0.]*3, [1e-15]*3, [1.]*3, [1e15]*3])
        if not np.array_equal(np.asarray(request["samples"][:4], float), expected_prefix):
            raise ValueError("Retained probe producer prefix differs")
        # Producer prepends four fixed controls; only the remaining rows are image-derived.
        h = np.array(request["samples"], float)[4:]
        old, new = np.ones(len(h), bool), np.ones(len(h), bool)
        for c, (record, previous) in enumerate(zip(records, profile["records"])):
            x = profile["reference_log_h"] + np.log10(np.maximum(h[:, c], 1e-300))
            old &= (h[:, c] > 0) & (x >= previous["knots"][0][0]) & (x <= previous["knots"][-1][0])
            new &= (h[:, c] > 0) & (x >= record["knots"][0][0]) & (x <= record["knots"][-1][0])
        results.append({"case": case, "image_derived_samples": len(h), "old_supported": int(old.sum()),
                        "full_vector_supported": int(new.sum()), "newly_supported": int((new & ~old).sum()),
                        "probe_sha256": hashlib.sha256(path.read_bytes()).hexdigest()})
    return {"scope": "retained_32_deterministic_image_probes_not_full_pixel_coverage", "cases": results}


def run(output, probe_root=None):
    if output.exists() or not output.resolve().is_relative_to(REPO / "test-outputs"):
        raise ValueError("Choose a new child of test-outputs")
    output.mkdir(parents=True)
    report = {"schema": "dfee.optical-source-audit.v1", "stocks": {},
              "runner_sha256": hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
              "evidence": "derived_published_vectors_not_measured_limits", "profiles_changed": False}
    for stock, (url, expected) in SOURCES.items():
        with urllib.request.urlopen(url, timeout=60) as response:
            data = response.read(4*1024**2+1)
        if len(data) > 4*1024**2 or hashlib.sha256(data).hexdigest() != expected:
            raise ValueError("Manufacturer PDF identity mismatch")
        document = fitz.open(stream=data, filetype="pdf")
        records = characteristic_vectors(document, stock)
        profile = yaml.safe_load((REPO / "profiles/experimental" / ("e100_independent_v1.yaml" if stock == "e100" else "portra_400_independent_v1.yaml")).read_text())
        for record, old in zip(records, profile["records"]):
            points = np.array(record["knots"])
            record["previous_log_h_extent"] = [old["knots"][0][0], old["knots"][-1][0]]
            record["full_log_h_extent"] = points[[0, -1], 0].tolist()
            record["additional_stops_low_high"] = [(old["knots"][0][0]-points[0, 0])/np.log10(2),
                                                     (points[-1, 0]-old["knots"][-1][0])/np.log10(2)]
            old_knots = np.array(old["knots"])
            overlap = (old_knots[:, 0] >= points[0, 0]) & (old_knots[:, 0] <= points[-1, 0])
            record["previous_transcription_overlap_max_density_delta"] = float(np.max(np.abs(
                np.interp(old_knots[overlap, 0], points[:, 0], points[:, 1])-old_knots[overlap, 1])))
        report["stocks"][stock] = {"source_url": url, "source_sha256": expected, "records": records,
                                     "reference_log_h": profile["reference_log_h"],
                                     "full_RAW_coverage_delta": "unavailable_without_new_pixel_evaluation_not_inferred_from_probes"}
        if probe_root is not None:
            report["stocks"][stock]["probe_coverage"] = probe_coverage(probe_root, stock, records, profile)
        if stock == "e100":
            document[3].get_pixmap(matrix=fitz.Matrix(3, 3), clip=fitz.Rect(40, 330, 285, 566)).save(output / "e100-dye-chart.png")
            report["stocks"][stock]["dye_chart_paths_for_review"] = {
                str(i): [[item[0], *[list(p) for p in item[1:]]] for item in document[3].get_drawings()[i]["items"]]
                for i in (73, 76, 77, 78)}
            drawings = document[3].get_drawings()
            left, right = drawings[49]["rect"].x0, drawings[49]["rect"].x1
            top, bottom = drawings[49]["rect"].y0, drawings[71]["rect"].y0
            dyes = {}
            for label, index in (("yellow", 73), ("magenta", 76), ("cyan", 77), ("combined_neutral", 78)):
                xy = vector_points(drawings[index], allow_cubic=True)
                samples = np.column_stack((400+(xy[:, 0]-left)*300/(right-left),
                                           (bottom-xy[:, 1])*1.4/(bottom-top)))
                grid = np.unique(np.r_[samples[0, 0],
                                      np.arange(np.ceil(samples[0, 0]/5)*5, samples[-1, 0], 5), samples[-1, 0]])
                dyes[label] = {"path_index": index, "vector_support_nm": samples[[0, -1], 0].tolist(),
                               "bezier_subdivisions": 256, "sampling_nm": 5,
                               "samples_nm_density": np.column_stack((grid, np.interp(grid, samples[:, 0], samples[:, 1]))).tolist()}
            report["stocks"][stock]["dye_chart"] = {"figure": "F009_0527AC", "paths": dyes,
                "normalization": "published visual neutral density 1 at unspecified 5000K SPD; not automatically CIE D50",
                "base_density": "not separately established by this chart", "unplotted_spectral_tails": "unknown"}
        document.close()
    if hashlib.sha256(Path(__file__).read_bytes()).hexdigest() != report["runner_sha256"]:
        raise ValueError("Source audit changed during execution")
    save_json(output / "report.json", report)
    print(json.dumps({key: [{"label": r["label"], "additional_stops_low_high": r["additional_stops_low_high"]}
                            for r in value["records"]] for key, value in report["stocks"].items()}))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--probe-root", type=Path)
    args = parser.parse_args()
    run(args.output, args.probe_root)
