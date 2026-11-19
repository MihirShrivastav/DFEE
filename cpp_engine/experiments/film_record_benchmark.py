"""COL-01A offline evidence extraction and matrix benchmark; never edits profiles.

Commands: extract PDF OUTPUT, fetch CACHE, run FIXTURE CACHE REPORT, audit ROOT REPORT.
Research dependencies: PyMuPDF, NumPy, SciPy; optional tifffile for metadata audit.
"""

import argparse
import hashlib
import io
import json
import logging
from pathlib import Path
import sys
import urllib.request
import xml.etree.ElementTree as ET

import numpy as np
import scipy
from scipy.optimize import minimize


PDF_SHA256 = "70b15171673c5d01505f58ace448995ad72acbe5e401d1966563a61ac0712838"
CIE_BASE = "https://files.cie.co.at/Publications-datasets/"
CIE_FILES = {
    "CIE_xyz_1931_2deg.csv": "17cca777db64b17170f06f67ce9d3ab7",
    "CIE_std_illum_D50.csv": "e72757c3078b58e78ba63051be4b27b0",
    "CIE_std_illum_D65.csv": "03d4eb9b837c60671627c946fb534deb",
    # Current metadata revision 2; landing-page MD5 still refers to the older file.
    "CIE_std_illum_A_1nm.csv": "ed0e4effb55d82b950c0912b6278a9d1",
}
PROPHOTO_TO_XYZ = np.array([[.7977, .1352, .0313], [.2880, .7119, .0001], [0, 0, .8249]])
BRADFORD = np.array([[.8951, .2664, -.1614], [-.7502, 1.7135, .0367], [.0389, -.0685, 1.0296]])
WAVELENGTHS = np.arange(360., 831.)
ERROR_FLOOR = 1e-6


def event(name, **fields):
    logging.info(json.dumps({"event": name, **fields}, allow_nan=False))


def read_json(path):
    return json.loads(Path(path).read_text(encoding="utf-8"))


def write_new_bytes(path, payload):
    """Exclusive create, and remove only our own partial report on write failure."""
    path = Path(path)
    stream = path.open("xb")
    try:
        with stream:
            stream.write(payload)
    except BaseException:
        path.unlink(missing_ok=True)
        raise


def write_new_json(path, data):
    payload = json.dumps(data, indent=2, allow_nan=False) + "\n"
    write_new_bytes(path, payload.encode("utf-8"))


def extract_sensitivity(path, subdivisions=256):
    import fitz

    if hashlib.sha256(Path(path).read_bytes()).hexdigest() != PDF_SHA256:
        raise ValueError("PDF differs from reviewed E-4050; inspect chart before changing extraction")
    with fitz.open(path) as document:
        page = document[3]
        text = page.get_text()
        if not all(label in text for label in ("Spectral-Sensitivity", "Yellow-", "Magenta-", "Cyan-")):
            raise ValueError("Expected sensitivity chart labels are missing")
        drawings = page.get_drawings()
    # Reviewed chart: 250..750 nm, log sensitivity 0..4. Layer identity was
    # checked visually against labels; SHA and support checks guard path indices.
    left, right, top, bottom = 76.214, 276.727, 343.059, 494.555
    records = {}
    for name, index, count, expected_end in (("red", 53, 19, 680), ("green", 54, 21, 600), ("blue", 52, 14, 520)):
        items = drawings[index]["items"]
        if len(items) != count or any(item[0] != "c" for item in items):
            raise ValueError("Unexpected sensitivity path structure")
        points = []
        previous_end = None
        for segment in items:
            controls = np.array([[p.x, p.y] for p in segment[1:]])
            if previous_end is not None and np.max(np.abs(controls[0] - previous_end)) > .01:
                raise ValueError("Sensitivity path has a discontinuity")
            t = np.linspace(0, 1, subdivisions + 1)[0 if previous_end is None else 1:][:, None]
            values = ((1-t)**3 * controls[0] + 3*(1-t)**2*t*controls[1]
                      + 3*(1-t)*t*t*controls[2] + t**3*controls[3])
            points.extend(values.tolist())
            previous_end = controls[-1]
        points = np.asarray(points)
        nm = 250 + (points[:, 0] - left) * 500 / (right-left)
        log_s = (bottom - points[:, 1]) * 4 / (bottom-top)
        if np.any(np.diff(nm) <= 0) or abs(nm[-1] - expected_end) > .1:
            raise ValueError("Sensitivity path identity/support mismatch")
        grid = np.unique(np.r_[nm[0], np.arange(np.ceil(nm[0]/5)*5, nm[-1], 5), nm[-1]])
        samples = np.column_stack((grid, np.interp(grid, nm, log_s)))
        records[name] = {"pdf_path_index": index, "forming_dye": {"red": "cyan", "green": "magenta", "blue": "yellow"}[name],
                         "samples_nm_log10_sensitivity": np.round(samples, 6).tolist()}
    return {"schema_version": 1, "kind": "published_sensitivity_plot_transcription_not_calibrated_records",
            "source_url": "https://www.kodakprofessional.com/sites/default/files/2025-07/e4050.pdf",
            "source_sha256": PDF_SHA256, "page": 4, "axes_pdf_points": [left, right, top, bottom],
            "bezier_subdivisions": subdivisions, "sampling_nm": 5, "numeric_rounding_places": 6,
            "precision_note": "Numeric transcription precision is not laboratory measurement accuracy",
            "exposure_units": "radiometric_energy_no_additional_photon_weighting",
            "unplotted_support": "unknown_not_measured_zero", "records": records}


