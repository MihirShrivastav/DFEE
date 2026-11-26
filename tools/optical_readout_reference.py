"""Isolated optical controls; effective Status M/A records are deliberately rejected."""

import argparse
from dataclasses import dataclass
import hashlib
import json
import os
from pathlib import Path
import sys
import time

import cv2
import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import forward_mapping_reference as functions
from tools import install_film_research_venv as environment
from tools import install_mapping_reference as mapping
from tools import install_optical_reference as dependency
from tools import raw_baseline_reference as baseline
from tools.clipped_highlight_reference import encode_srgb, panel
from tools.halation_reference import save_json

NAMES = ("kodak_ektachrome_100", "kodak_portra_400", "kodak_portra_endura")
EXTRA_NAMES = ("kodak_portra_800",)
SPECTRAL_CHUNK = 2048


@dataclass(frozen=True)
class OpticalAmounts:
    basis: str
    values: np.ndarray


class OpticalRuntime:
    def __init__(self):
        if Path(sys.prefix).resolve() != environment.TARGET.resolve():
            raise ValueError("Use the pinned shared research venv")
        environment.verify()
        if os.environ.get("NUMBA_DISABLE_JIT", "0") != "0":
            raise ValueError("Upstream JIT must remain enabled")
        os.environ["NUMBA_CACHE_DIR"] = str(environment.ROOT / "numba-cache")
        os.environ["NUMBA_NUM_THREADS"] = "8"
        self.sources = dependency.verify()
        mapping.load_dependencies()
        import colour
        from opt_einsum import contract
        self.colour = colour
        shape = colour.SpectralShape(380, 780, 5)
        self.wavelengths = np.arange(380., 781., 5)
        self.cmf = colour.MSDS_CMFS["CIE 1931 2 Degree Standard Observer"].copy().align(shape).values
        self.namespace = {"np": np, "colour": colour, "contract": contract, "SPECTRAL_SHAPE": shape}
        functions.selected_functions(dependency.ROOT / "model/develop.py", ["compute_density_spectral"], self.namespace)
        functions.selected_functions(dependency.ROOT / "utils/conversions.py", ["density_to_light"], self.namespace)
        functions.selected_functions(dependency.ROOT / "model/illuminants.py", ["standard_illuminant"], self.namespace)
        self.fast = functions.module(dependency.ROOT / "utils/fast_interp.py", "dfee_optical_upstream_fast_interp")

    def illuminant(self, name):
        if name not in ("D50", "D55", "D65", "A"):
            raise ValueError("Only explicitly supported CIE illuminants are available")
        return np.asarray(self.namespace["standard_illuminant"](name), float)

    def transmitted(self, density, light):
        density, light = np.asarray(density, float), np.asarray(light, float)
        if (not np.isfinite(density).all() or np.any(density < 0) or not np.isfinite(light).all()
                or np.any(light < 0) or density.shape[-1:] != light.shape or light.ndim != 1):
            raise ValueError("Optics requires finite nonnegative spectral density and illumination")
        return self.namespace["density_to_light"](density, light)

    def xyz(self, light, mask, normalization_light):
        denominator = float(np.sum(normalization_light*self.cmf[:, 1]))
        if not np.isfinite(denominator) or denominator <= 0:
            raise ValueError("Invalid photometric normalization")
        # Match the upstream equal-5nm-bin convention; bin width cancels in normalization.
        return np.asarray(light) @ self.cmf[mask] / denominator


