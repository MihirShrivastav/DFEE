import copy
import json
from pathlib import Path
import tempfile
import unittest

import numpy as np

from tools import kodachrome64_palette_reference as palette


class PaletteReferenceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.samples = palette.color.swatches([(0,.08,45), (0,.3,255), (2,.3,105), (-2,.16,60)])
        cls.data = palette.native_samples(cls.samples)

    def test_tone_and_baseline_are_exactly_preserved(self):
        prior = palette.body.native_samples(self.samples)
        self.assertEqual(self.data["rows"]["baseline"], prior["rows"]["body-mild"])
        for profile in self.data["profiles"].values():
            self.assertEqual(profile["tone_ev_curve"], prior["profiles"]["body-mild"]["tone_ev_curve"])

    def test_manifest_and_ablation_boundaries_are_enforced(self):
        baseline = self.data["profiles"]["baseline"]
        for name in palette.NAMES:
            changed = copy.deepcopy(self.data["profiles"])
            changed[name]["zones_shadow_mid_highlight"][1]["hue_chroma_gain"][0] += .1
            with self.assertRaises(ValueError):
                palette.verify_profiles(changed, baseline)

    def test_native_stages_replay_independently(self):
        for name in palette.NAMES:
            expected = palette.color.replay(self.data["rows"][name], self.data["profiles"][name])
            for stage, values in expected.items():
                np.testing.assert_allclose([r[stage] for r in self.data["rows"][name]], values,
                                           rtol=5e-6, atol=1e-9)

    def test_all_numerical_gates_and_strict_report_serialization(self):
        report, image = palette.numerical(palette.color.baseline.AcesView())
        json.dumps(report, allow_nan=False)
        self.assertTrue(report["passed"], [c for c in report["checks"] if not c["passed"]])
        self.assertEqual(image.shape, (270,384,3))
        for name in ("baseline", "candidate"):
            self.assertEqual(len(report["families"][name]), 11)

    def test_local_response_does_not_depend_on_other_samples(self):
        alone = palette.native_samples(self.samples[:1])
        for name in palette.NAMES:
            self.assertEqual(alone["rows"][name][0], self.data["rows"][name][0])

    def test_black_neutrals_signed_and_hdr(self):
        data = palette.native_samples([[0,0,0],[-1,-1,-1],[.18,.18,.18],[-.1,.2,4],[8,.3,.2]])
        for name in palette.NAMES:
            rows = data["rows"][name]
            self.assertEqual(rows[0]["output"], [0,0,0])
            self.assertEqual(rows[1]["output"], [-1,-1,-1])
            self.assertEqual(rows[2]["output"], data["rows"]["baseline"][2]["output"])
            self.assertTrue(np.isfinite([r["output"] for r in rows]).all())

    def test_invalid_samples_outputs_and_cases_rejected(self):
        for values in ([],[[1,2]],[[1,2,np.nan]],[[1e30,0,0]]):
            with self.assertRaises(ValueError):
                palette.native_samples(values)
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaises(ValueError):
                palette.run(Path(tmp), [])
        with self.assertRaises(ValueError):
            palette.run(Path("unused"), ["night", "night"])

    def test_photo_exposure_offsets_are_validated_before_decode(self):
        for offsets in ((0,), (0,0,np.nan,1), (0,0,False,1), (0,0,0,16)):
            with self.assertRaises(ValueError):
                palette.shoulder.photo(Path("unused"),"flower",{},None,
                    names=("baseline","candidate","under","over"),recipes=("identity",)*4,
                    columns=2,film_offsets=offsets)


if __name__ == "__main__":
    unittest.main()
