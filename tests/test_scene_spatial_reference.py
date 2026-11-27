import json
import subprocess
import unittest

import cv2
import numpy as np
from tools.scene_spatial_reference import controls, reference, EXE


class SceneSpatialTests(unittest.TestCase):
    def setUp(self):
        self.image = np.zeros((256,256,3),np.float32)
        self.image[128,128] = [4,2,1]
        self.p = controls("both",(36,36))
        self.p.update(bloom_sigma_mm=.5,halation_sigma_mm=.5)

    def test_zero_signed_hdr_and_immutability(self):
        self.image[2,3] = [-.2,2,4]
        before = self.image.copy()
        self.assertTrue(np.array_equal(reference(self.image,controls("off")),self.image))
        self.assertTrue(np.array_equal(reference(self.image,self.p,1),reference(self.image*2,self.p)))
        np.testing.assert_array_equal(before,self.image)
        np.testing.assert_array_equal(reference(np.zeros_like(self.image),self.p),0)

    def test_independent_native_profile(self):
        result = json.loads(subprocess.run([str(EXE)],capture_output=True,text=True,check=True).stdout)
        p = {**self.p,"bloom_fraction":.1,"halation_gain":.04}
        expected = reference(self.image,p)[128,110:147,0]
        np.testing.assert_allclose(expected,result["impulse_red_row"],atol=2e-6,rtol=0)
        self.assertTrue(result["passed"])

    def test_localized_continuous_nonnegative_and_area(self):
        result = reference(self.image,self.p)
        self.assertGreaterEqual(result.min(),0)
        row = result[128,129:160,0]
        self.assertTrue(np.all(np.diff(row) <= 1e-14))
        self.image[128,129] = [4,2,1]
        self.assertGreater(reference(self.image,self.p).sum(),result.sum())

    def test_uniform_bloom_and_accounted_halation(self):
        flat = np.ones_like(self.image)
        p = {**self.p,"halation_gain":0}
        np.testing.assert_allclose(reference(flat,p)[64:192,64:192],1,atol=1e-12)
        color = np.array(self.p["return_color"])
        expected = 1+self.p["halation_gain"]*color/(color @ [.288,.7119,.0001])
        np.testing.assert_allclose(reference(flat,self.p)[128,128],expected,atol=1e-12)

    def test_equal_luminance_and_superposition(self):
        p = {**self.p,"bloom_fraction":0}
        red,green = np.zeros_like(self.image),np.zeros_like(self.image)
        red[128,128,0] = 1/.288
        green[128,128,1] = 1/.7119
        np.testing.assert_allclose(reference(red,p)-red,reference(green,p)-green,atol=1e-8)
        np.testing.assert_allclose(reference(red+green,p),reference(red,p)+reference(green,p),atol=1e-12)

    def test_area_integral_and_resolution_difference(self):
        import cv2
        # Compare returned fields, excluding unchanged direct impulse.
        p = {**self.p,"bloom_fraction":0}
        high = reference(self.image,p)-self.image
        reduced = cv2.resize(high,(128,128),interpolation=cv2.INTER_AREA)
        source = cv2.resize(self.image,(128,128),interpolation=cv2.INTER_AREA)
        low = reference(source,p)-source
        np.testing.assert_allclose(reduced.sum(axis=(0,1))*4,high.sum(axis=(0,1)),atol=1e-12)
        # A subpixel-shifted impulse is deliberately not equivalent after reduction.
        # Pin this observed discrepancy, not a false preview-parity acceptance gate.
        difference = float(np.abs(reduced-low).sum()/np.abs(reduced).sum())
        self.assertGreater(difference,.15)
        self.assertLess(difference,.17)

    def test_invalid_and_underresolved(self):
        for change in ({"halation_gain":float("nan")},{"bloom_fraction":-1},
                {"return_color":[0,0,0]},{"frame_mm":[0,24]},{"halation_sigma_mm":.001},
                {"frame_mm":[1e-6,1e-6]}):
            with self.assertRaises(ValueError):
                reference(self.image,{**self.p,**change})

    def test_negative_luminance_is_not_a_light_source(self):
        source = -np.ones_like(self.image)
        p = {**self.p,"bloom_fraction":0}
        np.testing.assert_array_equal(reference(source,p),source)

    def test_edge_no_ringing_or_detached_outline(self):
        edge = np.zeros_like(self.image)
        edge[:,128:] = 1
        p = {**self.p,"halation_gain":0}
        row = reference(edge,p)[128,80:176,0]
        self.assertGreaterEqual(row.min(),0)
        self.assertLessEqual(row.max(),1+1e-12)
        self.assertTrue(np.all(np.diff(row) >= -1e-12))


if __name__ == "__main__":
    unittest.main()
