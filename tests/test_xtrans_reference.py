import json
import subprocess
import unittest
from unittest.mock import patch

import numpy as np

from tools import xtrans_reference as reference
from tools import float_raw_reference as integrated


class XTransContractTests(unittest.TestCase):
    def test_nominal_and_observed_plateau_are_separate_explicit_policies(self):
        field=np.full((96,96),np.float32(3839/3840))
        header={"normalization_denominator":3840,"corrected_channel_maxima":[3839]*3}
        nominal,_=integrated.clipping_policy(header,field,"RGGB","nominal")
        observed,evidence=integrated.clipping_policy(header,field,"RGGB","observed-common-ceiling")
        self.assertEqual(nominal,1)
        self.assertEqual(observed,float(np.float32(3839/3840)))
        self.assertFalse(evidence["is_verified_sensor_saturation"])
        with self.assertRaises(integrated.UnsupportedCase):
            integrated.clipping_policy(dict(header,corrected_channel_maxima=[3839,3838,3839]),field,"RGGB","observed-common-ceiling")
        with self.assertRaises(integrated.UnsupportedCase):
            integrated.clipping_policy(header,np.zeros_like(field),"RGGB","observed-common-ceiling")

    def test_exact_tile_phases_and_invalid_layouts(self):
        for y in range(6):
            for x in range(6):
                tile=np.roll(reference.TILE,(y,x),(0,1))
                self.assertEqual(len(reference.encode_tile(tile)),38)
                np.testing.assert_array_equal(reference.channels((8,9),tile)[:6,:6],tile)
        for tile in (np.zeros((6,6),int),np.full((6,6),3),np.ones((2,2),int),reference.TILE.astype(float)):
            with self.assertRaises(ValueError):
                reference.encode_tile(tile)

    def test_invalid_fields_do_not_start_worker(self):
        with patch.object(reference.subprocess,"run") as runner:
            for field in (np.zeros((35,36)),np.full((36,36),-1),np.full((36,36),np.nan),np.full((36,36),65)):
                with self.assertRaises(ValueError):
                    reference.run_kernel(field,reference.TILE)
            runner.assert_not_called()

    @unittest.skipUnless((reference.opposed.VENDOR/"pinned_xtrans.inc").exists(),"Prepare pinned sources")
    def test_generated_provenance_is_pinned_and_bounds_only(self):
        trace=reference.provenance()
        self.assertFalse(trace["shipping_dependency"])
        old=(reference.opposed.VENDOR/"pinned_opposed.inc").read_text()
        new=(reference.opposed.VENDOR/"pinned_opposed_bounds.inc").read_text()
        self.assertIn("CLAMP(row / 3, 0, height - 1)",new)
        self.assertIn("const size_t height",new)
        start,end="static inline size_t _raw_to_cmap","static inline char _mask_dilated"
        restored=new.replace(reference.opposed.function_slice(new,start,end),reference.opposed.function_slice(old,start,end))
        restored=restored.replace("_raw_to_cmap(mwidth, mheight, row, col)","_raw_to_cmap(mwidth, row, col)")
        self.assertEqual(restored,old)


