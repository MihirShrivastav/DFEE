"""Offline diagnostic reports must fail visibly rather than fabricate evidence."""

import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

import cv2
import numpy as np


SPEC = importlib.util.spec_from_file_location(
    "inspect_halation_maps", Path(__file__).resolve().parents[1]
    / "cpp_engine/tools/inspect_halation_maps.py")
audit = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(audit)


class HalationMapTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.source = self.root / "source"
        self.source.mkdir()
        self.output = self.root / "inspection"
        self.regions = {"source_filename": "test.raf", "regions": {"whole": [0, 0, 1, 1]}}
        (self.source / "report.json").write_text(json.dumps({"raw": "test.raf"}), encoding="utf-8")
        image = np.zeros((8, 12, 3), dtype=np.uint8)
        audit.save_image(self.source / "halation_zero.png", image)
        for name in ("stock_default", "red_extreme"):
            current = image.copy()
            current[:, :, 2] = 10
            audit.save_image(self.source / f"{name}.png", current)
            folder = self.source / f"{name}_maps"
            folder.mkdir()
            for key in (*audit.MAP_SCALES, "channel_balance"):
                value = .5 if key in ("after_gate", "gate") else 1
                audit.save_image(folder / f"{key}.tif", np.full((4, 6), value, np.float32))

    def report(self):
        return json.loads((self.output / "report.json").read_text(encoding="utf-8"))

    def test_measured_report_and_parity(self):
        audit.inspect(self.source, self.output, self.regions, self.source)
        report = self.report()
        self.assertEqual(report["status"], "complete")
        self.assertTrue(all(report["instrumentation_pixel_parity"].values()))
        region = report["cases"]["stock_default"]["whole"]
        self.assertEqual(region["source_before_sum"], 24)
        self.assertEqual(region["retained_fraction"], .5)
        self.assertEqual(region["red_gain_mean_rgb8"], 10)
        self.assertTrue((self.output / "stock_default_maps.png").is_file())

    def test_wrong_photo_is_recorded_as_failure(self):
        self.regions["source_filename"] = "other.raf"
        with self.assertRaisesRegex(ValueError, "different source"):
            audit.inspect(self.source, self.output, self.regions)
        self.assertEqual(self.report()["status"], "failed")

    def test_nonfinite_maps_are_rejected(self):
        audit.save_image(self.source / "stock_default_maps/energy.tif",
                         np.full((4, 6), np.nan, np.float32))
        with self.assertRaisesRegex(ValueError, "Invalid image"):
            audit.inspect(self.source, self.output, self.regions)
        self.assertEqual(self.report()["status"], "failed")

    def test_existing_evidence_is_not_overwritten(self):
        self.output.mkdir()
        with self.assertRaises(FileExistsError):
            audit.inspect(self.source, self.output, self.regions)

    def test_wrong_map_type_is_rejected(self):
        audit.save_image(self.source / "stock_default_maps/energy.tif",
                         np.ones((4, 6), np.uint8))
        with self.assertRaisesRegex(ValueError, "float32"):
            audit.inspect(self.source, self.output, self.regions)
        self.assertEqual(self.report()["status"], "failed")

    def test_wrong_render_depth_is_rejected(self):
        audit.save_image(self.source / "halation_zero.png", np.zeros((8, 12, 3), np.uint16))
        with self.assertRaisesRegex(ValueError, "RGB8"):
            audit.inspect(self.source, self.output, self.regions)
        self.assertEqual(self.report()["status"], "failed")

    def test_reference_change_is_not_reported_as_parity(self):
        reference = self.root / "reference"
        reference.mkdir()
        for path in self.source.glob("*.png"):
            audit.save_image(reference / path.name, np.zeros((8, 12, 3), np.uint8))
        with self.assertRaisesRegex(ValueError, "changed render pixels"):
            audit.inspect(self.source, self.output, self.regions, reference)
        self.assertEqual(self.report()["status"], "failed")

    def test_invalid_regions_are_rejected(self):
        for bounds in ([0, 0, 0, 1], [-.1, 0, 1, 1], [0, 0, 1.1, 1]):
            with self.subTest(bounds=bounds), self.assertRaises(ValueError):
                audit.region_slice(bounds, (4, 6))


if __name__ == "__main__":
    unittest.main()
