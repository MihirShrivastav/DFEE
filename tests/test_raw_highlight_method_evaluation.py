import copy
import unittest

import numpy as np

from tools import raw_highlight_method_evaluation as evaluation


class IdentityView:
    def render(self, scene, ev):
        return np.clip(scene * 2. ** ev, 0, 1)


class MethodEvaluationTests(unittest.TestCase):
    def fixture(self):
        return {"schema": "dfee.libraw-highlight-kernel-input.v1", "status": "complete",
                "app_changed": False, "end_to_end_libraw_mode_comparison": False,
                "methods": {method: {"crop": f"{method}_crop.pfm",
                                     "overview": f"{method}_overview.pfm",
                                     "camera_max_abs_delta_from_matched_control": 0}
                            for method in evaluation.METHODS}}

    def test_contract_and_owned_filenames(self):
        evaluation.validate_native(self.fixture())
        for key, value in (("schema", "other"), ("status", "running"),
                           ("app_changed", True), ("end_to_end_libraw_mode_comparison", True)):
            metadata = self.fixture()
            metadata[key] = value
            with self.assertRaises(ValueError):
                evaluation.validate_native(metadata)
        for kind in ("overview", "crop"):
            metadata = self.fixture()
            metadata["methods"][evaluation.METHODS[0]][kind] = "../unowned.pfm"
            with self.assertRaises(ValueError):
                evaluation.validate_native(metadata)

    def test_reject_changed_control_and_unexpected_methods(self):
        metadata = self.fixture()
        metadata["methods"][evaluation.METHODS[0]]["camera_max_abs_delta_from_matched_control"] = .01
        with self.assertRaises(ValueError):
            evaluation.validate_native(metadata)
        metadata = self.fixture()
        metadata["methods"]["other"] = {}
        with self.assertRaises(ValueError):
            evaluation.validate_native(metadata)

    def test_fixed_ev_columns_native_scale_and_source_preservation(self):
        fields = [np.full((384, 384, 3), value, np.float32) for value in (.1, .2, .3)]
        originals = copy.deepcopy(fields)
        result = evaluation.comparison(fields, IdentityView())
        self.assertEqual(result.shape, (1242, 1152, 3))
        for row, ev in enumerate((-2, 0, 2)):
            for column, value in enumerate((.1, .2, .3)):
                expected = round(min(1, value * 2. ** ev) * 255) / 255
                np.testing.assert_allclose(result[row * 414 + 30, column * 384], expected, atol=1e-7)
        for field, original in zip(fields, originals):
            np.testing.assert_array_equal(field, original)

    def test_geometry_and_mutation_rejected(self):
        fields = [np.full((8, 8, 3), .1, np.float32) for _ in range(3)]
        with self.assertRaises(ValueError):
            evaluation.comparison(fields[:2], IdentityView())
        with self.assertRaises(ValueError):
            evaluation.comparison(fields[:2] + [np.zeros((9, 8, 3))], IdentityView())

        class MutatingView:
            def render(self, scene, ev):
                scene[:] *= 2
                return scene

        with self.assertRaises(ValueError):
            evaluation.comparison(fields, MutatingView())


if __name__ == "__main__":
    unittest.main()