@unittest.skipUnless(reference.EXE.is_file(),"Build X-Trans worker")
class XTransNativeTests(unittest.TestCase):
    def test_observed_plateau_can_misclassify_authored_valid_color(self):
        # A repeated code near nominal white is evidence of a plateau, not proof
        # of clipping. This authored exposure is explicitly valid below one.
        field=np.full((96,96),np.float32(3839/3840))
        gains=np.array([1,.54,.92],np.float32)
        balanced=field*gains[integrated.tile_channels(field.shape,"RGGB")]
        nominal,_=integrated.repair(balanced,gains,"RGGB",bounded=True)
        observed,_=integrated.repair(balanced,gains,"RGGB",bounded=True,threshold=float(field[0,0]))
        np.testing.assert_array_equal(nominal,balanced)
        self.assertGreater(float(np.abs(observed-balanced).max()),.1)

    def test_bounds_backport_exact_legacy_parity_and_partial_geometry(self):
        rng=np.random.default_rng(1729)
        field=rng.uniform(.1,1.3,(192,192)).astype(np.float32)
        gains=np.ones(3,np.float32)
        legacy,_=integrated.repair(field,gains,"RGGB")
        bounded,_=integrated.repair(field,gains,"RGGB",bounded=True)
        np.testing.assert_array_equal(legacy,bounded)
        shape=(101,103)
        for y,x in ((0,0),(1,2),(5,5)):
            tile=np.roll(reference.TILE,(y,x),(0,1))
            phase=reference.encode_tile(tile)
            colors=reference.channels(shape,tile)
            field=np.array([.6,.35,.2],np.float32)[colors]
            field[30:70,30:70]=1.0
            field[-2:,:]=1.0
            field[:,-2:]=1.0
            repaired,trace=integrated.repair(field,gains,phase,bounded=True)
            np.testing.assert_array_equal(repaired[field<1],field[field<1])
            self.assertTrue(np.isfinite(repaired).all())
            self.assertEqual(trace["below_ceiling_changed_sites"],0)

    def test_all_36_phases_black_headroom_and_observed_sites(self):
        truth=np.array([2,4,16],np.float32)
        for y in range(6):
            for x in range(6):
                tile=np.roll(reference.TILE,(y,x),(0,1))
                channels=reference.channels((99,101),tile)
                cfa=truth[channels]
                rgb,trace=reference.run_kernel(cfa,tile)
                # The unchanged upstream border fallback substitutes the current
                # channel where a corner has no neighbor of the requested color.
                np.testing.assert_allclose(rgb[1:-1,1:-1],np.broadcast_to(truth,rgb.shape)[1:-1,1:-1],atol=3e-5)
                difference=np.abs(rgb-truth).max(axis=2)
                allowed=np.zeros(difference.shape,bool)
                allowed[0,0]=allowed[0,-1]=allowed[-1,0]=allowed[-1,-1]=True
                self.assertEqual(np.count_nonzero((difference>3e-5)&~allowed),0)
                self.assertLessEqual(float(difference.max()),14)
                observed=np.take_along_axis(rgb,channels[...,None],axis=2)[...,0]
                np.testing.assert_allclose(observed,cfa,atol=3e-6)
                self.assertEqual(trace["scratch_allocations"],2)
        rgb,_=reference.run_kernel(np.zeros((36,37),np.float32),reference.TILE)
        self.assertEqual(np.count_nonzero(rgb),0)

    def test_multitile_ramp_poison_determinism_and_exposure_scaling(self):
        h,w=253,269
        y,x=np.indices((h,w),dtype=np.float32)
        truth=np.stack([.2+x*.002,.3+y*.002,.4+(x+y)*.001],axis=2)
        channels=reference.channels((h,w),reference.TILE)
        field=np.take_along_axis(truth,channels[...,None],axis=2)[...,0]
        original=field.copy()
        a,_=reference.run_kernel(field,reference.TILE,poison=True)
        b,_=reference.run_kernel(field,reference.TILE,poison=False)
        c,_=reference.run_kernel(field*2,reference.TILE)
        np.testing.assert_array_equal(a,b)
        np.testing.assert_array_equal(field,original)
        np.testing.assert_allclose(a,c*.5,atol=3e-6)
        np.testing.assert_allclose(a[18:-18,18:-18],truth[18:-18,18:-18],atol=.006)

    def test_each_scratch_allocation_failure_and_bad_native_tile(self):
        for failure in (1,2):
            with self.assertRaises(subprocess.CalledProcessError):
                reference.run_kernel(np.zeros((99,101),np.float32),reference.TILE,fail_allocation=failure)
        result=subprocess.run([str(reference.EXE),reference.PROTOCOL,"36","36","XT"+"1"*36,"1","1","0"],
                              input=b"",capture_output=True)
        self.assertNotEqual(result.returncode,0)


if __name__=="__main__":
    unittest.main()
