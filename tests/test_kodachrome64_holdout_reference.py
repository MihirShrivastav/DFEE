import copy
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import numpy as np

from tools import kodachrome64_holdout_reference as holdout


class HoldoutReferenceTests(unittest.TestCase):
    def test_controls_are_frozen_recipes(self):
        self.assertEqual(holdout.RECIPES, {"no-film":"identity",
            "baseline":"kodachrome64-body-mild01","candidate":"kodachrome64-character02"})

    def test_nonfinite_or_out_of_range_ev_rejected_before_access(self):
        for ev in (float("nan"),float("inf"),True,17,-17):
            with self.assertRaises(ValueError):
                holdout.validate_sources([Path("missing.arw")],ev)

    def test_invalid_or_duplicate_sources_rejected(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            raw = root/"test.arw"
            raw.touch()
            duplicate = root/"test.nef"
            duplicate.touch()
            text = root/"test.txt"
            text.touch()
            for paths in ([],[raw,raw],[raw,duplicate],[text],[root]):
                with self.assertRaises(ValueError):
                    holdout.validate_sources(paths,2.)
            self.assertEqual(holdout.validate_sources([raw],2.),[raw.resolve()])

    def test_existing_output_rejected_without_decoding(self):
        with tempfile.TemporaryDirectory(dir=holdout.REPO/"test-outputs") as tmp:
            root = Path(tmp)
            raw = root/"test.arw"
            raw.touch()
            with patch.object(holdout.raw,"run_case") as decode:
                with self.assertRaises(ValueError):
                    holdout.run(root,[raw])
                decode.assert_not_called()

    def test_entry_rejects_changed_profile_recipe_and_exposure(self):
        profile = {"id":"authored:test.v1","enabled":True}
        entry = {"variant":"candidate","recipe":holdout.RECIPES["candidate"],
            "film_ev":2.,"profile":profile,"sample_traces":[
                {"proxy_xy":[0,0],"output":[0.,0.,0.],"exposed":[0.,0.,0.]}
                for _ in range(9)]}
        pixels = np.zeros((1,1,3),np.float32)
        with patch.object(holdout.shoulder,"verify_character"), patch.object(
                holdout.shoulder.audit,"validate_trace"):
            holdout.verify_entry(entry,pixels,{}, {"candidate":profile},2.)
            for field,value in (("recipe","identity"),("film_ev",1.),
                    ("profile",{"id":"changed","enabled":True}),
                    ("sample_traces",[]),("variant","unknown")):
                altered = copy.deepcopy(entry)
                altered[field] = value
                with self.assertRaises(ValueError):
                    holdout.verify_entry(altered,pixels,{}, {"candidate":profile},2.)

    def test_identity_and_pixel_equality_are_enforced(self):
        entry = {"variant":"no-film","recipe":"identity","film_ev":2.,
            "profile":{"id":"authored:control-identity.v1"},"sample_traces":[
                {"proxy_xy":[0,0],"output":[0.,0.,0.],"exposed":[0.,0.,0.]}
                for _ in range(9)]}
        pixels = np.zeros((1,1,3),np.float32)
        with patch.object(holdout.shoulder,"verify_character"), patch.object(
                holdout.shoulder.audit,"validate_trace"):
            holdout.verify_entry(entry,pixels,{}, {},2.)
            wrong_identity = copy.deepcopy(entry)
            wrong_identity["sample_traces"][0]["exposed"] = [1.,0.,0.]
            wrong_pixels = copy.deepcopy(entry)
            wrong_pixels["sample_traces"][0]["output"] = [1.,0.,0.]
            for altered in (wrong_identity,wrong_pixels):
                with self.assertRaises(ValueError):
                    holdout.verify_entry(altered,pixels,{}, {},2.)


if __name__ == "__main__":
    unittest.main()