def fetch_cie(cache):
    cache = Path(cache)
    cache.mkdir(parents=True, exist_ok=True)
    for filename, expected in CIE_FILES.items():
        path = cache / filename
        if path.exists():
            content = path.read_bytes()
        else:
            event("download", dataset=filename)
            with urllib.request.urlopen(CIE_BASE + filename, timeout=60) as response:
                content = response.read(1_000_001)
            if len(content) > 1_000_000:
                raise ValueError("CIE response exceeds dataset size limit")
        if hashlib.md5(content).hexdigest() != expected:
            raise ValueError(f"CIE checksum mismatch: {filename}; existing cache is never overwritten")
        if not path.exists():
            write_new_bytes(path, content)
        event("dataset_verified", dataset=filename, sha256=hashlib.sha256(content).hexdigest())


def load_cie(cache):
    data, manifest = {}, {}
    for filename, expected in CIE_FILES.items():
        content = (Path(cache) / filename).read_bytes()
        if hashlib.md5(content).hexdigest() != expected:
            raise ValueError(f"CIE checksum mismatch: {filename}")
        values = np.loadtxt(content.decode("utf-8").splitlines(), delimiter=",")
        if not np.isfinite(values).all() or np.any(np.diff(values[:, 0]) <= 0) or np.any(values[:, 1:] < 0):
            raise ValueError("Invalid CIE table")
        if values[0, 0] > WAVELENGTHS[0] or values[-1, 0] < WAVELENGTHS[-1]:
            raise ValueError("CIE table does not cover benchmark integration window")
        data[filename] = np.column_stack([np.interp(WAVELENGTHS, values[:, 0], values[:, c])
                                         for c in range(1, values.shape[1])])
        manifest[filename] = {"url": CIE_BASE+filename, "md5": expected,
                              "sha256": hashlib.sha256(content).hexdigest(), "rights": "CIE CC BY-SA 4.0; research cache not bundled"}
    return data, manifest


def sensitivity_table(fixture, tail_policy):
    if fixture.get("schema_version") != 1 or fixture.get("source_sha256") != PDF_SHA256:
        raise ValueError("Unsupported sensitivity fixture/provenance")
    if tail_policy not in ("zero_outside_plot", "endpoint_decay_20nm"):
        raise ValueError("Unknown sensitivity tail policy")
    columns = []
    for record in ("red", "green", "blue"):
        samples = np.asarray(fixture["records"][record]["samples_nm_log10_sensitivity"], dtype=float)
        if samples.ndim != 2 or samples.shape[1] != 2 or len(samples) < 3 or not np.isfinite(samples).all():
            raise ValueError("Invalid sensitivity samples")
        if np.any(np.diff(samples[:, 0]) <= 0) or np.max(np.abs(samples[:, 1])) > 10:
            raise ValueError("Invalid sensitivity coordinates")
        inside = (WAVELENGTHS >= samples[0, 0]) & (WAVELENGTHS <= samples[-1, 0])
        s = 10 ** np.interp(WAVELENGTHS, samples[:, 0], samples[:, 1])
        if tail_policy == "zero_outside_plot":
            s[~inside] = 0
        else:
            distance = np.maximum(samples[0, 0]-WAVELENGTHS, WAVELENGTHS-samples[-1, 0])
            s *= np.exp(-np.maximum(distance, 0)/20)
        columns.append(s)
    return np.column_stack(columns)


