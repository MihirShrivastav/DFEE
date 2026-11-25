"""Exposure-first, offline three-effective-band reference. Never imported by the app.

Run through research_storage.py. Parameters are authored test fixtures, NOT stock
calibration. Signed colorimetric coordinates are used only after development.
"""

import argparse
from dataclasses import asdict, dataclass
import json
import logging
import math
from pathlib import Path
import re
import subprocess

import cv2
import numpy as np


LOG = logging.getLogger("halation-reference")
SCHEMA = "dfee.halation-reference.v1"


@dataclass(frozen=True)
class Transport:
    direct_absorption: tuple = (.6, .6, .6)
    transmission: tuple = (.3, .3, .3)
    return_absorption: tuple = (.65, .12, .04)
    backing_reflectance: float = .2
    anti_halation_absorption: float = .25
    sigma_mm: float = .12

    def validate(self):
        arrays = [np.asarray(getattr(self, name), dtype=np.float64)
                  for name in ("direct_absorption", "transmission", "return_absorption")]
        if any(a.shape != (3,) or not np.isfinite(a).all() or (a < 0).any() or (a > 1).any()
               for a in arrays):
            raise ValueError("Absorption/transmission must be three finite fractions")
        if (arrays[0] + arrays[1] > 1).any():
            raise ValueError("Direct absorption plus transmission exceeds incident energy")
        for fraction in (self.backing_reflectance, self.anti_halation_absorption):
            if not math.isfinite(fraction) or not 0 <= fraction <= 1:
                raise ValueError("Invalid backing fraction")
        if not math.isfinite(self.sigma_mm) or self.sigma_mm <= 0:
            raise ValueError("Gaussian sigma must be positive finite millimetres")


def exposure_array(values):
    values = np.asarray(values, dtype=np.float64)
    if values.ndim != 3 or values.shape[2] != 3 or not values.size:
        raise ValueError("Expected nonempty H x W x 3 exposure")
    if not np.isfinite(values).all() or (values < 0).any():
        raise ValueError("Incident effective bands must be finite and nonnegative")
    return values


def gaussian_cells(sigma_pixels):
    """Integrate a Gaussian over destination cells; truncate at >= six sigma.

    Source cells are represented at their centres. Reject under-resolved kernels
    rather than silently changing their physical size or boosting their gain.
    """
    if not math.isfinite(sigma_pixels) or sigma_pixels < 1.25:
        raise ValueError("Scattering under-resolved: sigma must be >= 1.25 pixels")
    radius = math.ceil(6 * sigma_pixels)
    edges = np.arange(-radius, radius + 2, dtype=np.float64) - .5
    cdf = np.array([.5 * (1 + math.erf(x / (sigma_pixels * math.sqrt(2)))) for x in edges])
    kernel = np.diff(cdf)
    return kernel / kernel.sum()


def scatter(field, sigma_mm, frame_mm):
    h, w = field.shape[:2]
    frame = validate_frame(frame_mm)
    kx = gaussian_cells(sigma_mm * w / frame[0])
    ky = gaussian_cells(sigma_mm * h / frame[1])
    # The exposed frame is an aperture; no synthetic mirrored/wrapped sources.
    # Return outside the aperture is escaped energy, recorded in the ledger.
    return cv2.sepFilter2D(field, cv2.CV_64F, kx, ky, borderType=cv2.BORDER_CONSTANT)


def validate_frame(frame_mm):
    frame = np.asarray(frame_mm, dtype=np.float64)
    if frame.shape != (2,) or not np.isfinite(frame).all() or (frame <= 0).any():
        raise ValueError("Full frame dimensions must be positive finite millimetres")
    return frame


def transport(incident, parameters=Transport(), frame_mm=(36., 24.)):
    incident = exposure_array(incident)
    parameters.validate()
    frame_mm = validate_frame(frame_mm)
    a = np.asarray(parameters.direct_absorption)
    t = np.asarray(parameters.transmission)
    q = np.asarray(parameters.return_absorption)
    reflectance = parameters.backing_reflectance
    absorb = parameters.anti_halation_absorption
    direct = incident * a
    # The same absorptive backing is traversed on both outward and return paths.
    arriving_fraction = t * (1 - absorb) ** 2 * reflectance
    potential = incident * arriving_fraction
    if np.any(arriving_fraction):
        arriving = scatter(potential, parameters.sigma_mm, frame_mm)
    else:
        arriving = np.zeros_like(incident)
    returned = arriving * q
    pixel_area = float(frame_mm[0] * frame_mm[1]) / incident.shape[0] / incident.shape[1]

    def integral(field):
        return field.sum(axis=(0, 1), dtype=np.float64) * pixel_area

    source = integral(incident)
    escaped = integral(potential) - integral(arriving)
    losses = {
        "first_pass_unabsorbed_loss": source * (1 - a - t),
        "backing_outward_absorption": source * t * absorb,
        "backing_nonreturn_loss": source * t * (1 - absorb) * (1 - reflectance),
        "backing_inward_absorption": source * t * (1 - absorb) * reflectance * absorb,
        "frame_escape": escaped,
        "return_unabsorbed_loss": integral(arriving * (1 - q)),
    }
    accounted = integral(direct) + integral(returned) + sum(losses.values())
    ledger = {"incident": source.tolist(), "direct_absorbed": integral(direct).tolist(),
              "returned_absorbed": integral(returned).tolist(),
              "losses": {name: value.tolist() for name, value in losses.items()},
              "balance_residual": (source - accounted).tolist(),
              "units": "relative_effective_band_exposure_times_mm2_not_photons"}
    return direct, returned, ledger


