import subprocess
import unittest
from unittest.mock import patch

import numpy as np

from tools import float_raw_reference as reference


class FloatRawContractTests(unittest.TestCase):
    def test_exact_phases_and_no_xtrans_fallback(self):
        for name, tile in reference.demosaic.PHASES.items():
            self.assertEqual(reference.phase_from_header({"cfa_tile_rgb":tile}),name)
            np.testing.assert_array_equal(reference.tile_channels((37,39),name)[:2,:2],tile)
        with self.assertRaises(reference.UnsupportedCase):
            reference.phase_from_header({"cfa_tile_rgb":[[1]*6]*6})

    def test_upstream_mask_bounds_without_geometry_changes(self):
        for shape in ((5504,8256),(4000,6000),(96,96)):
            trace = reference.mask_geometry(shape)
            self.assertLess(trace["last_lookup_index"],trace["plane_capacity"])
        for shape in ((3264,4894),(3841,6000)):
            with self.assertRaises(reference.UnsupportedCase):
                reference.mask_geometry(shape)

    def test_all_flip_bits_match_independent_libraw_index_expectation(self):
        source = np.arange(4*6*3).reshape(4,6,3)
        for flip in range(8):
            actual = reference.orient(source,flip)
            for y in range(actual.shape[0]):
                for x in range(actual.shape[1]):
                    row,col = (x,y) if flip&4 else (y,x)
                    if flip&2:
                        row = source.shape[0]-1-row
                    if flip&1:
                        col = source.shape[1]-1-col
                    np.testing.assert_array_equal(actual[y,x],source[row,col])

    def test_review_regions_are_native_scale_and_in_bounds(self):
        rgb = np.zeros((420,610,3),np.float32)
        rgb[0,0] = 4
        for flip in range(8):
            displayed = reference.orient(rgb,flip)
            for x,y,w,h in reference.review_regions(rgb,flip):
                self.assertEqual((w,h),(384,384))
                self.assertGreaterEqual(min(x,y),0)
                self.assertLessEqual(x+w,displayed.shape[1])
                self.assertLessEqual(y+h,displayed.shape[0])

    def test_repair_rejects_modification_of_valid_cfa(self):
        field = np.full((96,96),.5,np.float32)
        bad = field.copy()
        bad[20,20] = .8
        result = subprocess.CompletedProcess([],0,bad.tobytes(),b"trace")
        with patch.object(reference.subprocess,"run",return_value=result):
            with self.assertRaisesRegex(ValueError,"below-ceiling"):
                reference.repair(field,np.ones(3,np.float32),"RGGB")


@unittest.skipUnless(reference.opposed.EXE.exists(),"Build isolated opposed worker")
class FloatRawNativeTests(unittest.TestCase):
    def test_partial_bottom_geometry_and_all_bayer_phases(self):
        # Width is divisible by three; incomplete bottom bins fit in the
        # upstream zero-initialized plane, without altering source dimensions.
        field = np.full((100,96),.5,np.float32)
        for phase in reference.demosaic.PHASES:
            result, trace = reference.repair(field,np.ones(3,np.float32),phase)
            np.testing.assert_array_equal(field,result)
            self.assertEqual(trace["changed_sites"],0)

    def test_full_width_rcd_preserves_uniform_observations(self):
        field = np.full((36,2050),2,np.float32)
        rgb, _ = reference.demosaic.run_kernel(field,full_frame=True)
        np.testing.assert_allclose(rgb,2,atol=2e-5)


if __name__ == "__main__":
    unittest.main()