def corpus():
    """Fixed spectral split, declared before fitting; no random train/test leakage."""
    samples, rows = [], []
    def add(name, family, role, values):
        samples.append(values)
        rows.append({"id": name, "family": family, "role": role})
    for value in (.02, .05, .18, .5, .9):
        add(f"neutral_{value}", "neutral", "validation", np.full_like(WAVELENGTHS, value))
    for i, center in enumerate(range(390, 711, 20)):
        for width in (12, 30, 65):
            add(f"bump_{center}_{width}", "bump", "train" if i % 2 == 0 else "heldout",
                .02 + .8*np.exp(-.5*((WAVELENGTHS-center)/width)**2))
    for i, center in enumerate(range(420, 621, 40)):
        for width in (10, 30):
            for direction in (-1, 1):
                add(f"edge_{center}_{width}_{direction}", "edge", "train" if i % 2 == 0 else "heldout",
                    .03 + .8/(1+np.exp(-direction*(WAVELENGTHS-center)/width)))
    for center in range(410, 631, 20):
        values = .02 + .42*np.exp(-.5*((WAVELENGTHS-center)/15)**2) + .42*np.exp(-.5*((WAVELENGTHS-(center+80))/25)**2)
        add(f"double_{center}", "double_peak", "heldout", values)
    spectra = np.asarray(samples)
    if not np.isfinite(spectra).all() or np.any(spectra < 0) or np.any(spectra > 1):
        raise ValueError("Synthetic reflectance construction is invalid")
    return spectra, rows


def integrate(values):
    return np.trapezoid(values, WAVELENGTHS, axis=-1)


def project(spectra, illuminant, cmfs, sensitivity, reference_gains):
    if not np.isfinite(spectra).all() or np.any(spectra < 0):
        raise ValueError("Spectral energy factors must be finite and nonnegative")
    energy = illuminant / integrate((illuminant*cmfs[:, 1])[None, :])[0]
    xyz = np.column_stack([integrate(spectra * energy * cmfs[:, c]) for c in range(3)])
    white = np.array([integrate((energy*cmfs[:, c])[None, :])[0] for c in range(3)])
    pcs_white = PROPHOTO_TO_XYZ @ np.ones(3)
    adaptation = np.linalg.inv(BRADFORD) @ np.diag((BRADFORD@pcs_white)/(BRADFORD@white)) @ BRADFORD
    rgb = xyz @ adaptation.T @ np.linalg.inv(PROPHOTO_TO_XYZ).T
    records = np.column_stack([integrate(spectra * energy * sensitivity[:, c]) for c in range(3)]) / reference_gains
    return rgb, records


def fit_matrix(rgb, targets):
    rows, diagnostics = [], []
    for c in range(3):
        y = targets[:, c]
        def objective(w):
            residual = rgb @ w - y
            return np.mean(residual**2)
        def jacobian(w):
            return 2 * rgb.T @ (rgb@w-y) / len(y)
        result = minimize(objective, np.eye(3)[c], jac=jacobian, method="SLSQP", bounds=[(0, 1)]*3,
                          constraints={"type": "eq", "fun": lambda w: w.sum()-1, "jac": lambda w: np.ones(3)},
                          options={"ftol": 1e-12, "maxiter": 500})
        if not result.success or np.any(result.x < 0) or abs(result.x.sum()-1) > 1e-8:
            raise ValueError(f"Constrained solve failed for record {c}: {result.message}")
        rows.append(result.x)
        diagnostics.append({"record": c, "iterations": int(result.nit), "objective": float(result.fun)})
    return np.asarray(rows), diagnostics


def score(rgb, targets, matrix):
    prediction = rgb @ matrix.T
    valid = targets > ERROR_FLOOR
    errors = np.abs(np.log2(np.maximum(prediction, ERROR_FLOOR)/np.maximum(targets, ERROR_FLOOR)))
    def summary(values):
        return {"median_ev": float(np.median(values)), "p95_ev": float(np.percentile(values, 95)), "max_ev": float(np.max(values))} if values.size else None
    return {"aggregate": summary(errors[valid]), "per_record": [summary(errors[:, c][valid[:, c]]) for c in range(3)],
            "excluded_target_records": int((~valid).sum()), "nonpositive_predictions": int((prediction <= 0).sum()),
            "negative_input_components": int((rgb < 0).sum())}


