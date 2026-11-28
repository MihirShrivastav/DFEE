import copy
from pathlib import Path
import unittest
from unittest.mock import patch

from tools import stock_pair_reference as pairs


class StockPairTests(unittest.TestCase):
    def records(self):
        profiles = {key:{"id":key} for key in pairs.RECIPES}
        records = {key:{"recipe":recipe,"film_ev":1.,"profile":profiles[key],
            "sample_traces":[{"input":[.1,.2,.3],"exposed":[.2,.4,.6],"proxy_xy":[i,0]}
                for i in range(9)]} for key,recipe in pairs.RECIPES.items()}
        return records,profiles

    def test_equal_input_and_exposure_with_independent_profiles(self):
        records,profiles = self.records()
        pairs.validate_records(records,profiles,1.)

    def test_mismatched_placement_profile_or_sample_rejected(self):
        records,profiles = self.records()
        for field,value in (("film_ev",2.),("recipe","identity"),("profile",{"id":"wrong"})):
            changed = copy.deepcopy(records)
            changed["k64"][field] = value
            with self.assertRaises(ValueError):
                pairs.validate_records(changed,profiles,1.)
        changed = copy.deepcopy(records)
        changed["k64"]["sample_traces"][0]["input"][0] += .01
        with self.assertRaises(ValueError):
            pairs.validate_records(changed,profiles,1.)

    def test_missing_arm_or_trace_rejected(self):
        records,profiles = self.records()
        with self.assertRaises(ValueError):
            pairs.validate_records({"portra":records["portra"]},profiles,1.)
        records["k64"]["sample_traces"].pop()
        with self.assertRaises(ValueError):
            pairs.validate_records(records,profiles,1.)

    def test_invalid_cases_fail_before_decode(self):
        with patch.object(pairs.color.tone.raw,"run_case") as decode:
            for cases in ([],["portrait","portrait"],["unknown"]):
                with self.assertRaises(ValueError):
                    pairs.run(Path("unused"),cases)
            decode.assert_not_called()


if __name__=="__main__":
    unittest.main()
