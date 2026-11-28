import json
import subprocess
import unittest
from dataclasses import asdict, replace

import numpy as np

from tools import readout_acutance_reference as detail


class ReadoutAcutanceTests(unittest.TestCase):
    def test_defaults_match_the_qualified_authored_study(self):
        from tools.kodachrome64_acutance_reference import controls
        configs,_ = controls()
        self.assertEqual(configs[2],detail.Controls())

    def test_controls_reject_invalid_and_nonfinite_values(self):
        for key,value in (("method","clarity"),("radius",True),("radius",0),("radius",9),
                          ("amount",float("nan")),("amount",True),("amount",.61),
                          ("regularization",0),("threshold",float("inf")),("shadow_floor_y",-.1)):
            with self.subTest(key=key,value=value), self.assertRaises(ValueError):
                replace(detail.Controls(),**{key:value}).validate()

    def test_input_boundary_rejects_scene_coordinates_and_malformed_arrays(self):
        for image in (np.zeros((2,2,3),np.float64),np.zeros((2,2),np.float32),
                      np.zeros((0,2,3),np.float32),np.zeros((2,2,4),np.float32),
                      *[np.full((2,2,3),v,np.float32) for v in (-.01,1.01,np.nan,np.inf)]):
            with self.assertRaises(ValueError):
                detail.bounded_linear(image)

    def test_off_and_zero_amount_are_exact_without_filter_availability(self):
        source = np.random.default_rng(64).random((8,9,3),dtype=np.float32)
        for config in (detail.Controls(method="off"),detail.Controls(amount=0)):
            result,report = detail.apply_linear(source,config)
            np.testing.assert_array_equal(result,source)
            self.assertIsNot(result,source)
            self.assertTrue(report["identity"])

    def test_worker_is_pinned_and_constants_black_and_white_stay_exact(self):
        source = np.repeat(np.tile(np.array([0,.18,1],np.float32),(12,1))[:,:,None],3,axis=2)
        # Separate constant images: transitions would legitimately produce detail.
        for value in (0,.18,1):
            source.fill(value)
            images,report = detail.evaluate(source,[detail.Controls(method=name) for name in ("off","gaussian","guided")])
            for image in images:
                np.testing.assert_array_equal(image,source)
            self.assertTrue(report["runtime"]["guided_filter"])
            self.assertEqual(report["runtime"]["opencv"],"4.13.0")

    def test_encoded_off_preserves_view_roundoff_and_generator_controls(self):
        source = np.full((8,8,3),1.0000067,np.float32)
        before = source.copy()
        images,report = detail.apply_readout(source,(detail.Controls(method=name) for name in ("off","guided")))
        np.testing.assert_array_equal(images[0],source)
        np.testing.assert_array_equal(source,before)
        self.assertLessEqual(float(images[1].max()),1.000001)
        self.assertGreater(report["display_boundary"]["projected_channels"],0)

    def test_chromaticity_black_bounds_and_source_immutability(self):
        rng = np.random.default_rng(641)
        source = rng.random((40,41,1),dtype=np.float32)*np.array([1,.5,.03],np.float32)
        source[0,0] = 0
        before = source.copy()
        images,_ = detail.evaluate(source,[detail.Controls(method=n) for n in ("gaussian","guided")])
        for image in images:
            np.testing.assert_array_equal(image[0,0],[0,0,0])
            np.testing.assert_allclose(image[:,:,1:],image[:,:,:1]*np.array([.5,.03]),atol=6e-8,rtol=2e-7)
            self.assertTrue(np.isfinite(image).all())
            self.assertGreaterEqual(image.min(),0)
            self.assertLessEqual(image.max(),1)
        np.testing.assert_array_equal(source,before)

    def test_worker_rejects_bad_protocol_or_payload(self):
        header = {"protocol":detail.PROTOCOL,"shape":[1,1,3],"controls":[asdict(detail.Controls())]}
        payload = np.zeros((1,1,3),dtype="<f4").tobytes()
        for request,data in (({**header,"protocol":"old"},payload),
                             ({**header,"shape":[True,1,3]},payload),
                             (header,payload[:-1]),(header,payload+b"x")):
            result = subprocess.run([str(detail.dependency.PYTHON),"-I",str(detail.REPO/"tools/readout_acutance_reference.py"),"--worker"],
                input=json.dumps(request).encode()+b"\n"+data,capture_output=True,env=detail.dependency.environment())
            self.assertNotEqual(result.returncode,0)
            self.assertEqual(result.stdout,b"")

    def test_comparison_arm_count_is_bounded(self):
        for configs in ([],[detail.Controls()]*5):
            with self.assertRaises(ValueError):
                detail.evaluate(np.zeros((2,2,3),np.float32),configs)


if __name__ == "__main__":
    unittest.main()