class OpticalProfile:
    def __init__(self, name, runtime):
        if name not in NAMES+EXTRA_NAMES:
            raise ValueError("Unknown pinned optical profile")
        path = dependency.ROOT / "data/profiles" / (name+".json")
        data = path.read_bytes()
        self.profile = json.loads(data)
        self.basis = "spektrafilm_processed_amounts_sha256:"+hashlib.sha256(data).hexdigest()
        self.name, self.runtime = name, runtime
        source = self.profile["data"]
        if not np.array_equal(source["wavelengths"], runtime.wavelengths):
            raise ValueError("Optical profile wavelength grid differs")
        self.channel = np.asarray(source["channel_density"], float)
        self.base = np.asarray(source["base_density"], float)
        self.exposure = np.asarray(source["log_exposure"], float)
        self.curves = np.asarray(source["density_curves"], float)
        self.sensitivity = 10.**np.asarray(source["log_sensitivity"], float)
        if (self.channel.shape != (81, 3) or self.base.shape != (81,) or self.sensitivity.shape != (81, 3)
                or self.curves.shape != (len(self.exposure), 3) or not np.isfinite(self.curves).all()
                or not np.isfinite(self.exposure).all() or np.any(np.diff(self.exposure) <= 0)
                or not np.isfinite(self.sensitivity).all() or np.any(self.sensitivity < 0)):
            raise ValueError("Malformed processed optical profile")
        self.window = np.isfinite(self.channel).all(axis=1) & np.isfinite(self.base)
        if not self.window.any():
            raise ValueError("No common finite spectral support")
        # This matches upstream develop(): subtract curve minima, not measured D-min.
        self.minimum = self.curves.min(axis=0)

    def develop(self, log_exposure):
        values = np.asarray(log_exposure, float)
        if values.ndim != 2 or values.shape[1] != 3 or not len(values) or not np.isfinite(values).all():
            raise ValueError("Expected finite three-record log exposure rows")
        if np.any(values < self.exposure[0]) or np.any(values > self.exposure[-1]):
            raise ValueError("Outside processed profile support; endpoint hold is not automatic")
        amounts = self.runtime.fast.fast_interp(values[:, None, :], self.exposure, self.curves-self.minimum)[:, 0]
        return OpticalAmounts(self.basis, amounts)

    def density(self, state, window=None):
        if state.basis != self.basis:
            raise ValueError("Incompatible optical basis; Status records are not dye amounts")
        values = np.asarray(state.values, float)
        if values.ndim != 2 or values.shape[1] != 3 or not np.isfinite(values).all() or np.any(values < 0):
            raise ValueError("Invalid optical amounts")
        if len(values) > SPECTRAL_CHUNK:
            raise ValueError("Spectral primitive exceeds chunk budget; use chunked scan")
        mask = self.window if window is None else np.asarray(window)
        if mask.dtype != bool or mask.shape != (81,) or not mask.any() or np.any(mask & ~self.window):
            raise ValueError("Requested spectral window includes unknown basis/base")
        density = self.runtime.namespace["compute_density_spectral"](
            self.channel[mask], values[:, None, :], self.base[mask])[:, 0]
        if not np.isfinite(density).all() or np.any(density < 0):
            raise ValueError("Processed profile produces invalid negative total optical density")
        return density, mask

    def scan(self, state, viewing="D50"):
        values = np.asarray(state.values, float)
        if values.ndim != 2 or values.shape[1] != 3 or not len(values):
            raise ValueError("Expected nonempty three-amount rows")
        light = self.runtime.illuminant(viewing)
        rows = []
        for start in range(0, len(values), SPECTRAL_CHUNK):
            density, mask = self.density(OpticalAmounts(state.basis, values[start:start+SPECTRAL_CHUNK]))
            transmitted = self.runtime.transmitted(density, light[mask])
            rows.append(self.runtime.xyz(transmitted, mask, light))
        return np.concatenate(rows)

    def scan_bounds(self, state, viewing="D50"):
        lower = self.scan(state, viewing)
        light = self.runtime.illuminant(viewing)
        if np.any(self.runtime.cmf < 0):
            raise ValueError("Simple component bounds require nonnegative observer functions")
        # Passive, nonfluorescent material: unknown-bin transmission is in [0,1].
        # This bounds the integral without guessing missing density or spectra.
        width = self.runtime.xyz(light[~self.window][None], ~self.window, light)[0]
        return lower, lower+width

    def audit(self):
        light = self.runtime.illuminant("D50")
        full = light @ self.runtime.cmf
        retained = light[self.window] @ self.runtime.cmf[self.window]
        return {"basis": self.basis, "info": self.profile["info"], "metadata": self.profile["metadata"],
                "unknown_channel_components": int((~np.isfinite(self.channel)).sum()),
                "unknown_base_bins": int((~np.isfinite(self.base)).sum()),
                "negative_channel_components": int((self.channel < 0).sum()),
                "finite_window_nm": self.runtime.wavelengths[self.window].tolist(),
                "D50_retained_XYZ_fraction": (retained/full).tolist(),
                "D50_unknown_bin_XYZ_upper_contribution": ((full-retained)/full[1]).tolist(),
                "spectral_scope": "finite_common_bins_only_full_visible_XYZ_unavailable",
                "curve_minimum_subtracted": self.minimum.tolist(),
                "material_bridge": "unavailable_effective_Status_records_are_not_this_processed_basis"}