def run_benchmark(fixture_path, cache):
    fixture = read_json(fixture_path)
    data, manifest = load_cie(cache)
    spectra, samples = corpus()
    cmfs = data["CIE_xyz_1931_2deg.csv"]
    d50 = data["CIE_std_illum_D50.csv"][:, 0]
    nominal = sensitivity_table(fixture, "zero_outside_plot")
    unit_energy = d50 / integrate((d50*cmfs[:, 1])[None, :])[0]
    gains = np.array([integrate((unit_energy*nominal[:, c])[None, :])[0] for c in range(3)])
    rgb, targets = project(spectra, d50, cmfs, nominal, gains)
    training = np.array([sample["role"] == "train" for sample in samples])
    heldout = np.array([sample["role"] == "heldout" for sample in samples])
    matrix, fit = fit_matrix(rgb[training], targets[training])
    design = rgb[training, :2] - rgb[training, 2:3]
    signed = []
    for c in range(3):
        coefficients = np.linalg.lstsq(design, targets[training, c]-rgb[training, 2], rcond=None)[0]
        signed.append([*coefficients, 1-coefficients.sum()])
    signed = np.asarray(signed)
    scenarios = {}
    for tail in ("zero_outside_plot", "endpoint_decay_20nm"):
        sensitivity = sensitivity_table(fixture, tail)
        for light, filename in (("D50", "CIE_std_illum_D50.csv"), ("D65", "CIE_std_illum_D65.csv"), ("A", "CIE_std_illum_A_1nm.csv")):
            x, y = project(spectra, data[filename][:, 0], cmfs, sensitivity, gains)
            families = {}
            for family in sorted({sample["family"] for sample in samples}):
                mask = np.array([sample["family"] == family and sample["role"] != "train" for sample in samples])
                if mask.any():
                    families[family] = {
                        name: score(x[mask], y[mask], model)
                        for name, model in (("identity", np.eye(3)), ("constrained", matrix))
                    }
            white_records = project(np.ones((1, len(WAVELENGTHS))), data[filename][:, 0], cmfs, sensitivity, gains)[1][0]
            scenarios[f"{tail}/{light}"] = {
                "heldout": {
                    name: score(x[heldout], y[heldout], model)
                    for name, model in (("identity", np.eye(3)), ("constrained", matrix), ("signed_diagnostic_only", signed))
                },
                "families": families,
                "reference_white_records": white_records.tolist(),
            }
    def passes(scenario):
        a = scenarios[scenario]["heldout"]["identity"]["aggregate"]
        b = scenarios[scenario]["heldout"]["constrained"]["aggregate"]
        median_limit = .8*a["median_ev"] if a["median_ev"] > 1e-10 else 1e-10
        return b["median_ev"] <= median_limit and b["p95_ev"] <= a["p95_ev"] + 1e-10
    nominal_pass = passes("zero_outside_plot/D50")
    tail_pass = passes("endpoint_decay_20nm/D50")
    return {"schema_version": 1, "benchmark": "col01a_synthetic_spectral_reference_v1", "calibration_status": "model_derived_not_measured_film",
            "source_fixture_sha256": hashlib.sha256(Path(fixture_path).read_bytes()).hexdigest(), "cie_sources": manifest,
            "environment": {"numpy": np.__version__, "scipy": scipy.__version__},
            "integration": {"range_nm": [360, 830], "step_nm": 1, "rule": "trapezoid_energy_no_photon_factor",
                            "reference_illuminant": "D50_computational_not_measured_kodak_daylight", "adaptation": "Bradford_per_illuminant_white_to_native_ProPhoto_PCS",
                            "normalization": "fixed_D50_nominal_white_gains_for_all_tail_and_light_scenarios", "reference_gains": gains.tolist()},
            "target_floor": ERROR_FLOOR, "coupling": 0, "corpus": "bounded_synthetic_reflectances_not_measured_chart",
            "split": "bump/edge center index parity; all double peaks held out; neutrals validation only",
            "corpus_sha256": hashlib.sha256(spectra.astype("<f8").tobytes()).hexdigest(),
            "candidate_matrix": matrix.tolist(), "signed_matrix_diagnostic_only": signed.tolist(), "solver": fit,
            "scenarios": scenarios, "nominal_gate_pass": bool(nominal_pass), "tail_gate_pass": bool(tail_pass),
            "integration_decision": "no_renderer_integration_without_separate_review" if nominal_pass and tail_pass else "reject_candidate_for_integration",
            "samples": [{**sample, "input_prophoto_d50": rgb[i].tolist(), "reference_records_nominal": targets[i].tolist()} for i, sample in enumerate(samples)]}


