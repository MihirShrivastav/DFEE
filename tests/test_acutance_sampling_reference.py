import unittest

import numpy as np

from tools import acutance_sampling_reference as sampling
from tools.readout_acutance_reference import Controls


class AcutanceSamplingTests(unittest.TestCase):
    def test_irregular_tiles_cover_edges_and_off_stays_exact(self):
        source = np.random.default_rng(64).random((13,17,3),dtype=np.float32)
        output,regions = sampling.tiled(source,Controls(method="off"),core=10)
        np.testing.assert_array_equal(output,source)
        self.assertEqual(len(regions),4)
        self.assertEqual(regions[-1]["source_core_xyxy"],[10,10,17,13])
        self.assertEqual(regions[0]["source_halo_xyxy"][:2],[0,0])

    def test_invalid_core_rejected_before_filter(self):
        for value in (0,-1,True,1.5):
            with self.assertRaises(ValueError):
                sampling.tiled(np.zeros((2,2,3),np.float32),Controls(),core=value)

    def test_difference_separates_maximum_and_rms(self):
        a = np.zeros((2,2,3),np.float32)
        b = a.copy()
        b[0,0,0] = .5
        metrics = sampling.difference(a,b)
        self.assertEqual(metrics["maximum_linear_channel_delta"],.5)
        self.assertAlmostEqual(metrics["rms_linear_channel_delta"],.5/np.sqrt(12))


if __name__=="__main__":
    unittest.main()
