import copy
from pathlib import Path
import unittest
from unittest.mock import patch

import numpy as np

from tools import kodachrome64_response_reference as response


class ResponseReferenceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.values = response.color.swatches([(0,.08,45),(-3,.16,60),(2,.3,105),(0,.3,255)])
        cls.data = response.native_samples(cls.values)

    def test_v2_is_exact_unchanged_control(self):
        prior = response.palette.native_samples(self.values)
        self.assertEqual(self.data["profiles"]["baseline"],prior["profiles"]["candidate"])
        self.assertEqual(self.data["rows"]["baseline"],prior["rows"]["candidate"])

    def test_palette_and_gray_value_and_tangent_are_fixed(self):
        base = self.data["profiles"]["baseline"]
        for profile in self.data["profiles"].values():
            self.assertEqual(profile["zones_shadow_mid_highlight"],base["zones_shadow_mid_highlight"])
            for stage in (0,1):
                np.testing.assert_array_equal(response.color.tone.reference_curve(profile["tone_ev_curve"],[0.])[stage],
                    response.color.tone.reference_curve(base["tone_ev_curve"],[0.])[stage])
            mapped,derivative = response.color.tone.reference_curve(profile["tone_ev_curve"],np.linspace(-16,16,3201))
            self.assertTrue(np.all(np.diff(mapped)>0))
            self.assertTrue(np.all(derivative>0))

    def test_exact_knots_isolate_shadow_and_upper(self):
        base = dict(self.data["profiles"]["baseline"]["tone_ev_curve"])
        for name in ("shadow","upper","balanced"):
            actual = dict(self.data["profiles"][name]["tone_ev_curve"])
            changed = {x for x in base if base[x]!=actual[x]}
            expected = ({-5,-3,-2} if name=="shadow" else {2,3,5} if name=="upper"
                        else {-5,-3,-2,2,3,5})
            self.assertEqual(changed,expected)

    def test_independent_replay_and_local_independence(self):
        alone = response.native_samples(self.values[:1])
        for name in response.NAMES:
            self.assertEqual(alone["rows"][name][0],self.data["rows"][name][0])
            for stage,values in response.color.replay(self.data["rows"][name],self.data["profiles"][name]).items():
                np.testing.assert_allclose(values,[r[stage] for r in self.data["rows"][name]],rtol=5e-6,atol=1e-9)

    def test_black_negative_and_hdr_are_safe(self):
        data = response.native_samples([[0,0,0],[-1,-1,-1],[-.1,.2,4],[8,.3,.2]])
        for rows in data["rows"].values():
            self.assertEqual(rows[0]["output"],[0,0,0])
            self.assertEqual(rows[1]["output"],[-1,-1,-1])
            self.assertTrue(np.isfinite([r["output"] for r in rows]).all())

    def test_numerical_gate_with_authored_retained_control(self):
        audit = {"rows":[{"case":"authored","region":"overview","xy":[i,0],
            "input_ev":0.,"exposed":r["exposed"],"output":r["output"]}
            for i,r in enumerate(self.data["rows"]["baseline"])]}
        result = response.numerical(response.color.baseline.AcesView(),audit)
        self.assertTrue(result["passed"],[c for c in result["checks"] if not c["passed"]])
        # A finite-width display slope is not the exact scene tangent at gray.
        self.assertNotEqual(result["results"]["baseline"]["gray_display_quarter_stop_slope"],
                            result["results"]["balanced"]["gray_display_quarter_stop_slope"])
        for name in response.NAMES:
            self.assertFalse(result["results"][name]["original_neutral_targets_pass"])
        baseline_misses = {r["ev"] for r in result["results"]["baseline"]["original_neutral_targets"] if not r["passed"]}
        balanced_misses = {r["ev"] for r in result["results"]["balanced"]["original_neutral_targets"] if not r["passed"]}
        self.assertEqual(baseline_misses,{-1,2,3})
        self.assertEqual(balanced_misses,{-1,2,3,5})
        with self.assertRaises(ValueError):
            response.original_target_results({"grid":[]})

    def test_invalid_samples_rejected(self):
        for samples in ([],[[1,2]],[[1,2,np.nan]],[[1e30,0,0]]):
            with self.assertRaises(ValueError):
                response.native_samples(samples)

    def test_bad_custom_grid_and_exposures_rejected_before_decode(self):
        holdout = response.holdout
        original = copy.deepcopy(holdout.RECIPES)
        with patch.object(holdout.raw,"run_case") as decode:
            for recipes,profiles,evs,columns in (({}, {},2.,2),
                    ({"bad id":"identity"},{"bad id":{}},2.,1),
                    ({"x":"identity"},{"x":{}},{"x":np.nan},1),
                    ({"x":"identity"},{"x":{}},{"wrong":2.},1),
                    ({"x":"identity"},{"x":{}},2.,2)):
                with self.assertRaises(ValueError):
                    holdout.photograph(Path("missing.arw"),Path("unused"),profiles,None,evs,
                        recipes=recipes,columns=columns)
            decode.assert_not_called()
        self.assertEqual(original,holdout.RECIPES)


if __name__ == "__main__":
    unittest.main()