def develop(exposure, response="identity"):
    exposure = exposure_array(exposure)
    if response == "identity":
        return exposure.copy()
    if response != "synthetic_layers_v1":
        raise ValueError("Unsupported layer response")
    # Authored monotonic density curves, independently applied to total exposure.
    # The positive readout is illustrative, NOT calibrated dye/print chemistry.
    half = np.array([.27, .31, .29])
    gamma = np.array([1.05, 1.10, 1.08])
    density = np.array([1.7, 1.8, 1.75]) * (exposure / (exposure + half)) ** gamma
    return -np.expm1(-math.log(10) * density)


def area_reduce(field, width, height):
    field = exposure_array(field)
    if not 0 < width <= field.shape[1] or not 0 < height <= field.shape[0]:
        raise ValueError("Area reduction must not enlarge the source")
    return cv2.resize(field, (width, height), interpolation=cv2.INTER_AREA)


def save_json(path, report):
    temporary = path.with_suffix(path.suffix + ".tmp")
    temporary.write_text(json.dumps(report, indent=2, allow_nan=False) + "\n", encoding="utf-8")
    temporary.replace(path)


def frame_dimensions(width, height):
    # Virtual full-frame gate, not the source camera sensor dimensions.
    return (36., 24.) if width >= height else (24., 36.)


def camera_to_srgb(metadata):
    prophoto_to_pcs = np.array([[.7977, .1352, .0313], [.2880, .7119, .0001], [0, 0, .8249]])
    srgb_to_pcs = np.array([[.4360747, .3850649, .1430804],
                            [.2225045, .7168786, .0606169], [.0139322, .0971045, .7141733]])
    matrix = np.asarray(metadata["camera_to_prophoto_d50"]).reshape(3, 3)
    if not np.isfinite(matrix).all() or abs(np.linalg.det(matrix)) < 1e-10:
        raise ValueError("Malformed technical color transform")
    return np.linalg.solve(srgb_to_pcs, prophoto_to_pcs) @ matrix


def display(light, ev):
    # Display clipping is explicit and occurs ONLY here, never in transport.
    light = np.clip(light * 2. ** ev, 0, 1)
    encoded = np.where(light <= .0031308, light * 12.92, 1.055 * light ** (1 / 2.4) - .055)
    return np.rint(encoded[:, :, ::-1] * 255).astype(np.uint8)


def read_rgb(path):
    field = cv2.imread(str(path), cv2.IMREAD_UNCHANGED)
    if field is None or field.dtype != np.float32 or field.ndim != 3 or field.shape[2] != 3:
        raise ValueError(f"Missing or invalid float RGB: {path}")
    return exposure_array(field[:, :, ::-1])


def region(field, bounds):
    if len(bounds) != 4 or not (0 <= bounds[0] < bounds[2] <= 1 and 0 <= bounds[1] < bounds[3] <= 1):
        raise ValueError("Invalid normalized region")
    h, w = field.shape[:2]
    x0, y0 = int(bounds[0] * w), int(bounds[1] * h)
    return field[y0:max(y0 + 1, int(bounds[3] * h)), x0:max(x0 + 1, int(bounds[2] * w))]


def validate_regions(regions):
    if not isinstance(regions, dict) or not regions:
        raise ValueError("Expected named inspection regions")
    for name, bounds in regions.items():
        if not isinstance(name, str) or not re.fullmatch(r"[a-z][a-z0-9_]{0,63}", name):
            raise ValueError("Region name must be a safe lowercase identifier")
        region(np.zeros((1, 1, 3)), bounds)
    return regions