def audit_metadata(root):
    import tifffile

    rows = []
    for stem in ("0905196799", "0992086920"):
        row = {"stem": stem, "camera_exposure_calibrated": False}
        for extension in ("nef", "tif"):
            path = Path(root)/f"{stem}.{extension}"
            if not path.is_file():
                row[extension] = {"present": False}
                continue
            with tifffile.TiffFile(path) as tiff:
                tags = tiff.pages[0].tags
                info = {"present": True, "bytes": path.stat().st_size,
                        "tags": {key: str(tags[key].value) for key in ("ImageWidth", "ImageLength", "BitsPerSample", "Make", "Model") if key in tags}}
                icc = tags.get(34675)
                info["icc_sha256"] = hashlib.sha256(bytes(icc.value)).hexdigest() if icc else None
                xmp = tags.get(700)
                if xmp:
                    packet = xmp.value.encode("utf-8") if isinstance(xmp.value, str) else bytes(xmp.value)
                    tree = ET.fromstring(packet)
                    fields = {}
                    wanted = {"CameraProfile", "Exposure2012", "WhiteBalance", "HasSettings", "AlreadyApplied", "CropTop", "CropBottom", "CropLeft", "CropRight"}
                    for element in tree.iter():
                        for key, value in element.attrib.items():
                            if key.split("}")[-1] in wanted:
                                fields[key] = value
                        if element.tag.split("}")[-1] in wanted and element.text:
                            fields[element.tag] = element.text
                    info["xmp_fields"] = fields
                else:
                    info["xmp_fields"] = None
                info["dimension_scope"] = "IFD0_may_be_thumbnail_not_RAW_sensor_size"
                exif = tags.get(34665)
                values = exif.value if exif else {}
                info["exif_capture_fields"] = {key: str(values[key]) for key in
                    ("ExposureTime", "FNumber", "ISOSpeedRatings", "PhotographicSensitivity", "WhiteBalance") if isinstance(values, dict) and key in values}
                row[extension] = info
        rows.append(row)
    return {"schema_version": 1, "audit": "paired_file_metadata_only_no_pixel_or_exposure_fit", "files": rows,
            "conclusion": "Matching filenames/metadata do not provide a measured gray card or absolute RAW-to-film calibration"}


def plot_fixture(fixture, output):
    import matplotlib.pyplot as plt

    data = read_json(fixture)
    sensitivity_table(data, "zero_outside_plot")
    fig, ax = plt.subplots(figsize=(8, 5))
    for record, color in (("red", "#b82b28"), ("green", "#218249"), ("blue", "#2469b8")):
        points = np.asarray(data["records"][record]["samples_nm_log10_sensitivity"])
        ax.plot(points[:, 0], points[:, 1], color=color, label=f"{record}: {data['records'][record]['forming_dye']}-forming")
    ax.set(xlim=(250, 750), ylim=(0, 4), xlabel="Wavelength (nm)", ylabel="Published log10 sensitivity",
           title="Portra 400 E-4050: transcribed plotted support only")
    ax.grid(alpha=.2)
    ax.legend()
    fig.tight_layout()
    try:
        buffer = io.BytesIO()
        fig.savefig(buffer, format="png", dpi=160)
        write_new_bytes(output, buffer.getvalue())
    finally:
        plt.close(fig)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    extract = sub.add_parser("extract")
    extract.add_argument("pdf", type=Path)
    extract.add_argument("output", type=Path)
    fetch = sub.add_parser("fetch")
    fetch.add_argument("cache", type=Path)
    run = sub.add_parser("run")
    run.add_argument("fixture", type=Path)
    run.add_argument("cache", type=Path)
    run.add_argument("report", type=Path)
    audit = sub.add_parser("audit")
    audit.add_argument("root", type=Path)
    audit.add_argument("report", type=Path)
    plot = sub.add_parser("plot")
    plot.add_argument("fixture", type=Path)
    plot.add_argument("output", type=Path)
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(message)s")
    try:
        destination = getattr(args, "output", getattr(args, "report", None))
        if destination is not None and destination.exists():
            raise ValueError("Choose a new output path; existing files are never replaced")
        event("start", command=args.command)
        if args.command == "extract":
            write_new_json(args.output, extract_sensitivity(args.pdf))
        elif args.command == "fetch":
            fetch_cie(args.cache)
        elif args.command == "audit":
            write_new_json(args.report, audit_metadata(args.root))
        elif args.command == "plot":
            plot_fixture(args.fixture, args.output)
        else:
            report = run_benchmark(args.fixture, args.cache)
            write_new_json(args.report, report)
            event("decision", nominal=report["nominal_gate_pass"], tails=report["tail_gate_pass"], integration=report["integration_decision"])
        event("complete", command=args.command)
        return 0
    except Exception as error:
        event("error", command=args.command, detail=str(error))
        return 1


if __name__ == "__main__":
    sys.exit(main())
