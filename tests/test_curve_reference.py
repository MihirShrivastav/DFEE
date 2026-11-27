import copy
import unittest

import numpy as np

from tools.install_mapping_reference import load_dependencies
from tools.curve_reference import CURVE_REVISION, SLOPES, candidate_knots, reference_curve, sampling_diagnostic, verify_controls


class CurveReferenceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        load_dependencies()

    def test_middle_and_pivot_are_not_brightness_controls(self):
        for name,slope in SLOPES.items():
            x = np.linspace(-1,1,33)
            y,d = reference_curve(candidate_knots(name),x)
            np.testing.assert_allclose(y,.1+slope*x,atol=1e-14)
            np.testing.assert_allclose(d,slope,atol=1e-14)

    def test_monotonicity_and_explicit_tails(self):
        for name in SLOPES:
            x = np.linspace(-16,16,1025)
            y,d = reference_curve(candidate_knots(name),x)
            self.assertTrue(np.all(np.diff(y) > 0))
            self.assertTrue(np.all(d > 0))
            np.testing.assert_array_equal(y[[0,-1]],[-16,16])
            np.testing.assert_array_equal(d[[0,-1]],[1,1])

    def test_off_is_exact_identity(self):
        x = np.linspace(-16,16,257)
        y,d = reference_curve(candidate_knots("off"),x)
        np.testing.assert_array_equal(y,x)
        np.testing.assert_array_equal(d,np.ones_like(x))

    def test_revised_toe_has_shared_open_shadow_anchors(self):
        for name in SLOPES:
            y,_ = reference_curve(candidate_knots(name),[-8,-5])
            np.testing.assert_array_equal(y,[-7.75,-4.65])

    def test_missing_native_controls_cannot_pass(self):
        with self.assertRaises(ValueError):
            verify_controls({})
        with self.assertRaises(KeyError):
            candidate_knots("unknown")

    def test_sampling_separates_nonlinearity_and_preserves_linear_average(self):
        image = np.zeros((4,1024,3),np.float32)
        image[:,::2] = 1
        report,_ = sampling_diagnostic(image,image**2,lambda x:x**2)
        self.assertGreater(report["encoded_RGB_mae"],.1)
        np.testing.assert_allclose(report["mean_material_RGB_before"],
                                   report["mean_material_RGB_after"],atol=1e-7)
        linear,_ = sampling_diagnostic(image,image,lambda x:x)
        self.assertEqual(linear["encoded_RGB_max"],0)

    def test_diagnostic_mutations_cannot_pass(self):
        controls = {}
        x = np.linspace(-16,16,257)
        for name in ("identity","portra800-authored-v3",*("curve01-"+s for s in ("off",*SLOPES))):
            knots = candidate_knots(name.removeprefix("curve01-")) if name.startswith("curve01-") else []
            y,d = reference_curve(knots,x)
            hi,_ = reference_curve(knots,x+1e-5)
            lo,_ = reference_curve(knots,x-1e-5)
            joins = []
            for k in knots:
                _,slopes = reference_curve(knots,np.array([k[0]-1e-7,k[0],k[0]+1e-7]))
                joins.append(dict(input_ev=k[0],value=k[1],left_derivative=slopes[0],
                                  derivative=slopes[1],right_derivative=slopes[2]))
            controls[name] = dict(profile=dict(id=f"authored:{name}.v{CURVE_REVISION}",
                tone_ev_curve=knots,zones_shadow_mid_highlight=[]),
                samples=[dict(input_ev=e,output_ev=v,derivative=s,finite_difference=n)
                         for e,v,s,n in zip(x,y,d,(hi-lo)/2e-5)],
                joins=joins,tail_policy="unit_slope_linear_extrapolation")
        verify_controls(controls)
        for fault in ("grid","slope","join","palette","revision"):
            changed = copy.deepcopy(controls)
            c = changed["curve01-standard"]
            if fault == "grid": c["samples"].pop()
            if fault == "slope": c["samples"][128]["derivative"] += .1
            if fault == "join": c["joins"][0]["left_derivative"] += .1
            if fault == "palette": c["profile"]["zones_shadow_mid_highlight"] = ["changed"]
            if fault == "revision": c["profile"]["id"] = "old"
            with self.subTest(fault=fault), self.assertRaises(ValueError):
                verify_controls(changed)


if __name__ == "__main__":
    unittest.main()
