import copy
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import numpy as np
from tools import readout_grain_reference as grain


class ReadoutGrainTests(unittest.TestCase):
    def test_transfer_pair_is_explicit_and_does_not_clip(self):
        ramp = np.linspace(0,1,1001,dtype=np.float32).reshape(-1,1,1).repeat(3,axis=2)
        before = ramp.copy()
        np.testing.assert_allclose(grain.encode_srgb(grain.decode_srgb(ramp)),ramp,atol=2e-7,rtol=0)
        np.testing.assert_array_equal(ramp,before)
        for function in (grain.decode_srgb,grain.encode_srgb):
            for bad in (-.001,1.001,float("nan"),float("inf")):
                image = np.full((2,2,3),bad,np.float32)
                with self.assertRaises(ValueError):
                    function(image)

    def test_explicit_source_identity_has_no_view_or_pixel_seed(self):
        identity = "sha256:"+"1234567890abcdef"*4
        self.assertEqual(grain.source_id(identity),0x1234567890abcdef)
        self.assertEqual(grain.source_id("sha256:"+"0"*64),1)
        for bad in ("file.nef", "sha256:"+"z"*64, "sha256:1", None):
            with self.assertRaises(ValueError):
                grain.source_id(bad)

    def test_post_view_roundoff_is_bounded_without_mutating_baseline(self):
        image = np.full((2,2,3),1.0000066757,np.float32)
        original = image.copy()
        bounded,report = grain.display_boundary(image)
        self.assertEqual(report["projected_channels"],12)
        self.assertLess(report["max_delta"],2e-5)
        np.testing.assert_array_equal(bounded,np.ones_like(image))
        np.testing.assert_array_equal(image,original)
        with self.assertRaises(ValueError):
            grain.display_boundary(np.full((2,2,3),1.001,np.float32))

    def test_controls_are_bounded_and_no_old_color_settings_are_imported(self):
        config = grain.settings()
        self.assertEqual(config["domain"],"bounded_linear_sRGB_D65_after_ACES")
        self.assertNotIn("tone",config["controls"])
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/"controls.json"
            for key,bad in (("strength",float("nan")),("roughness",2),("size",True),("target_pgi",0)):
                changed = copy.deepcopy(config)
                changed["controls"][key] = bad
                path.write_text(json.dumps(changed))
                with self.assertRaises(ValueError):
                    grain.settings(path)

    def test_ablation_does_not_change_shape_for_strength_only_control(self):
        controls = grain.settings()["controls"]
        original = dict(controls)
        for arm,strength in (("off",0),("normal",.34),("strong",2)):
            expected = {**controls,"strength":strength}
            self.assertEqual(grain.controls_for(controls,arm),expected)
        self.assertEqual(grain.controls_for(controls,"maximum")["roughness"],1)
        self.assertEqual(controls,original)
        with self.assertRaises(ValueError):
            grain.controls_for(controls,"unknown")

    def test_invalid_cases_fail_before_raw_decode(self):
        with patch.object(grain.raw,"run_case") as producer:
            for cases in ([],["flower","flower"],["unknown"]):
                with self.assertRaises(ValueError):
                    grain.run(Path("unused"),cases)
            producer.assert_not_called()


if __name__ == "__main__":
    unittest.main()
