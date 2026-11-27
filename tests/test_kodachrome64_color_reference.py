import copy
import json
from pathlib import Path
import subprocess
import tempfile
import unittest

import numpy as np

from tools import kodachrome64_color_reference as runner


class KodachromeColorTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.coords = [(ev,r,float(h)) for ev in (-4.,0.,4.) for r in (.03,.08,.16,.30,.60)
                      for h in range(0,360,15)]
        cls.data = runner.native_samples(runner.swatches(cls.coords))

    def test_profiles_are_independent_and_ablations_preserve_tone(self):
        runner.verify_profiles(self.data["profiles"])
        self.assertEqual(self.data["profiles"]["full"]["id"],"authored:kodachrome64-character.v1")

    def test_independent_native_replay(self):
        for name in runner.NAMES:
            result = runner.replay(self.data["rows"][name],self.data["profiles"][name])
            for stage,expected in result.items():
                actual = np.array([r[stage] for r in self.data["rows"][name]])
                np.testing.assert_allclose(actual,expected,rtol=5e-6,atol=1e-8)

    def test_fixed_Y_geometry_and_signed_coordinates(self):
        rgb = runner.swatches(self.coords)
        actual = np.log2((rgb @ runner.baseline.PROPHOTO_TO_PCS[1])/.18)
        np.testing.assert_allclose(actual,np.array(self.coords)[:,0],atol=2e-6)
        lab = runner.to_lab(rgb)
        np.testing.assert_allclose(np.hypot(lab[:,1],lab[:,2])/lab[:,0],np.array(self.coords)[:,1],atol=2e-6)
        self.assertTrue(np.any(rgb<0))
        self.assertTrue(np.any(rgb>1))

    def test_round_trip_signed_hdr_coordinates(self):
        source = np.array([[-.01,.2,4],[-1,-1,-1],[0,0,0],[10,.1,.01]])
        np.testing.assert_allclose(runner.from_lab(runner.to_lab(source)),source,atol=1e-12)

    def test_zero_disabled_and_nonpositive_Y(self):
        data = runner.native_samples([[0,0,0],[-1,-1,-1],[-.1,.2,4]])
        for name in runner.NAMES:
            np.testing.assert_array_equal(data["rows"][name][0]["output"],[0,0,0])
            np.testing.assert_array_equal(data["rows"][name][1]["output"],[-1,-1,-1])
            self.assertTrue(data["rows"][name][1]["bypass"])

    def test_neutral_reference_drift_at_declared_Y(self):
        data = runner.native_samples([[v,v,v] for v in (.001,.18,4.)])
        metrology = runner.ColorMetrology()
        for a,b in zip(data["rows"]["tone"],data["rows"]["full"],strict=True):
            av,bv = metrology.measure(a["output"]),metrology.measure(b["output"])
            self.assertLess(abs(av["C"]-bv["C"]),1e-6)
            self.assertAlmostEqual(av["Y_D65"],bv["Y_D65"],places=6)

    def test_exposure_before_curve_is_not_readout_brightness(self):
        rgb = runner.swatches([(0.,.30,255.)])
        data = runner.native_samples(np.concatenate([rgb,rgb*2]))
        a,b = [np.array(row["output"]) for row in data["rows"]["full"]]
        self.assertGreater(float(np.max(np.abs(b-a*2))),.01)

    def test_bad_samples_and_cli_rejected(self):
        for samples in ([],[[float("nan"),0,0]],[[1,2]],[[1e21,0,0]]):
            with self.assertRaises(ValueError):
                runner.native_samples(samples)
        for coords in ([],[(float("inf"),.1,30)],[(0,-1,30)],[(17,.1,30)]):
            with self.assertRaises(ValueError):
                runner.swatches(coords)
        for request in ({"schema":"bad","samples":[[0,0,0]]},
                        {"schema":"dfee.k64-color-samples.v1","samples":[]},
                        {"schema":"dfee.k64-color-samples.v1","samples":[[0,0,0,1]]},
                        {"schema":"dfee.k64-color-samples.v1","samples":[[True,0,0]]}):
            result = subprocess.run([str(runner.tone.EXE),"--color-samples"],input=json.dumps(request),
                                    text=True,capture_output=True)
            self.assertNotEqual(result.returncode,0)

    def test_hidden_cast_tone_and_ablation_changes_fail(self):
        mutations = []
        changed = copy.deepcopy(self.data["profiles"])
        changed["full"]["zones_shadow_mid_highlight"][0]["cast_per_lightness"][0] = .01
        mutations.append(changed)
        changed = copy.deepcopy(self.data["profiles"])
        changed["palette"]["tone_ev_curve"][0][1] += .1
        mutations.append(changed)
        changed = copy.deepcopy(self.data["profiles"])
        changed["depth"]["zones_shadow_mid_highlight"][0]["hue_chroma_gain"][0] = 1.2
        mutations.append(changed)
        for changed in mutations:
            with self.assertRaises(ValueError):
                runner.verify_profiles(changed)

    def test_existing_output_and_unknown_case_fail(self):
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaises(ValueError):
                runner.run(Path(tmp))
        with self.assertRaises(ValueError):
            runner.run(Path("unused"),"unknown")

    def test_atlas_coordinate_contract(self):
        coords = runner.atlas_coordinates()
        self.assertEqual(len(coords),len(set(coords)))
        self.assertLessEqual(len(coords),20000)
        self.assertIn((0.,.30,255.),coords)
        self.assertIn((3.75,.60,345.),coords)


if __name__ == "__main__":
    unittest.main()
