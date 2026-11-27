import copy
from pathlib import Path
import tempfile
import unittest

import numpy as np

from tools import kodachrome64_highlight_audit as audit


class HighlightAuditTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.view = audit.baseline.AcesView()
        cls.meter = audit.ColorMetrology()
        cls.data = audit.color.native_samples(audit.color.swatches([(2.,.16,90.),(3.,.16,90.)]))

    def test_native_trace_valid_and_tone_preserves_scene_chromaticity(self):
        for name in ("tone","full"):
            for row in self.data["rows"][name]:
                audit.validate_trace(row,self.data["profiles"][name],0)
                exposed = np.array(row["exposed"])
                toned = np.array(row["toned"])
                np.testing.assert_allclose(toned/exposed,np.full(3,toned[0]/exposed[0]),atol=1e-12)

    def test_corrupt_exposure_or_tone_fails(self):
        row = self.data["rows"]["full"][0]
        for stage in ("input","exposed","toned"):
            changed = copy.deepcopy(row)
            changed[stage][0] += .1
            with self.assertRaises(ValueError):
                audit.validate_trace(changed,self.data["profiles"]["full"],0)
        changed = copy.deepcopy(row)
        changed["output"][0] = float("nan")
        with self.assertRaises(ValueError):
            audit.validate_trace(changed,self.data["profiles"]["full"],0)

    def test_viewed_changes_are_measured_at_identical_exposure(self):
        row = self.data["rows"]["full"][0]
        measured = audit.measure_trace(row,self.view,self.meter)
        self.assertGreater(measured["toned"]["Y_D65"],measured["exposed"]["Y_D65"])
        self.assertLess(measured["view_toned"]["C_over_L"],measured["view_exposed"]["C_over_L"])
        self.assertGreater(measured["view_output"]["C_over_L"],measured["view_toned"]["C_over_L"])

    def test_view_mutation_is_rejected(self):
        class MutatingView:
            def render(self,source):
                source.fill(0)
                return source
        with self.assertRaises(ValueError):
            audit.measure_trace(self.data["rows"]["full"][0],MutatingView(),self.meter)

    def test_summary_filters_neutral_controls_without_claiming_color_loss(self):
        self.assertEqual(audit.compare_measurements([]),[])
        measured = audit.measure_trace(self.data["rows"]["full"][0],self.view,self.meter)
        rows = [{"case":"authored","variant":"full","measurements":measured}]
        result = audit.compare_measurements(rows)
        self.assertEqual(result[0]["samples"],1)
        self.assertGreater(result[0]["median_material_C_over_L_gain"],1)

    def test_crop_geometry_and_unknown_case_rejected(self):
        geometry = {"full_frame_width":3280,"full_frame_height":4948}
        x,y,w,h = audit.crop_region("portrait",geometry)
        self.assertTrue(0<=x<=3280-w and 0<=y<=4948-h)
        with self.assertRaises(ValueError):
            audit.crop_region("flower",{"full_frame_width":100,"full_frame_height":100})
        with self.assertRaises(ValueError):
            audit.crop_region("unknown",geometry)

    def test_existing_output_and_unknown_case_rejected(self):
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaises(ValueError):
                audit.run(Path(tmp))
        with self.assertRaises(ValueError):
            audit.run(Path("unused"),"unknown")


if __name__=="__main__":
    unittest.main()
