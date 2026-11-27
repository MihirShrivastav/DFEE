import unittest
from pathlib import Path

import cv2

from tools.portra_color_reference import ATLAS_RECIPES, label, run, variants


class PortraColorReferenceTests(unittest.TestCase):
    def test_comparison_variants_isolate_palette_tone_and_exposure(self):
        specs = variants()
        self.assertEqual(len({v[0] for v in specs}), 6)
        self.assertEqual(specs[2][1], "portra800-v2-palette")
        self.assertEqual(specs[3][1], "portra800-authored-v2")
        self.assertEqual([v[2] for v in specs], [0,0,0,0,-1,1])
        self.assertEqual({v[1] for v in specs}, set(ATLAS_RECIPES))

    def test_labels_fit_crops(self):
        for key, recipe, film_ev in variants():
            width = cv2.getTextSize(label(key,film_ev), cv2.FONT_HERSHEY_SIMPLEX, .43, 1)[0][0]
            self.assertLessEqual(width, 240)

    def test_invalid_cases_fail_before_artifacts(self):
        for cases, overrides in (([],{}), (["flower","flower"],{}), (["unknown"],{}),
                                  (["flower"],{"night":1}), (["flower"],{"flower":float("nan")})):
            with self.assertRaises(ValueError):
                run(Path("not-created"), cases, overrides)


if __name__ == "__main__":
    unittest.main()
