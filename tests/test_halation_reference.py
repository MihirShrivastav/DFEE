"""Analytical acceptance tests for the offline exposure-first reference."""

import argparse
from dataclasses import replace
import json
from pathlib import Path
import sys
import tempfile
import unittest

import cv2
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools import halation_reference as model


class HalationReferenceTests(unittest.TestCase):
    metrics = {}

    def setUp(self):
        self.p = model.Transport(sigma_mm=.25)
        self.frame = (36., 24.)
        self.rng = np.random.default_rng(614)
        self.field = self.rng.random((192, 288, 3))

    def run_transport(self, field, parameters=None):
        return model.transport(field, parameters or self.p, self.frame)

    def test_scaling_and_superposition_before_development(self):
        second = self.rng.random(self.field.shape)
        d, r, _ = self.run_transport(self.field)
        d2, r2, _ = self.run_transport(second)
        ds, rs, _ = self.run_transport(self.field * 3.7)
        da, ra, _ = self.run_transport(self.field + second)
        np.testing.assert_allclose(ds, d * 3.7, atol=1e-14)
        np.testing.assert_allclose(rs, r * 3.7, atol=1e-14)
        np.testing.assert_allclose(da, d + d2, atol=1e-14)
        np.testing.assert_allclose(ra, r + r2, atol=1e-14)

    def test_equal_exposure_does_not_depend_on_object_or_position(self):
        image = np.zeros_like(self.field)
        image[70:90, 60:80] = [.4, .15, .05]
        image[70:90, 180:200] = [.4, .15, .05]
        _, returned, _ = self.run_transport(image)
        np.testing.assert_array_equal(returned[50:110, 40:100], returned[50:110, 160:220])

    def test_source_area_never_collapses_contribution(self):
        sums = []
        previous = None
        for half in (1, 3, 8, 20, 45):
            image = np.zeros_like(self.field)
            image[96-half:96+half, 144-half:144+half] = 1
            _, returned, ledger = self.run_transport(image)
            if previous is not None:
                self.assertTrue((returned >= previous - 1e-15).all())
            previous = returned
            sums.append(ledger["returned_absorbed"][0])
        self.assertTrue(np.all(np.diff(sums) > 0))
        self.metrics["source_area_return_red_integrals"] = sums

    def test_impulse_positive_local_monotonic_without_detached_ring(self):
        image = np.zeros_like(self.field)
        image[96, 144] = 1
        _, returned, _ = self.run_transport(image)
        profile = returned[96, 144:, 0]
        self.assertTrue((returned >= 0).all())
        self.assertTrue((np.diff(profile) <= 1e-15).all())
        self.assertGreater(profile[0], profile[1])
        self.assertEqual(profile[20], 0)
        self.metrics["impulse_red_profile_first_16"] = profile[:16].tolist()

    def test_edge_profile_no_overshoot_or_dark_rim(self):
        image = np.zeros_like(self.field)
        image[:, :144] = 1
        direct, returned, _ = self.run_transport(image)
        section = returned[96, 115:175, 0]
        self.assertTrue((np.diff(section) <= 1e-15).all())
        self.assertTrue((direct + returned >= direct).all())
        self.metrics["edge_red_profile"] = section.tolist()

    def test_uniform_field_has_only_accounted_uniform_interior_change(self):
        image = np.ones_like(self.field)
        direct, returned, ledger = self.run_transport(image)
        expected = np.asarray(self.p.transmission) * (1 - self.p.anti_halation_absorption) ** 2 \
            * self.p.backing_reflectance * np.asarray(self.p.return_absorption)
        np.testing.assert_allclose(returned[20:-20, 20:-20],
                                   np.broadcast_to(expected, returned[20:-20, 20:-20].shape), atol=1e-15)
        self.assertTrue((direct + returned >= direct).all())
        self.assertTrue(all(v > 0 for v in ledger["losses"]["frame_escape"]))
        self.metrics["uniform_interior_return_rgb"] = expected.tolist()

    def test_energy_budget_bounds_and_accounts_all_losses(self):
        for ah in (0, .2, .9, 1):
            _, _, ledger = self.run_transport(self.field, replace(self.p, anti_halation_absorption=ah))
            incident = np.array(ledger["incident"])
            absorbed = np.array(ledger["direct_absorbed"]) + ledger["returned_absorbed"]
            self.assertTrue((absorbed <= incident + 1e-10).all())
            np.testing.assert_allclose(ledger["balance_residual"], 0, atol=1e-10)
            for loss in ledger["losses"].values():
                self.assertTrue((np.array(loss) >= -1e-10).all())
        self.metrics["energy_balance_residual_rgb"] = ledger["balance_residual"]

    def test_stronger_anti_halation_reduces_return(self):
        amounts = []
        for ah in (0, .2, .5, .8, 1):
            _, returned, _ = self.run_transport(self.field, replace(self.p, anti_halation_absorption=ah))
            amounts.append(float(returned.sum()))
        self.assertTrue((np.diff(amounts) < 0).all())
        self.metrics["anti_halation_return_sweep"] = amounts

    def test_zero_return_is_exact_baseline_for_both_developers(self):
        for p in (replace(self.p, backing_reflectance=0), replace(self.p, anti_halation_absorption=1)):
            direct, returned, _ = self.run_transport(self.field, p)
            self.assertFalse(returned.any())
            for response in ("identity", "synthetic_layers_v1"):
                np.testing.assert_array_equal(model.develop(direct, response),
                                              model.develop(direct + returned, response))

    def test_monotonic_independent_layer_development_of_combined_exposure(self):
        ramp = np.repeat(np.linspace(0, 8, 1001)[None, :, None], 3, axis=2)
        for response in ("identity", "synthetic_layers_v1"):
            self.assertTrue((np.diff(model.develop(ramp, response), axis=1) >= 0).all())
        red_changed = ramp.copy()
        red_changed[:, :, 0] *= 2
        np.testing.assert_array_equal(model.develop(ramp, "synthetic_layers_v1")[:, :, 1:],
                                      model.develop(red_changed, "synthetic_layers_v1")[:, :, 1:])
        self.assertFalse(np.allclose(model.develop(ramp + ramp, "synthetic_layers_v1"),
                                     model.develop(ramp, "synthetic_layers_v1") * 2))

    def test_preview_integral_including_subpixel_source_is_preserved(self):
        field = np.zeros((384, 576, 3))
        field[191, 287] = [8, 2, 1]  # Deliberately not aligned to coarse pixel centre.
        _, returned, _ = self.run_transport(field)
        for shape in ((288, 192), (173, 115)):
            proxy = model.area_reduce(returned, *shape)
            np.testing.assert_allclose(proxy.mean(axis=(0, 1)), returned.mean(axis=(0, 1)),
                                       rtol=2e-7, atol=1e-14)
        np.testing.assert_allclose(model.area_reduce(field, 173, 115).mean(axis=(0, 1)),
                                   field.mean(axis=(0, 1)), rtol=2e-7, atol=1e-14)

    def test_physical_spread_is_resolution_invariant_when_resolved(self):
        widths = []
        for scale in (1, 2, 4):
            h, w = 192 * scale, 288 * scale
            field = np.zeros((h, w, 3))
            field[h//2, w//2] = 1
            _, returned, _ = self.run_transport(field)
            mass = returned[:, :, 0]
            x = np.arange(w) * self.frame[0] / w
            marginal = mass.sum(axis=0)
            centre = np.dot(x, marginal) / marginal.sum()
            sigma = np.sqrt(np.dot((x - centre) ** 2, marginal) / marginal.sum())
            widths.append(float(sigma))
            self.assertLess(abs(sigma / self.p.sigma_mm - 1), .012)
        self.metrics["physical_sigma_mm_by_resolution"] = widths

    def test_underresolved_kernel_is_rejected_not_gain_compensated(self):
        with self.assertRaisesRegex(ValueError, "under-resolved"):
            self.run_transport(np.ones((24, 36, 3)))

    def test_invalid_signed_nonfinite_or_energy_creating_inputs_fail(self):
        for value in (-.01, np.nan, np.inf):
            with self.assertRaises(ValueError):
                self.run_transport(np.full((8, 8, 3), value))
        with self.assertRaises(ValueError):
            self.run_transport(self.field, replace(self.p, transmission=(.8, .8, .8)))
        with self.assertRaises(ValueError):
            self.run_transport(self.field, replace(self.p, backing_reflectance=1.2))

    def test_invalid_geometry_is_rejected_even_for_zero_return(self):
        for frame in ((0, 24), (36, np.nan), (36,), (-36, 24)):
            with self.assertRaises(ValueError):
                model.transport(self.field, replace(self.p, backing_reflectance=0), frame)

    def test_ceiling_influence_is_not_brightness_reconstruction(self):
        incident = np.zeros_like(self.field)
        incident[95:98, 143:146] = [1, .2, .1]
        flags = np.zeros_like(incident)
        flags[95:98, 143:146, 0] = 1
        first = self.run_transport(incident)[1]
        spread = self.run_transport(flags)[1]
        self.assertGreater(spread[96, 140, 0], 0)
        self.assertFalse(spread[:, :, 1:].any())
        np.testing.assert_array_equal(first, self.run_transport(incident)[1])

    def test_kernel_is_normalized_symmetric_and_nonnegative(self):
        for sigma in (1.25, 2, 8):
            kernel = model.gaussian_cells(sigma)
            self.assertAlmostEqual(float(kernel.sum()), 1, places=15)
            self.assertTrue((kernel >= 0).all())
            np.testing.assert_allclose(kernel, kernel[::-1], atol=2e-16)

    def test_off_frame_return_escapes_instead_of_wrapping_or_mirroring(self):
        field = np.zeros_like(self.field)
        field[0, 0] = 1
        _, returned, ledger = self.run_transport(field)
        self.assertFalse(returned[-1].any())
        self.assertFalse(returned[:, -1].any())
        self.assertTrue(all(value > 0 for value in ledger["losses"]["frame_escape"]))

    def test_float_input_channel_order_is_rgb_and_signed_transport_is_rejected(self):
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "input.pfm"
            original = np.array([[[.8, .2, .1], [1.2, .3, .5]]], dtype=np.float32)
            self.assertTrue(cv2.imwrite(str(path), original[:, :, ::-1]))
            np.testing.assert_array_equal(model.read_rgb(path), original)
            original[0, 0, 0] = -.1
            self.assertTrue(cv2.imwrite(str(path), original[:, :, ::-1]))
            with self.assertRaisesRegex(ValueError, "nonnegative"):
                model.read_rgb(path)

    def test_display_clipping_cannot_modify_transport_values(self):
        signed = np.array([[[-.2, .4, 3.]]])
        preserved = signed.copy()
        shown = model.display(signed, 0)
        np.testing.assert_array_equal(signed, preserved)
        np.testing.assert_array_equal(shown[0, 0, [0, 2]], [255, 0])

    def test_regions_cannot_write_outside_the_guarded_directory(self):
        for name in ("../escape", "C:/outside", "nested/name", "", "two words"):
            with self.assertRaises(ValueError):
                model.validate_regions({name: [0, 0, 1, 1]})
        with self.assertRaises(ValueError):
            model.validate_regions({"lamp": [0, 0, np.nan, 1]})
        self.assertEqual(model.validate_regions({"lamp_core": [0, 0, 1, 1]}),
                         {"lamp_core": [0, 0, 1, 1]})

    def test_resolution_comparison_rejects_mismatched_or_incomplete_inputs(self):
        metadata = {"source": "synthetic.raw", "full_width": 576, "full_height": 384,
                    "camera_to_prophoto_d50": np.eye(3).ravel().tolist()}
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "input").mkdir()
            lower = self.field.astype(np.float32)
            self.assertTrue(cv2.imwrite(str(root / "input/camera.pfm"), lower[:, :, ::-1]))
            report = {"schema": model.SCHEMA, "status": "complete", "frame_mm": self.frame,
                      "parameters": model.asdict(self.p), "input": dict(metadata, camera_rgb="camera.pfm")}
            model.save_json(root / "report.json", report)
            higher = cv2.resize(lower, (576, 384), interpolation=cv2.INTER_NEAREST)
            result = model.compare_resolution(root, higher, self.p, self.frame, metadata)
            self.assertLess(result["return_relative_l1"], .01)
            for changed in (dict(metadata, source="different.raw"), dict(metadata, full_width=100)):
                with self.assertRaisesRegex(ValueError, "disagrees"):
                    model.compare_resolution(root, higher, self.p, self.frame, changed)
            with self.assertRaisesRegex(ValueError, "frame disagrees"):
                model.compare_resolution(root, higher, self.p, (24., 36.), metadata)
            report["status"] = "running"
            model.save_json(root / "report.json", report)
            with self.assertRaisesRegex(ValueError, "completed"):
                model.compare_resolution(root, higher, self.p, self.frame, metadata)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    result = unittest.TextTestRunner(verbosity=2).run(unittest.defaultTestLoader.loadTestsFromTestCase(HalationReferenceTests))
    if args.output:
        args.output.mkdir()
        model.save_json(args.output / "report.json", {
            "schema": "dfee.halation-reference-tests.v1", "tests_run": result.testsRun,
            "passed": result.wasSuccessful(), "failures": [str(t) for t, _ in result.failures],
            "errors": [str(t) for t, _ in result.errors], "metrics": HalationReferenceTests.metrics})
    raise SystemExit(0 if result.wasSuccessful() else 1)
