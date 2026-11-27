from pathlib import Path
import unittest
from unittest import mock

import numpy as np

from tools import camera_color_reference as runner


class CameraColorRunnerTests(unittest.TestCase):
    def test_corpus_uses_full_bayer_canon_not_unsupported_sraw(self):
        self.assertEqual(len(runner.CASES),7)
        self.assertIn("_MG_2862",runner.CASES["canon"][0])
        self.assertNotIn("0J5A9961",runner.CASES["canon"][0])
        self.assertEqual(runner.CASES["flower"],("9503186366.rw2",2.))

    def test_unknown_duplicate_and_empty_cases_rejected_before_output(self):
        with mock.patch.object(runner.research_storage,"validate_output") as output:
            for cases in ([],["unknown"],["flower","flower"]):
                with self.assertRaises(ValueError):
                    runner.evaluate(Path("not-created"),cases)
            output.assert_not_called()

    def test_synthetic_contract_control_demonstrates_bounded_hdr_loss(self):
        d50 = np.array([.3457/.3585,1.,(1-.3457-.3585)/.3585])
        context = {"profile":{"color1":np.diag(1/d50).tolist(),"has_color2":False},
            "calibration_weight_first":1.,"inferred_white_xy":[.3457,.3585],
            "camera_to_working_matrix":np.eye(3).tolist(),"selected_camera_neutral":[1,1,1]}
        values = np.array([[[-.1,.2,2.],[0,0,0],[.18,.18,.18]]])
        checks = runner.contract_checks(values,context,[None,None],1.)
        self.assertEqual(checks["inverse_matrix"]["exposure_scaling_max_abs_error"],0)
        self.assertLess(checks["inverse_matrix"]["round_trip_max_abs_error"],1e-14)
        self.assertTrue(checks["inverse_matrix"]["black_preserved"])
        self.assertGreater(checks["bounded_dcp"]["exposure_scaling_max_abs_error"],1)


if __name__ == "__main__":
    unittest.main()
