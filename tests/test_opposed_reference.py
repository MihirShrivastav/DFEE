import subprocess
import unittest
from unittest.mock import patch

import numpy as np

from tools import opposed_reference as opposed


class OpposedContractTests(unittest.TestCase):
    def test_exact_source_span_extraction(self):
        self.assertEqual(opposed.function_slice("header START body END tail", "START", "END"), "START body ")
        for source in ("START twice START END", "START missing", "END START"):
            with self.assertRaises(ValueError):
                opposed.function_slice(source,"START","END")

    def test_cfa_alignment(self):
        expected = np.array([[0,1,0,1],[1,2,1,2],[0,1,0,1],[1,2,1,2]])
        np.testing.assert_array_equal(opposed.cfa_colors((4,4)),expected)

    def test_invalid_inputs_rejected_without_launch(self):
        field = np.zeros((36,36),np.float32)
        colors = opposed.cfa_colors(field.shape)
        with patch.object(opposed.subprocess,"run") as runner:
            for gains in ([0,1,1],[.5,.5,.5],[float("nan"),1,1],[.00001,1,1]):
                with self.assertRaises(ValueError):
                    opposed.run_kernel(field,colors,gains,1)
            for threshold in (0,-1,3,float("nan"),float("inf")):
                with self.assertRaises(ValueError):
                    opposed.run_kernel(field,colors,[1,.5,.8],threshold)
            for invalid in (np.zeros((35,36)),np.full((36,36),-1),np.full((36,36),np.nan)):
                with self.assertRaises(ValueError):
                    opposed.run_kernel(invalid,opposed.cfa_colors(invalid.shape),[1,.5,.8],1)
            with self.assertRaises(ValueError):
                opposed.run_kernel(field,colors[::-1],[1,.5,.8],1)
            with self.assertRaises(ValueError):
                opposed.run_kernel(field,colors.astype(float),[1,.5,.8],1)
            runner.assert_not_called()

    def test_protocol_rejects_wrong_length_and_below_threshold_change(self):
        field = np.full((36,36),.1,np.float32)
        colors = opposed.cfa_colors(field.shape)
        for payload in (b"short",np.full((36,36),.2,np.float32).tobytes()):
            result = subprocess.CompletedProcess([],0,payload,b"")
            with patch.object(opposed.subprocess,"run",return_value=result):
                with self.assertRaises(ValueError):
                    opposed.run_kernel(field,colors,[1,1,1],1)


@unittest.skipUnless(opposed.EXE.is_file(),"Build the isolated pinned upstream executable first")
class OpposedNativeTests(unittest.TestCase):
    def test_signed_zero_is_bit_preserved(self):
        field = np.full((36,36),-0.,np.float32)
        result, _ = opposed.run_kernel(field,opposed.cfa_colors(field.shape),[1,.5,.8],1)
        np.testing.assert_array_equal(result.view(np.uint32),field.view(np.uint32))

    def test_nominal_threshold_preserves_valid_near_ceiling_sites(self):
        colors = opposed.cfa_colors((96,96))
        for white in ([.5,1,.6],[.85,1,.35]):
            gains = 1/np.asarray(white)
            gains /= gains.max()
            for rgb in ([.99,.05,.99],[.99,.99,.99],[.55,.35,.22],[0,0,0]):
                field = np.asarray(rgb,dtype=np.float32)[colors]
                source = field.copy()
                result, trace = opposed.run_kernel(field,colors,gains,1)
                np.testing.assert_allclose(result,source,atol=1e-7,rtol=0)
                np.testing.assert_array_equal(field,source)
                self.assertIn("source_unchanged=true",trace)

    def test_default_threshold_counterexample_and_partial_neutral(self):
        colors = opposed.cfa_colors((96,96))
        field = np.full(colors.shape,.99,np.float32)
        result, _ = opposed.run_kernel(field,colors,[1,.5,5/6],.987)
        self.assertGreater(float(np.max(result-field)),.8)
        truth = np.asarray([.75,1.5,.9])[colors]
        observed = np.minimum(truth,1)
        result, _ = opposed.run_kernel(observed,colors,[1,.5,5/6],1)
        np.testing.assert_allclose(result[12:-12,12:-12],truth[12:-12,12:-12],atol=1e-6)

    def test_native_invalid_controls_and_payloads(self):
        valid = [str(opposed.EXE),"36","36","1","1",".5",".8"]
        for payload in (b"", b"\0"*16, np.full((36,36),np.nan,np.float32).tobytes()):
            result = subprocess.run(valid,input=payload,capture_output=True)
            self.assertNotEqual(result.returncode,0)
        for index, value in ((1,"35"),(3,"nan"),(4,".5")):
            command = valid.copy()
            command[index] = value
            result = subprocess.run(command,input=np.zeros((36,36),np.float32).tobytes(),capture_output=True)
            self.assertNotEqual(result.returncode,0)

    def test_remote_clipped_light_changes_global_chroma_estimate(self):
        size = 192
        colors = opposed.cfa_colors((size,size))
        _, xx = np.indices(colors.shape)
        truth = (.1+2.7*xx/(size-1))[...,None]*np.array([.5,1,.6])
        truth[size//2:] *= [1,.6,.35]
        known = np.take_along_axis(truth,colors[...,None],axis=2)[...,0]
        observed = (np.rint(np.minimum(known,1)*4095)/4095).astype(np.float32)
        estimate, _ = opposed.run_kernel(observed,colors,[1,.5,5/6],1)
        observed[size//2:] = 0
        isolated, _ = opposed.run_kernel(observed,colors,[1,.5,5/6],1)
        region = np.s_[16:size//2-16,16:-16]
        self.assertGreater(float(np.max(np.abs(estimate[region]-isolated[region]))),.08)


if __name__ == "__main__":
    unittest.main()
