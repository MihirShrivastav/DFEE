import copy
from pathlib import Path
import tempfile
import unittest
import subprocess

import cv2
import numpy as np

from tools import clipped_highlight_reference as trace


class ClippedHighlightReferenceTests(unittest.TestCase):
    def setUp(self):
        self.audit = {"schema": "dfee.exposure-audit.v1", "status": "complete",
                      "clipped_highlight_trace": {"schema": "dfee.clipped-highlight-trace.v1",
                                                  "status": "complete", "correction_applied": False}}

    def test_requires_finished_opt_in_diagnosis(self):
        self.assertIs(trace.validate_audit(self.audit), self.audit["clipped_highlight_trace"])
        for key, value in (("status", "failed"), ("schema", "other")):
            invalid = copy.deepcopy(self.audit)
            invalid[key] = value
            with self.assertRaises(ValueError):
                trace.validate_audit(invalid)
        for key, value in (("status", "running"), ("schema", "other"), ("correction_applied", True)):
            invalid = copy.deepcopy(self.audit)
            invalid["clipped_highlight_trace"][key] = value
            with self.assertRaises(ValueError):
                trace.validate_audit(invalid)
        with self.assertRaises(ValueError):
            trace.validate_audit({"schema": "dfee.exposure-audit.v1", "status": "complete"})

    def test_display_encoding_once_and_no_source_mutation(self):
        source = np.array([[[0, .18, 1], [-.1, 2, .0031308]]], np.float32)
        original = source.copy()
        encoded = trace.encode_srgb(source)
        np.testing.assert_array_equal(source, original)
        np.testing.assert_allclose(encoded[0, 0], [0, .46135613, 1], atol=1e-6)
        np.testing.assert_allclose(encoded[0, 1], [0, 1, .040449936], atol=1e-6)

    def test_signed_float_crop_rgb_geometry(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source = np.array([[[-.2, .5, 2], [.1, .2, .3]]], np.float32)
            self.assertTrue(cv2.imwrite(str(root / "crop.pfm"), source[:, :, ::-1]))
            np.testing.assert_array_equal(trace.load_crop(root, "crop.pfm"), source)
            for invalid in ("../crop.pfm", "crop.png", "missing.pfm"):
                with self.assertRaises(ValueError):
                    trace.load_crop(root, invalid)

    def test_panel_preserves_native_pixels_below_label(self):
        source = np.full((20, 384, 3), .5, np.float32)
        panel = trace.panel(source, "native-scale control")
        self.assertEqual(panel.shape, (50, 384, 3))
        np.testing.assert_array_equal(panel[30:], np.full_like(source, 128 / 255))

    def test_pruning_refuses_non_owned_file(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source = root / "original.pfm"
            source.write_bytes(b"original")
            report = {"retention": [{"file": "original.pfm", "sha256": trace.digest(source)}]}
            with self.assertRaises(ValueError):
                trace.prune_owned_crops(root, report)
            self.assertTrue(source.exists())

    def test_pruning_verifies_hash_before_removing_anything(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "native").mkdir()
            source = root / "native/crop.pfm"
            source.write_bytes(b"generated")
            report = {"retention": [{"file": "native/crop.pfm", "sha256": "wrong"}]}
            with self.assertRaises(ValueError):
                trace.prune_owned_crops(root, report)
            self.assertTrue(source.exists())

    def test_independent_clipping_and_ratio_check(self):
        known, clipped = np.array([1., 2., 1.]), np.ones(3)
        sample = {"known_camera": known.tolist(), "clipped_camera": clipped.tolist(),
                  "clipped_channels": [1], "known_prophoto": known.tolist(),
                  "clipped_prophoto": clipped.tolist(),
                  "camera_chromaticity_l1_difference": float(np.abs(known / known.sum() - clipped / clipped.sum()).sum())}
        self.assertEqual(trace.verify_synthetic([sample], np.eye(3))["ratio_distorted_pairs"], 1)
        sample["clipped_channels"] = [0, 1]
        with self.assertRaises(ValueError):
            trace.verify_synthetic([sample], np.eye(3))

    @unittest.skipUnless(trace.AUDIT.is_file(), "active native audit not built")
    def test_native_rejects_duplicate_or_unknown_flags_before_io(self):
        for flags in (("--trace-clipped-highlight", "--trace-clipped-highlight"), ("--unknown",)):
            result = subprocess.run([str(trace.AUDIT), "root", "raw", "regions", "output", *flags],
                                    capture_output=True, text=True, check=False)
            self.assertEqual(result.returncode, 1)
            self.assertIn("unknown or duplicate audit flag", result.stderr)


if __name__ == "__main__":
    unittest.main()
