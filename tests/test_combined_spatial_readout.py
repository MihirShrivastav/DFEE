import copy
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import numpy as np

from tools import combined_spatial_readout as combined
from tools import readout_grain_reference as grain
from tools import scene_spatial_reference as spatial


class CombinedReadoutTests(unittest.TestCase):
    def setUp(self):
        self.scene = {"pixels":{"width":160,"height":96},"source_identity":"sha256:"+"d"*64}
        self.crop = [4,8,32,32]
        self.images = {name:{"off":np.full(shape,.4,np.float32),"both":np.full(shape,.41,np.float32)}
            for name,shape in (("overview",(48,80,3)),("crop0",(32,32,3)))}

    def test_geometry_rejects_resized_crop_and_inconsistent_arms(self):
        combined.validate_readouts(self.images,self.scene,self.crop)
        bad = copy.deepcopy(self.images)
        bad["crop0"]["off"] = bad["crop0"]["both"] = np.zeros((16,16,3),np.float32)
        with self.assertRaises(ValueError):
            combined.validate_readouts(bad,self.scene,self.crop)
        bad = copy.deepcopy(self.images)
        del bad["overview"]["both"]
        with self.assertRaises(ValueError):
            combined.validate_readouts(bad,self.scene,self.crop)
        for crop in ([-1,8,32,32],[150,8,32,32],[4,8,32.,32]):
            with self.assertRaises(ValueError):
                combined.validate_readouts(self.images,self.scene,crop)
        bad = copy.deepcopy(self.images)
        bad["overview"]["off"] = bad["overview"]["both"] = np.zeros((48,48,3),np.float32)
        with self.assertRaises(ValueError):
            combined.validate_readouts(bad,self.scene,self.crop)

    def test_invalid_display_or_identity_rejected_before_worker(self):
        for value in (float("nan"),1.01,-.01):
            bad = copy.deepcopy(self.images)
            bad["overview"]["both"][0,0,0] = value
            with self.assertRaises(ValueError):
                combined.validate_readouts(bad,self.scene,self.crop)
        with self.assertRaises(ValueError):
            combined.validate_readouts(self.images,{**self.scene,"source_identity":"photo.nef"},self.crop)

    def test_native_identity_controls_zero_and_repeatability(self):
        before = copy.deepcopy(self.images)
        config = grain.settings()
        with tempfile.TemporaryDirectory() as tmp:
            roots = [Path(tmp)/name for name in ("a","b")]
            for root in roots:
                root.mkdir()
            a,b = [combined.render(root,self.images,self.scene,self.crop,config) for root in roots]
            self.assertEqual(a["outputs"],b["outputs"])
            self.assertEqual(a["native_request"]["source_id"],grain.source_id(self.scene["source_identity"]))
            self.assertEqual(a["native_request"]["seed"],config["seed"])
            self.assertEqual(len(a["outputs"]),8)
            self.assertTrue(all(not list(root.rglob("*.pfm")) for root in roots))
            for name in self.images:
                self.assertEqual((roots[0]/(name+"-combined.png")).read_bytes(),
                    (roots[1]/(name+"-combined.png")).read_bytes())
                for arm in self.images[name]:
                    np.testing.assert_array_equal(self.images[name][arm],before[name][arm])
            request = a["native_request"]
            for job in request["jobs"]:
                self.assertEqual(job["origin_xy"],[0,0] if job["id"].startswith("overview") else self.crop[:2])
                for key,value in config["controls"].items():
                    self.assertEqual(job[key],0 if key == "strength" and job["id"].endswith("disabled") else value)

    def test_invalid_combined_controls_fail_before_decode(self):
        with patch.object(spatial.raw,"run_case") as producer:
            for args in ((0,160,False,True),(448,999,False,True),(448,160,False,"yes")):
                with self.assertRaises(ValueError):
                    spatial.run(Path("unused"),["night"],*args)
            producer.assert_not_called()


if __name__ == "__main__":
    unittest.main()
