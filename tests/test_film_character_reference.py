import copy
import unittest

import numpy as np

from tools import film_character_reference as reference


class CharacterReportTests(unittest.TestCase):
    def fixture(self):
        scene = dict(source_identity="raw", pixel_revision="revision")
        entry = dict(schema="dfee.film-character-render.v1", source_identity="raw", pixel_revision="revision",
            source_instance_id=1, working_space="linear_prophoto_d50", clipping_applied=False, stock_calibrated=False,
            geometry=dict(render_wh=[3, 2]), pixels=6, recipe="identity", identity_color_bypass=True,
            color_changed_pixels=0, consumed_capabilities=[])
        return entry, scene, np.full((2, 3, 3), .18, dtype=np.float32)

    def test_identity_and_actual_consumption(self):
        entry, scene, image = self.fixture()
        reference.verify_character(entry, scene, image)
        entry.update(recipe="gain", identity_color_bypass=False, color_changed_pixels=6,
                     consumed_capabilities=["local_exposure"])
        reference.verify_character(entry, scene, image)
        entry["consumed_capabilities"] = []
        with self.assertRaises(ValueError):
            reference.verify_character(entry, scene, image)

    def test_wrong_binding_geometry_and_clipping_rejected(self):
        entry, scene, image = self.fixture()
        for key, value in (("pixel_revision", "wrong"), ("source_identity", "other"), ("source_instance_id", 0),
                           ("clipping_applied", True), ("pixels", 7), ("stock_calibrated", True),
                           ("geometry", dict(render_wh=[2, 3])), ("color_changed_pixels", 1)):
            bad = copy.deepcopy(entry)
            bad[key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                reference.verify_character(bad, scene, image)
        image[0, 0, 0] = float("nan")
        with self.assertRaises(ValueError):
            reference.verify_character(entry, scene, image)

    def test_signed_statistics_do_not_clip(self):
        image = np.array([[[-1., -1., -1.], [2., 2., 2.]]])
        result = reference.image_stats(image)
        self.assertEqual(result["negative_channels"], 3)
        self.assertEqual(result["above_one_channels"], 3)
        self.assertLess(result["signed_Y_percentiles"][0], 0)
        self.assertGreater(result["signed_Y_percentiles"][-1], 1)

    def test_character_names_reject_traversal(self):
        for recipe, region in (("../identity", "overview"), ("identity", "../../elsewhere"),
                               ("not-a-recipe", "overview"), ("identity", "crop99")):
            with self.assertRaises(ValueError):
                reference.character_filename(recipe, region)
        self.assertEqual(reference.character_filename("identity", "overview"), "character-identity-overview.pfm")


if __name__ == "__main__":
    unittest.main()
