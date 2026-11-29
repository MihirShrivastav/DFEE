import copy
import json
import subprocess
import unittest
from pathlib import Path
import tempfile

import numpy as np

from tools import gold200_reference as gold


class Gold200Tests(unittest.TestCase):
    def test_modes_cases_and_existing_output_fail_before_rendering(self):
        with tempfile.TemporaryDirectory() as tmp:
            for cases,mode in (([],"photos"),(["flower","flower"],"photos"),
                               (["missing"],"finish"),(["flower"],"unknown")):
                with self.assertRaises(ValueError):
                    gold.run(Path(tmp)/"new",cases,mode)
            with self.assertRaises(ValueError):
                gold.run(gold.REPO/"test-outputs",[],"numerical")

    def test_independent_profile_and_ablation(self):
        data = gold.native_samples([[.18,.18,.18],[.4,.1,.02]])
        full = copy.deepcopy(data["profiles"]["full"])
        self.assertEqual(full["id"],"authored:gold200-full.v1")
        full["id"] = data["profiles"]["cast-off"]["id"]
        for zone in full["zones_shadow_mid_highlight"]:
            zone["cast_per_lightness"] = [0,0]
        self.assertEqual(full,data["profiles"]["cast-off"])
        self.assertEqual(data["profiles"]["palette"]["tone_ev_curve"],[])
        gold.verify_replay(data)

    def test_bounds_and_malformed_requests(self):
        for values,ev in (([],0),([[1,2]],0),([[1,2,float("nan")]],0),
                          ([[1,2,3]],True),([[1,2,3]],float("inf")),([[1,2,3]],17)):
            with self.assertRaises(ValueError):
                gold.native_samples(values,ev)
        request = {"schema":"dfee.gold200-samples.v1","samples":[[1,1,1]]}
        for bad in ({**request,"schema":"bad"},{**request,"samples":[[True,0,0]]},
                    {**request,"film_ev":True},{**request,"tone":True}):
            p = subprocess.run([str(gold.cast.EXE),"--gold-samples"],input=json.dumps(bad),
                text=True,capture_output=True)
            self.assertNotEqual(p.returncode,0)

    def test_exact_identity_black_and_exposure_locality(self):
        source = np.array([[0,0,0],[-1,-1,-1],[.18,.18,.18],[.02,.1,.4]],np.float32)
        shifted = gold.native_samples(source,2)
        scaled = gold.native_samples(source*4)
        alone = gold.native_samples(source[-1:],2)
        for name in gold.NAMES:
            rows = shifted["rows"][name]
            self.assertEqual([r["output"] for r in rows],[r["output"] for r in scaled["rows"][name]])
            self.assertEqual(rows[-1],alone["rows"][name][0])
            self.assertEqual(rows[0]["output"],[0,0,0])
        np.testing.assert_array_equal([r["output"] for r in shifted["rows"]["identity"]],source*4)

    def test_color_compression_preserves_order(self):
        coords = [(e,float(c),h) for e in (-4,0,4) for h in range(0,360,30)
            for c in np.linspace(.02,.6,30)]
        rows = gold.native_samples(gold.color.swatches(coords))["rows"]["cast-off"]
        lab = gold.color.to_lab([r["output"] for r in rows])
        chroma = np.hypot(lab[:,1],lab[:,2])/lab[:,0]
        sweeps = chroma.reshape(-1,30)
        self.assertTrue(np.all(np.diff(sweeps,axis=1)>0))
        self.assertTrue(np.all((sweeps[:,-1]-sweeps[:,-2]) < (sweeps[:,12]-sweeps[:,11])))

    def test_full_stage_oracle_detects_profile_or_output_tampering(self):
        data = gold.native_samples(gold.color.swatches([(0,.08,45),(0,.3,255),(4,.6,30)]))
        gold.verify_replay(data)
        data["rows"]["full"][1]["output"][0] += .01
        with self.assertRaises(ValueError):
            gold.verify_replay(data)

    def test_finish_is_independent_and_existing_stocks_stay_pinned(self):
        from tools.render_raw import stock_contract
        self.assertEqual(stock_contract("portra800")["profile_sha256"],
            "315e583e7537c01b3e044052ea5f934a5449051247e910a2f2d484baf5219667")
        self.assertEqual(stock_contract("k64")["profile_sha256"],
            "58476e9e04a41999a341ce480884e1f6bdfb2c7ec02bbdcfb5c4f2b01ff7c9f0")
        self.assertFalse(gold.FINISH["acutance"])
        self.assertLess(gold.FINISH["spatial"]["halation_gain"],.001)
        self.assertEqual(stock_contract("gold200")["finish"],gold.FINISH)
        from tools.render_raw import profile_hash
        self.assertEqual(profile_hash(gold.native_samples([[.18,.18,.18]])["profiles"]["full"]),
            stock_contract("gold200")["profile_sha256"])

    def test_gold_finish_grain_is_repeatable_and_zero_is_exact(self):
        image = np.full((32,48,3),.18,np.float32)
        scene = {"pixels":{"width":6000,"height":4000},"source_identity":"sha256:"+"7"*64}
        on,report = gold.finishing.grain_pipe(image,scene,gold.FINISH,[1750,2400])
        again,_ = gold.finishing.grain_pipe(image,scene,gold.FINISH,[1750,2400])
        off,_ = gold.finishing.grain_pipe(image,scene,gold.FINISH,[1750,2400],strength=0)
        np.testing.assert_array_equal(on,again)
        np.testing.assert_array_equal(off,image)
        self.assertGreater(float(np.std(on-image)),0)
        self.assertEqual(report["origin_xy"],[1750,2400])


if __name__=="__main__":
    unittest.main()
