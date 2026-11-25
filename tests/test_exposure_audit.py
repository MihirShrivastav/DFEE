"""Tests for the audit verifier; no real RAW files or camera profiles required."""

import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

import cv2
import numpy as np


SPEC = importlib.util.spec_from_file_location("inspect_exposure_audit",
    Path(__file__).resolve().parents[1] / "cpp_engine/tools/inspect_exposure_audit.py")
audit = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(audit)


class ExposureAuditTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.rgb = np.array([[[2, .5, -.1], [0, .5, .2]]], np.float32)
        self.counts = np.array([[1, 3]], np.float32)
        self.stage = {"proxy": "pixels.tif", "proxy_counts": "counts.tif", "width": 4, "height": 1,
                      "overall": {"rgb": [{"sum": 2}, {"sum": 2}, {"sum": .5}]}}
        self.save()

    def save(self):
        self.assertTrue(cv2.imwrite(str(self.root / "pixels.tif"), self.rgb[:, :, ::-1],
                                    [cv2.IMWRITE_TIFF_COMPRESSION, 1]))
        self.assertTrue(cv2.imwrite(str(self.root / "counts.tif"), self.counts,
                                    [cv2.IMWRITE_TIFF_COMPRESSION, 1]))

    def test_signed_above_white_values_and_weighted_energy_survive(self):
        np.testing.assert_array_equal(audit.read_proxy(self.root, self.stage), self.rgb)

    def test_max_pooling_or_missing_energy_fails(self):
        self.rgb[0, 0, 0] = 8
        self.save()
        with self.assertRaisesRegex(ValueError, "energy check"):
            audit.read_proxy(self.root, self.stage)

    def test_missing_pixel_coverage_fails(self):
        self.counts[0, 1] = 2
        self.save()
        with self.assertRaisesRegex(ValueError, "coverage"):
            audit.read_proxy(self.root, self.stage)

    def test_nonfinite_fails(self):
        self.rgb[0, 0, 0] = np.nan
        self.save()
        with self.assertRaisesRegex(ValueError, "Nonfinite"):
            audit.read_proxy(self.root, self.stage)

    def test_fractional_occupancy_fails(self):
        self.counts[0, 0] = 1.5
        self.save()
        with self.assertRaisesRegex(ValueError, "whole pixel"):
            audit.read_proxy(self.root, self.stage)

    def test_display_transform_is_fixed_and_does_not_change_evidence(self):
        before = self.rgb.copy()
        image = audit.display_rgb(self.rgb, -2)
        np.testing.assert_array_equal(self.rgb, before)
        self.assertEqual(image.dtype, np.uint8)
        self.assertLess(image[0, 0, 2], 255)

    def test_incomplete_native_run_is_not_published_as_success(self):
        (self.root / "report.json").write_text(json.dumps(
            {"schema": "dfee.exposure-audit.v1", "status": "running"}), encoding="utf-8")
        output = self.root / "inspection"
        with self.assertRaisesRegex(ValueError, "did not complete"):
            audit.inspect(self.root, output)
        report = json.loads((output / "report.json").read_text(encoding="utf-8"))
        self.assertEqual(report["status"], "failed")
        self.assertEqual(report["verified_stages"], [])


if __name__ == "__main__":
    unittest.main()