def paper_chain(negative, paper, negative_state, gain=1., *, printer_light=None):
    if (negative.profile["info"]["support"] != "film" or negative.profile["info"]["type"] != "negative"
            or paper.profile["info"]["support"] != "paper" or negative.profile["info"]["target_print"] != paper.name):
        raise ValueError("Negative/paper identity mismatch")
    if not np.isfinite(gain) or gain <= 0:
        raise ValueError("Invalid declared enlarger exposure")
    # Declared unfiltered D55 experimental enlarger, NOT the paper's TH-KG3 reference.
    mask = negative.window & np.isfinite(paper.sensitivity).all(axis=1)
    light = (negative.runtime.illuminant("D55") if printer_light is None
             else np.asarray(printer_light, float).copy())
    if light.shape != (81,) or not np.isfinite(light).all() or np.any(light < 0) or not light.any():
        raise ValueError("Expected finite nonnegative nonzero printer spectrum on the 81-bin grid")
    values = np.asarray(negative_state.values, float)
    if values.ndim != 2 or values.shape[1] != 3 or not len(values):
        raise ValueError("Expected nonempty negative amount rows")
    xyz_rows, exposure_rows = [], []
    for start in range(0, len(values), SPECTRAL_CHUNK):
        state = OpticalAmounts(negative_state.basis, values[start:start+SPECTRAL_CHUNK])
        density, mask = negative.density(state, mask)
        arriving = negative.runtime.transmitted(density, light[mask])
        paper_exposure = arriving @ paper.sensitivity[mask] * gain
        if not np.isfinite(paper_exposure).all() or np.any(paper_exposure <= 0):
            raise ValueError("Nonpositive/nonfinite paper exposure")
        xyz_rows.append(paper.scan(paper.develop(np.log10(paper_exposure))))
        exposure_rows.append(paper_exposure)
    return np.concatenate(xyz_rows), np.concatenate(exposure_rows)


def numerical_controls(runtime):
    light = runtime.illuminant("D50")
    zero = np.zeros((1, 81))
    np.testing.assert_array_equal(runtime.transmitted(zero, light)[0], light)
    grid = np.broadcast_to(np.linspace(0, 4, 81), (4, 81)).copy()
    a, b = runtime.transmitted(grid, light), runtime.transmitted(grid+.25, light)
    if not (b <= a).all():
        raise AssertionError("More nonnegative density increased transmitted energy")
    np.testing.assert_allclose(a, light*np.power(10., -grid), rtol=1e-14)
    mask = np.ones(81, bool)
    xyz = runtime.xyz(a, mask, light)
    independent = np.array([[sum(float(row[k])*float(runtime.cmf[k, c]) for k in range(81))
                              /sum(float(light[k])*float(runtime.cmf[k, 1]) for k in range(81))
                             for c in range(3)] for row in a])
    np.testing.assert_allclose(xyz, independent, rtol=2e-14, atol=2e-14)
    return {"zero_density_exact_illuminant": True, "nonnegative_density_energy_bound": True,
            "independent_integration_max_abs": float(np.max(np.abs(xyz-independent)))}


