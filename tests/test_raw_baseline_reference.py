"""BASE-01A tests; real OCIO reference, no RAW corpus needed for unit checks."""

import argparse
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

import cv2
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools import raw_baseline_reference as baseline


class RawBaselineTests(unittest.TestCase):
    metrics = {}

    @classmethod
    def setUpClass(cls):
        cls.view = baseline.AcesView()

    def setUp(self):
        self.rng = np.random.default_rng(901)
        self.camera = self.rng.random((24, 36, 3))

    def test_scene_exposure_scaling_and_exact_black(self):
        matrix = [[1.4, -.3, .1], [-.2, 1.2, 0], [.1, -.1, 1.1]]
        base = baseline.scene_samples(self.camera, matrix)
        for ev in (-6, -2, 0, 2, 6):
            np.testing.assert_allclose(baseline.scene_samples(self.camera, matrix, ev), base * 2. ** ev,
                                       atol=0, rtol=0)
        black = baseline.scene_samples(np.zeros((1, 1, 3)), matrix)
        np.testing.assert_array_equal(black, 0)
        np.testing.assert_array_equal(self.view.render(black), 0)

    def test_signed_and_above_one_values_survive_technical_and_ap0_boundaries(self):
        source = np.array([[[0., 1., 0.], [3., 3., 3.]]])
        technical = baseline.scene_samples(source, [[1, -.5, 0], [0, 1, 0], [0, 0, 1]])
        self.assertLess(technical.min(), 0)
        self.assertGreater(technical.max(), 1)
        ap0 = technical @ self.view.to_ap0.T
        self.assertLess(ap0.min(), 0)
        self.assertGreater(ap0.max(), 1)
        self.assertTrue(np.isfinite(self.view.render(technical)).all())

    def test_d50_equal_rgb_adapts_to_ap0_equal_rgb(self):
        matrix = baseline.prophoto_to_ap0()
        np.testing.assert_allclose(matrix @ np.ones(3), 1, atol=1e-10)
        self.metrics["adapted_neutral_max_error"] = float(np.max(np.abs(matrix @ np.ones(3) - 1)))

    def test_colored_conversion_matches_independent_lms_path(self):
        # Solve the source/destination white cone responses per sample, rather
        # than repeating the implementation's composed RGB matrix expression.
        pixels = self.rng.uniform(-.2, 4, (3, 7, 3))
        source_white = baseline.PROPHOTO_TO_PCS.sum(axis=1)
        target_white = baseline.AP0_TO_XYZ.sum(axis=1)
        cone_gains = (baseline.BRADFORD @ target_white) / (baseline.BRADFORD @ source_white)
        expected = np.empty_like(pixels)
        for y in range(pixels.shape[0]):
            for x in range(pixels.shape[1]):
                xyz = baseline.PROPHOTO_TO_PCS @ pixels[y, x]
                cones = baseline.BRADFORD @ xyz
                adapted_xyz = np.linalg.solve(baseline.BRADFORD, cones * cone_gains)
                expected[y, x] = np.linalg.solve(baseline.AP0_TO_XYZ, adapted_xyz)
        np.testing.assert_allclose(pixels @ self.view.to_ap0.T, expected, rtol=1e-13, atol=1e-13)

    def test_ap0_matrix_matches_published_primaries_and_white(self):
        # Reconstruct from published xy values, independently of the matrix literals.
        xy = np.array([[.7347, .2653], [0, 1], [.0001, -.077]])
        primaries = np.stack((xy[:, 0] / xy[:, 1], np.ones(3),
                              (1 - xy.sum(axis=1)) / xy[:, 1]))
        white = np.array([.32168 / .33767, 1, (1 - .32168 - .33767) / .33767])
        derived = primaries @ np.diag(np.linalg.solve(primaries, white))
        np.testing.assert_allclose(baseline.AP0_TO_XYZ, derived, atol=5e-10, rtol=0)

    def test_round_trip_preserves_signed_colors(self):
        colors = self.rng.uniform(-.5, 16, (24, 36, 3))
        restored = colors @ self.view.to_ap0.T @ np.linalg.inv(self.view.to_ap0).T
        np.testing.assert_allclose(restored, colors, rtol=1e-12, atol=1e-12)
        self.metrics["matrix_roundtrip_max_absolute_error"] = float(np.max(np.abs(restored - colors)))

    def test_viewing_never_mutates_scene_even_when_ocio_mutates_its_buffer(self):
        source = self.rng.uniform(-.1, 4, (24, 36, 3))
        original = source.copy()
        for ev in (-2, 0, 2):
            shown = self.view.render(source, ev)
            self.assertFalse(np.shares_memory(shown, source))
        np.testing.assert_array_equal(source, original)

    def test_scene_and_view_exposure_are_separate_but_equivalent_at_display(self):
        reference = baseline.scene_samples(self.camera, np.eye(3))
        placed = baseline.scene_samples(self.camera, np.eye(3), 1)
        self.assertFalse(np.array_equal(reference, placed))
        np.testing.assert_array_equal(self.view.render(reference, 1), self.view.render(placed, 0))
        np.testing.assert_array_equal(self.camera, reference)

    def test_ocio_reference_is_applied_once_without_extra_srgb_transfer(self):
        neutral = np.full((1, 1, 3), .18)
        expected = np.array([.18, .18, .18], dtype=np.float32)
        self.view.cpu.applyRGB(expected)
        actual = self.view.render(neutral)[0, 0]
        np.testing.assert_allclose(actual, expected, atol=2e-6)
        # Known pinned reference anchor, not a fit to a photograph's brightness.
        np.testing.assert_allclose(actual, [.3491874, .34918812, .3491878], atol=2e-6)
        self.metrics["aces_18_percent_neutral_encoded_rgb"] = actual.tolist()

    def test_neutral_ramp_monotonic_and_finite_across_exposure_stops(self):
        values = np.concatenate(([0], .18 * 2. ** np.linspace(-16, 16, 257)))
        ramp = np.repeat(values[None, :, None], 3, axis=2)
        shown = self.view.render(ramp)
        self.assertTrue(np.isfinite(shown).all())
        self.assertTrue((np.diff(shown, axis=1) >= -2e-6).all())
        self.assertLess(float(np.max(np.ptp(shown, axis=2))), 1e-5)

    def test_pinned_config_and_no_creative_look(self):
        info = self.view.provenance
        self.assertEqual(info["ocio_version"], "2.6.0")
        self.assertEqual(info["config"], baseline.CONFIG)
        self.assertEqual(info["display"], baseline.DISPLAY)
        self.assertEqual(info["view"], baseline.VIEW)
        self.assertEqual(info["creative_looks"], [])
        self.assertTrue(info["display_encoding_already_applied"])

    def test_unknown_config_or_view_fails_without_silent_fallback(self):
        for name, value in (("CONFIG", "not-a-config"), ("VIEW", "not-a-view"), ("DISPLAY", "not-a-display")):
            with mock.patch.object(baseline, name, value):
                with self.assertRaises(Exception):
                    baseline.AcesView()

    def test_nonfinite_or_out_of_range_controls_and_pixels_fail(self):
        for ev in (np.nan, np.inf, -17, 17):
            with self.assertRaises(ValueError):
                self.view.render(self.camera, ev)
        for value in (np.nan, np.inf):
            field = self.camera.copy()
            field[0, 0, 0] = value
            with self.assertRaises(ValueError):
                self.view.render(field)
        with self.assertRaises(ValueError):
            baseline.scene_samples(-self.camera, np.eye(3))
        with self.assertRaises(ValueError):
            baseline.scene_samples(self.camera, np.zeros((3, 3)))
        with self.assertRaises(ValueError):
            self.view.render(np.zeros((3, 3)))

    def test_area_reduction_preserves_linear_mean_not_display_order(self):
        scene = np.zeros((64, 64, 3), dtype=np.float64)
        scene[::2, ::2] = 8
        small = cv2.resize(scene, (32, 32), interpolation=cv2.INTER_AREA)
        np.testing.assert_allclose(small.mean(axis=(0, 1)), scene.mean(axis=(0, 1)), atol=1e-12)
        reduced_display = cv2.resize(self.view.render(scene), (32, 32), interpolation=cv2.INTER_AREA)
        viewed_small = self.view.render(small)
        self.assertGreater(float(np.abs(viewed_small - reduced_display).mean()), .1)

    def test_png_roundtrip_quantizes_encoded_values_only(self):
        encoded = np.array([[[.25, .5, .75], [0., 1., .18]]])
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "encoded.png"
            report = baseline.write_png(path, encoded)
            image = cv2.imread(str(path))[:, :, ::-1]
            np.testing.assert_array_equal(image, np.rint(encoded * 255).astype(np.uint8))
            self.assertEqual(report["sha256"], hashlib.sha256(path.read_bytes()).hexdigest())

    def test_annotations_support_opencv5_without_quantizing_image_samples(self):
        left = np.full((12, 100, 3), .123456789)
        right = np.full_like(left, .7654321)
        pair = baseline.annotated_pair(left, right, 0)
        self.assertEqual(pair.shape, (36, 200, 3))
        np.testing.assert_array_equal(pair[24:, :100], left)
        np.testing.assert_array_equal(pair[24:, 100:], right)

    def make_input(self, root):
        directory = root / "case/input"
        directory.mkdir(parents=True)
        rgb = self.camera.astype(np.float32)
        cv2.imwrite(str(directory / "camera.pfm"), rgb[:, :, ::-1])
        cv2.imwrite(str(directory / "ceiling_fraction.tif"), np.zeros_like(rgb), [cv2.IMWRITE_TIFF_COMPRESSION, 8])
        meta = {"schema": "dfee.halation-reference-input.v1", "status": "complete",
                "camera_rgb": "camera.pfm", "ceiling_fraction": "ceiling_fraction.tif",
                "width": 36, "height": 24, "full_width": 36, "full_height": 24,
                "full_camera_mean_rgb": rgb.astype(np.float64).mean(axis=(0, 1)).tolist(),
                "camera_to_prophoto_d50": np.eye(3).ravel().tolist(),
                "technical_full_resolution": {"working_space": "linear_prophoto_d50", "exposure_ev": 0}}
        baseline.save_json(directory / "input.json", meta)
        return directory, meta

    def test_input_contract_checks_coverage_means_and_filenames(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory, meta = self.make_input(Path(temporary))
            camera, ceiling, _ = baseline.read_input(directory)
            self.assertEqual(camera.shape, (24, 36, 3))
            self.assertFalse(ceiling.any())
            for updates in ({"camera_rgb": "../outside.pfm"}, {"status": "running"},
                            {"width": 99}, {"full_camera_mean_rgb": [99, 99, 99]}):
                baseline.save_json(directory / "input.json", dict(meta, **updates))
                with self.assertRaises(ValueError):
                    baseline.read_input(directory)

    def test_pruning_only_removes_known_owned_proxies_with_a_manifest(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            directory, _ = self.make_input(root)
            protected = directory / "user-photo.jpg"
            protected.write_bytes(b"not ours")
            baseline.prune_inputs(directory, root)
            self.assertTrue(protected.exists())
            self.assertTrue((directory / "input.json").exists())
            self.assertFalse((directory / "camera.pfm").exists())
            manifest = json.loads((directory / "retention.json").read_text())
            self.assertEqual(manifest["status"], "pruned")
            self.assertEqual(len(manifest["files"]), 2)

    def test_pruning_rejects_escape_or_changed_filename_without_removal(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            directory, meta = self.make_input(root)
            with self.assertRaises(ValueError):
                baseline.prune_inputs(directory, root / "different")
            baseline.save_json(directory / "input.json", dict(meta, camera_rgb="../../outside.pfm"))
            with self.assertRaises(ValueError):
                baseline.prune_inputs(directory, root)
            self.assertTrue((directory / "camera.pfm").exists())

    def test_evaluation_failure_is_recorded_not_marked_complete(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            args = argparse.Namespace(adapter=root / "missing.exe", long_edge=1536)
            with self.assertRaises(OSError):
                baseline.evaluate_case(root / "missing.raw", root / "case", {"centre": [0, 0, 1, 1]}, args, self.view)
            report = json.loads((root / "case/report.json").read_text())
            self.assertEqual(report["status"], "failed")
            self.assertEqual(report["decision"], "hold_failed_evaluation")

    def test_existing_output_and_invalid_control_fail_before_decode(self):
        args = argparse.Namespace(scene_ev=np.nan, view_ev=0, output=Path("test-outputs"))
        with self.assertRaises(ValueError):
            baseline.run(args)
        args.scene_ev = 0
        with self.assertRaises(ValueError):
            baseline.run(args)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    result = unittest.TextTestRunner(verbosity=2).run(unittest.defaultTestLoader.loadTestsFromTestCase(RawBaselineTests))
    if args.output:
        args.output.mkdir()
        baseline.save_json(args.output / "report.json", {
            "schema": "dfee.raw-baseline-tests.v1", "tests_run": result.testsRun,
            "passed": result.wasSuccessful(), "failures": [str(t) for t, _ in result.failures],
            "errors": [str(t) for t, _ in result.errors], "metrics": RawBaselineTests.metrics})
    raise SystemExit(0 if result.wasSuccessful() else 1)