def write_comparison(path, baseline, candidate, bounds, overview=False):
    rows = []
    for ev in (0, -2):
        fields = [region(field, bounds) for field in (baseline, candidate)]
        if overview:
            scale = min(1, 768 / max(fields[0].shape[:2]))
            h, w = fields[0].shape[:2]
            size = (max(1, round(w * scale)), max(1, round(h * scale)))
            fields = [cv2.resize(field, size, interpolation=cv2.INTER_AREA) for field in fields]
        images = [display(field, ev) for field in fields]
        images = [cv2.copyMakeBorder(image, 24, 0, 0, 0, cv2.BORDER_CONSTANT,
                                    value=(24, 24, 24)) for image in images]
        for image, label in zip(images, ("zero return", "with return")):
            cv2.putText(image, f"{label} {ev:+d} EV", (6, 16), cv2.FONT_HERSHEY_SIMPLEX,
                        .4, (220, 220, 220), 1, cv2.LINE_AA)
        rows.append(np.hstack(images))
    if not cv2.imwrite(str(path), np.vstack(rows)):
        raise OSError("Comparison image write failed")


def compare_resolution(lower_directory, incident, parameters, frame, metadata):
    reference = json.loads((lower_directory / "report.json").read_text(encoding="utf-8"))
    if reference["schema"] != SCHEMA or reference["status"] != "complete":
        raise ValueError("Resolution comparison requires a completed reference")
    if reference["parameters"] != json.loads(json.dumps(asdict(parameters))):
        raise ValueError("Resolution comparison parameters disagree")
    if reference["frame_mm"] != list(frame):
        raise ValueError("Resolution comparison physical frame disagrees")
    for key in ("source", "full_width", "full_height", "camera_to_prophoto_d50"):
        if reference["input"][key] != metadata[key]:
            raise ValueError("Resolution comparison RAW geometry or camera transform disagrees")
    lower = read_rgb(lower_directory / "input" / reference["input"]["camera_rgb"])
    if lower.shape[0] >= incident.shape[0] or lower.shape[1] >= incident.shape[1]:
        raise ValueError("Comparison input must have a lower resolution")
    _, fine_return, _ = transport(incident, parameters, frame)
    _, coarse_return, _ = transport(lower, parameters, frame)
    fine_reduced = area_reduce(fine_return, lower.shape[1], lower.shape[0])
    fine_mean = fine_return.mean(axis=(0, 1))
    return {
        "lower_report": str(lower_directory / "report.json"),
        "higher_shape": list(incident.shape[:2]), "lower_shape": list(lower.shape[:2]),
        "return_relative_l1": float(np.abs(coarse_return - fine_reduced).sum()
                                    / max(fine_reduced.sum(), 1e-30)),
        "integrated_return_relative_error_rgb": (coarse_return.mean(axis=(0, 1))
                                                / np.maximum(fine_mean, 1e-30) - 1).tolist(),
        "scope": "proxy convergence only; not full-resolution sensor or saturated-radiance recovery"}