def run(output):
    if output.exists() or not output.resolve().is_relative_to(REPO / "test-outputs"):
        raise ValueError("Choose a new child of test-outputs")
    started = time.perf_counter()
    runtime = OpticalRuntime()
    profiles = {name: OpticalProfile(name, runtime) for name in NAMES}
    report = {"schema": "dfee.optical-readout-reference.v1", "pin": mapping.PIN,
              "runner_sha256": hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
              "interpreter": sys.executable, "numpy": np.__version__, "colour": runtime.colour.__version__,
              "sources": runtime.sources, "reuse": dependency.POLICY,
              "controls": numerical_controls(runtime), "profiles": {k: p.audit() for k, p in profiles.items()},
              "claim": "restricted_spectral_band_processed_profile_comparator_not_stock_calibration",
              "corrections": "no_black_white_correction_no_auto_balance_no_gamut_compression_no_glare_no_ACES",
              "legacy_Status_bridge": "rejected_as_incompatible", "app_changed": False,
              "full_grid_point_estimate": "unavailable_missing_profile_bins; passive_380_780nm_integral_bounds_reported",
              "RAW_comparison": "not_run_material_bridge_and_full_spectral_gate_unqualified"}
    ev = np.arange(-8., 9.)
    log_h = np.repeat((ev*np.log10(2))[:, None], 3, axis=1)
    e100_profile, negative, paper = [profiles[name] for name in NAMES]
    slide_state = e100_profile.develop(log_h)
    slide_xyz = e100_profile.scan(slide_state)
    negative_state = negative.develop(log_h)
    reference = negative.develop(np.zeros((1, 3)))
    density, mask = negative.density(reference)
    light = runtime.illuminant("D55")
    raw_paper = runtime.transmitted(density, light[mask]) @ paper.sensitivity[mask]
    # A single declared scalar test reference, independent of image, hue and Film EV.
    gain = float(1/np.exp(np.mean(np.log(raw_paper))))
    print_xyz, paper_exposure = paper_chain(negative, paper, negative_state, gain)
    report["paper_controls"] = {"enlarger": "unfiltered_D55_test_override_not_TH-KG3",
                               "gain": gain, "gain_rule": "one_scalar_geomean_paper_exposure_at_processed_logH0",
                               "paper_reference_illuminant": paper.profile["info"]["reference_illuminant"],
                               "reflection_claim": "upstream_density_readout_approximation_not_measured_paper_BRDF"}
    report["ramp"] = {"film_ev": ev.tolist(), "processed_log_exposure": log_h.tolist(),
                      "e100_XYZ_restricted": slide_xyz.tolist(), "paper_XYZ_restricted": print_xyz.tolist(),
                      "paper_exposure": paper_exposure.tolist()}
    lower, upper = e100_profile.scan_bounds(slide_state)
    report["e100_passive_spectral_bounds"] = {
        "XYZ_lower": lower.tolist(), "XYZ_upper": upper.tolist(),
        "assumption": "unknown_bins_passive_nonfluorescent_transmission_in_0_1",
        "claim": "absolute_integral_bounds_not_recovered_density_or_relative_color_accuracy_in_deep_shadows"}
    unknown_negative = ~negative.window
    upper_paper_extra = light[unknown_negative] @ paper.sensitivity[unknown_negative] * gain
    report["paper_controls"]["unknown_negative_bins_paper_exposure_upper_contribution"] = upper_paper_extra.tolist()
    report["paper_controls"]["output_scope"] = "conditional_restricted_band_output_not_propagated_full_paper_XYZ_bounds"
    rows = []
    report["display"] = {}
    for label, xyz in (("E100 restricted spectrum", slide_xyz), ("Portra-paper restricted spectrum", print_xyz)):
        rgb = xyz @ np.linalg.inv(baseline.SRGB_TO_PCS).T
        report["display"][label] = {"negative_components": int((rgb < 0).sum()), "above_one_components": int((rgb > 1).sum())}
        swatches = np.repeat(np.repeat(encode_srgb(rgb[None]), 40, axis=0), 48, axis=1)
        rows.append(panel(swatches, label+" | processed -8..+8 EV"))
    offsets = np.array([[.3, 0, 0], [0, .3, 0], [0, 0, .3], [.3, .3, 0], [0, .3, .3], [.3, 0, .3]])
    color_log_h = np.concatenate([offsets+level for level in (-1., 0., 1.)])
    colored_slide = e100_profile.scan(e100_profile.develop(color_log_h))
    colored_print = paper_chain(negative, paper, negative.develop(color_log_h), gain)[0]
    report["color_controls"] = {"coordinates": "authored_log_exposure_record_offsets_not_perceptual_hues",
                                "log_exposure": color_log_h.tolist(),
                                "E100_XYZ_restricted": colored_slide.tolist(),
                                "paper_XYZ_restricted": colored_print.tolist()}
    for label, xyz in (("E100 color controls", colored_slide), ("Portra-paper color controls", colored_print)):
        rgb = xyz.reshape(3, 6, 3) @ np.linalg.inv(baseline.SRGB_TO_PCS).T
        swatches = np.repeat(np.repeat(encode_srgb(rgb), 30, axis=0), 136, axis=1)
        rows.append(panel(swatches, label+" | processed log H -1 / 0 / +1"))
    output.mkdir(parents=True)
    if not cv2.imwrite(str(output / "restricted-band-ramps.png"),
                       np.rint(np.concatenate(rows)*255).astype(np.uint8)[:, :, ::-1]):
        raise RuntimeError("Failed to save optical diagnostic")
    report["seconds"] = time.perf_counter()-started
    report["compiled_interpolator_signatures"] = [str(s) for s in runtime.fast.fast_interp.nopython_signatures]
    if (hashlib.sha256(Path(__file__).read_bytes()).hexdigest() != report["runner_sha256"]
            or dependency.verify() != report["sources"]):
        raise ValueError("Optical producer changed during execution")
    report["decision"] = "accept_scoped_optical_math_hold_material_bridge_and_photographic_adoption"
    save_json(output / "report.json", report)
    print(json.dumps({"decision": report["decision"], "controls": report["controls"], "seconds": report["seconds"]}))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    run(parser.parse_args().output)
