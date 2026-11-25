import copy
import unittest

import numpy as np

from tools import raw_highlight_comparison as comparison


class IdentityView:
    def render(self, scene, ev):
        return np.clip(scene * 2. ** ev, 0, 1)


class HighlightComparisonTests(unittest.TestCase):
    def fixture(self):
        return {"schema": "dfee.highlight-comparison-input.v1", "status": "complete",
                "film_applied": False, "scene_ev": 0,
                "adobe_storage": "already_srgb_encoded_no_second_encoding",
                "context": {"camera_to_working_matrix": np.eye(3).ravel().tolist()},
                "crops": [{"technical": "crop_0_technical.pfm", "adobe": "crop_0_adobe.pfm"}]}

    def test_complete_no_film_contract(self):
        np.testing.assert_array_equal(comparison.validate_native(self.fixture()), np.eye(3))
        for key, value in (("status", "failed"), ("film_applied", True), ("scene_ev", 1),
                           ("schema", "other"), ("adobe_storage", "linear")):
            data = self.fixture()
            data[key] = value
            with self.assertRaises(ValueError):
                comparison.validate_native(data)

    def test_exact_owned_crop_names(self):
        for key in ("technical", "adobe"):
            data = self.fixture()
            data["crops"][0][key] = "../unowned.pfm"
            with self.assertRaises(ValueError):
                comparison.validate_native(data)

    def test_singular_matrix_rejected(self):
        data = self.fixture()
        data["context"]["camera_to_working_matrix"] = [0] * 9
        with self.assertRaises(ValueError):
            comparison.validate_native(data)

    def test_native_scale_geometry_source_preserved_and_no_second_adobe_encoding(self):
        scene = np.full((384,384,3), .18, np.float32)
        adobe = np.full_like(scene, .5)
        original = copy.deepcopy((scene, adobe))
        result = comparison.comparison(scene, adobe, IdentityView())
        self.assertEqual(result.shape, (3 * 414, 3 * 384, 3))
        for row in range(3):
            np.testing.assert_allclose(result[row * 414 + 30:, 768:][0,0], [128/255] * 3)
        np.testing.assert_array_equal(scene, original[0])
        np.testing.assert_array_equal(adobe, original[1])

    def test_mismatched_geometry_rejected(self):
        with self.assertRaises(ValueError):
            comparison.comparison(np.ones((10,10,3)), np.ones((11,10,3)), IdentityView())


if __name__ == "__main__":
    unittest.main()