def evaluate(args):
    args.output.mkdir()
    report = {"schema": SCHEMA, "status": "running", "integration_decision": "not_evaluated",
              "production_modified": False, "parameter_provenance": {
                  "measured": "decoded camera samples and processing-ceiling fractions",
                  "derived": "technical camera transform, area means, integrals, uncertainty transport",
                  "authored": "all transport fractions, virtual frame, Gaussian sigma and synthetic curves"}}
    report_path = args.output / "report.json"
    save_json(report_path, report)
    try:
        subprocess.run([str(args.adapter.resolve()), str(args.raw.resolve()),
                        str((args.output / "input").resolve()), str(args.long_edge)], check=True)
        metadata = json.loads((args.output / "input/input.json").read_text(encoding="utf-8"))
        if metadata["schema"] != "dfee.halation-reference-input.v1" or metadata["status"] != "complete":
            raise ValueError("Incomplete or unsupported RAW adapter output")
        incident = read_rgb(args.output / "input" / metadata["camera_rgb"])
        ceiling = read_rgb(args.output / "input" / metadata["ceiling_fraction"])
        if ceiling.shape != incident.shape or (ceiling > 1 + 1e-6).any():
            raise ValueError("Invalid processing-ceiling coverage")
        if list(incident.shape[:2]) != [metadata["height"], metadata["width"]]:
            raise ValueError("Input metadata dimensions disagree")
        if not np.allclose(incident.mean(axis=(0, 1)), metadata["full_camera_mean_rgb"], rtol=0, atol=2e-6):
            raise ValueError("Serialized RAW proxy lost exposure")
        transform = camera_to_srgb(metadata)
        frame = frame_dimensions(metadata["full_width"], metadata["full_height"])
        manifest = json.loads(args.regions.read_text(encoding="utf-8"))
        regions = validate_regions(manifest["regions"])
        parameters = Transport()
        LOG.info("transport start: %s", args.raw.name)
        direct, returned, ledger = transport(incident, parameters, frame)
        # Coverage, not recovered radiance: area * ceiling fraction survives reduction.
        # This diagnostic spreads possible clipped-channel influence, not guessed energy.
        _, uncertain_influence, _ = transport(ceiling, parameters, frame)
        report.update({"input": metadata, "frame_mm": frame, "parameters": asdict(parameters),
                       "energy_ledger": ledger, "regions": {}, "comparisons": [],
                       "uncertainty": {"sensor_headroom_known": False,
                           "ceiling_fraction_mean_rgb": ceiling.mean(axis=(0, 1)).tolist(),
                           "ceiling_is_not_sensor_saturation": True,
                           "plateau_audit": "separate CFA audit; .999 flag may miss a lower plateau",
                           "unflagged_samples_are_not_proven_reliable": True},
                       "resolution": {"sigma_pixels_xy": [parameters.sigma_mm * incident.shape[1] / frame[0],
                                                               parameters.sigma_mm * incident.shape[0] / frame[1]],
                                      "boundary": "zero exterior aperture; escaped return in ledger"}})
        for response in ("identity", "synthetic_layers_v1"):
            baseline = develop(direct, response) / np.asarray(parameters.direct_absorption)
            candidate = develop(direct + returned, response) / np.asarray(parameters.direct_absorption)
            base_srgb = baseline @ transform.T
            candidate_srgb = candidate @ transform.T
            report.setdefault("display_gamut", {})[response] = {
                "baseline_negative_channels": int((base_srgb < 0).sum()),
                "candidate_negative_channels": int((candidate_srgb < 0).sum()),
                "baseline_above_one_channels": int((base_srgb > 1).sum()),
                "candidate_above_one_channels": int((candidate_srgb > 1).sum())}
            write_comparison(args.output / f"{response}_overview.png", base_srgb, candidate_srgb,
                             [0, 0, 1, 1], overview=True)
            report["comparisons"].append(f"{response}_overview.png")
            # No per-image normalization. Same EV, transform and crop scale for both.
            for name, bounds in regions.items():
                if response == "identity" and bounds != [0, 0, 1, 1]:
                    write_comparison(args.output / f"{name}.png", base_srgb, candidate_srgb, bounds)
                    report["comparisons"].append(f"{name}.png")
        for name, bounds in regions.items():
            report["regions"][name] = {
                "incident_mean_rgb": region(incident, bounds).mean(axis=(0, 1)).tolist(),
                "direct_mean_rgb": region(direct, bounds).mean(axis=(0, 1)).tolist(),
                "return_mean_rgb": region(returned, bounds).mean(axis=(0, 1)).tolist(),
                "ceiling_fraction_mean_rgb": region(ceiling, bounds).mean(axis=(0, 1)).tolist(),
                "potential_ceiling_influence_mean_rgb": region(uncertain_influence, bounds).mean(axis=(0, 1)).tolist()}
        # Independent physical-radius and return-fraction sensitivity, not a stock fit.
        report["sensitivity"] = []
        for sigma in (.08, .24):
            for reflectance in (.05, .4):
                p = Transport(sigma_mm=sigma, backing_reflectance=reflectance)
                _, _, energy = transport(incident, p, frame)
                report["sensitivity"].append({"sigma_mm": sigma, "backing_reflectance": reflectance,
                                               "returned_absorbed": energy["returned_absorbed"]})
        # Downsample the already transported exposure as the definitive preview.
        reduced_incident = area_reduce(incident, incident.shape[1] // 2, incident.shape[0] // 2)
        _, lower_return, _ = transport(reduced_incident, parameters, frame)
        authoritative_preview = area_reduce(returned, lower_return.shape[1], lower_return.shape[0])
        report["preview"] = {
            "rule": "transport at reference resolution, then area-reduce before development",
            "authoritative_integral_error_rgb": (
                authoritative_preview.mean(axis=(0, 1)) / np.maximum(returned.mean(axis=(0, 1)), 1e-30) - 1).tolist(),
            "low_resolution_transport_relative_l1": float(np.abs(lower_return - authoritative_preview).sum()
                                                          / max(authoritative_preview.sum(), 1e-30)),
            "nonlinear_development_does_not_commute_with_reduction": True}
        if args.compare_to:
            report["resolution_convergence"] = compare_resolution(
                args.compare_to, incident, parameters, frame, metadata)
        report["status"] = "complete"
        report["integration_decision"] = "hold_for_visual_review_and_missing_radiometric_layer_calibration"
        save_json(report_path, report)
        LOG.info("complete: %s", report_path)
    except Exception as error:
        report.update(status="failed", error=str(error), integration_decision="do_not_integrate")
        save_json(report_path, report)
        raise


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--raw", type=Path, required=True)
    parser.add_argument("--adapter", type=Path, default=Path(
        "cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_halation_reference_input.exe"))
    parser.add_argument("--regions", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--long-edge", type=int, default=1536, choices=(1024, 1536, 2048))
    parser.add_argument("--compare-to", type=Path, help="Completed lower-resolution run of the same RAW")
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(name)s:%(levelname)s:%(message)s")
    evaluate(args)


if __name__ == "__main__":
    main()
