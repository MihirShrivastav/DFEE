import importlib.util
from pathlib import Path
import unittest

from PIL import Image

SPEC = importlib.util.spec_from_file_location(
    "grain_preview_comparison", Path(__file__).resolve().parents[1] /
    "cpp_engine/tools/grain_preview_comparison.py")
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class GrainPreviewComparisonTests(unittest.TestCase):
    def test_signed_residual_not_absolute_difference(self):
        off = Image.new("RGB", (2, 1), (100, 100, 100))
        on = Image.new("RGB", (2, 1))
        on.putdata([(90, 90, 90), (110, 110, 110)])
        result = MODULE.residual_stats(on, off, (0, 0, 2, 1))
        self.assertAlmostEqual(result["mean"], 0)
        self.assertAlmostEqual(result["stddev"], 10)

    def test_rejects_mismatched_geometry_and_outside_region(self):
        image = Image.new("RGB", (2, 2))
        with self.assertRaises(ValueError):
            MODULE.residual_stats(image, Image.new("RGB", (3, 3)), (0, 0, 2, 2))
        with self.assertRaises(ValueError):
            MODULE.residual_stats(image, image, (0, 0, 3, 2))


if __name__ == "__main__":
    unittest.main()
