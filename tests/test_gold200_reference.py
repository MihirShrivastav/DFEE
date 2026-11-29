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
            "1904b6efb44d340eb3f5e24e4ed360fb27d346c441ce021d5636028deb6348b6")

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


class Gold200V2Tests(unittest.TestCase):
    def test_consolidated_v10_preserves_profile_and_stage_behavior(self):
        from tools.render_raw import profile_hash
        samples = [[0,0,0],[-1,-1,-1],[-.1,.2,4],[.18,.18,.18],
                   [.02,.1,.4],[.4,.1,.02],[8,.3,.2]]
        for ev in (-2,0,2):
            data = gold.native_samples(samples,ev,revision=10)
            self.assertEqual(profile_hash(data["profiles"]["combined"]),
                "10490752411bbf1fc84089bdee78fbf9596cb8028b70a20f2e20c25699c59624")
            # The historical palette arm has the same complete settings as v10 combined.
            palette = copy.deepcopy(data["profiles"]["palette"])
            palette["id"] = data["profiles"]["combined"]["id"]
            self.assertEqual(palette,data["profiles"]["combined"])
            self.assertEqual(data["rows"]["palette"],data["rows"]["combined"])
            gold.verify_replay(data)

    def test_selected_offline_profile_is_complete_native_v7(self):
        from tools.render_raw import stock_contract, profile_hash
        contract = stock_contract("gold200")
        profile = gold.native_samples([[.18,.18,.18]],revision=7)["profiles"]["combined"]
        self.assertEqual(contract["recipe"],"gold200-combined07")
        self.assertEqual(contract["profile_id"],profile["id"])
        self.assertEqual(contract["profile_sha256"],profile_hash(profile))
        self.assertEqual(contract["finish"],gold.FINISH)

    def test_baseline_hash_tone_and_ablation_ownership(self):
        from tools.render_raw import profile_hash
        data = gold.native_samples([[.18,.18,.18],[.2,.04,.03]],revision=2)
        profiles = data["profiles"]
        self.assertEqual(profile_hash(profiles["baseline"]),
            "1904b6efb44d340eb3f5e24e4ed360fb27d346c441ce021d5636028deb6348b6")
        for name in gold.V2_NAMES:
            self.assertEqual(profiles[name]["tone_ev_curve"],profiles["baseline"]["tone_ev_curve"])
            self.assertEqual([r["toned"] for r in data["rows"][name]],[r["toned"] for r in data["rows"]["baseline"]])
        for a,b in (("baseline","cast"),("palette","combined")):
            pa,pb = copy.deepcopy(profiles[a]),copy.deepcopy(profiles[b])
            pa.pop("id")
            pb.pop("id")
            for p in (pa,pb):
                for zone in p["zones_shadow_mid_highlight"]:
                    zone["cast_per_lightness"] = [0,0]
            self.assertEqual(pa,pb)
        gold.verify_replay(data)

    def test_declared_v2_targets_through_actual_view(self):
        with tempfile.TemporaryDirectory() as tmp:
            result = gold.numerical_v2(gold.baseline.AcesView(),Path(tmp))
            self.assertTrue(result["passed"])
            self.assertTrue(all(result["checks"].values()))
            self.assertLess(result["neutral_EV0_delta_RGB_8bit"][2],-2)

    def test_revision_and_protocol_bounds(self):
        for revision in (True,0,11,"2"):
            with self.assertRaises(ValueError):
                gold.native_samples([[1,1,1]],revision=revision)
            with self.assertRaises(ValueError):
                gold.run(Path("unused"),[],"numerical",revision)
        request = {"schema":"dfee.gold200-samples.v2","samples":[[.18,.18,.18]]}
        for bad in ({**request,"schema":"dfee.gold200-samples.v1"},
                    {**request,"samples":[[False,0,0]]},{**request,"film_ev":True},
                    {**request,"film_ev":17},{**request,"tone":True}):
            result = subprocess.run([str(gold.cast.EXE),"--gold2-samples"],input=json.dumps(bad),
                capture_output=True,text=True)
            self.assertNotEqual(result.returncode,0)
            self.assertEqual(result.stdout,"")

    def test_combined_oracle_catches_cast_or_palette_tampering(self):
        data = gold.native_samples(gold.color.swatches([(0,.08,45),(0,.3,240),(4,.6,30)]),revision=2)
        gold.verify_replay(data)
        data["profiles"]["combined"]["zones_shadow_mid_highlight"][1]["cast_per_lightness"][1] += .01
        with self.assertRaises(ValueError):
            gold.verify_replay(data)


class Gold200VisualCandidateTests(unittest.TestCase):
    def test_frozen_baselines_and_independent_stage_replay(self):
        source = [[0,0,0],[-1,-1,-1],[.18,.18,.18],[.1,.2,3],[.2,.04,.03]]
        previous = gold.native_samples(source,revision=2)
        for revision in (3,4,5,6,7):
            candidate = gold.native_samples(source,revision=revision)
            self.assertEqual(candidate["profiles"]["baseline"],previous["profiles"]["combined"])
            self.assertEqual(candidate["rows"]["baseline"],previous["rows"]["combined"])
            gold.verify_replay(candidate)
            for name in gold.V2_NAMES:
                rows = candidate["rows"][name]
                self.assertEqual(rows[0]["output"],[0,0,0])
                self.assertEqual(rows[1]["output"],[-1,-1,-1])
                self.assertTrue(np.isfinite([r["output"] for r in rows]).all())
            previous = candidate

    def test_cast_is_isolated_and_exposure_ownership_is_unchanged(self):
        source = np.array([[.005,.005,.005],[.18,.18,.18],[.7,.7,.7],[.2,.04,.03]],np.float32)
        for revision in (3,4,5,6,7):
            data = gold.native_samples(source,revision=revision)
            for a,b in (("baseline","cast"),("palette","combined")):
                pa,pb = copy.deepcopy(data["profiles"][a]),copy.deepcopy(data["profiles"][b])
                for p in (pa,pb):
                    p.pop("id")
                    for zone in p["zones_shadow_mid_highlight"]:
                        zone["cast_per_lightness"] = [0,0]
                self.assertEqual(pa,pb)
            shifted = gold.native_samples(source,2,revision=revision)
            scaled = gold.native_samples(source*4,revision=revision)
            for name in gold.V2_NAMES:
                self.assertEqual(
                    [r["output"] for r in shifted["rows"][name]],
                    [r["output"] for r in scaled["rows"][name]])


class Gold200ProtectedCastTests(unittest.TestCase):
    def test_candidate_chain_neutral_and_warm_color_locality(self):
        source = gold.color.swatches([(0.,0.,0.),(0.,.12,30.),(0.,.12,45.),
            (0.,.12,60.),(0.,.12,240.),(0.,.12,270.)])
        previous = gold.native_samples(source,revision=8)
        for revision in (9,10):
            candidate = gold.native_samples(source,revision=revision)
            self.assertEqual(candidate["profiles"]["baseline"],previous["profiles"]["combined"])
            self.assertEqual(candidate["rows"]["baseline"],previous["rows"]["combined"])
            gold.verify_replay(candidate)
            before = np.array([r["output"] for r in previous["rows"]["combined"]])
            after = np.array([r["output"] for r in candidate["rows"]["combined"]])
            self.assertTrue(np.array_equal(before[0],after[0]))
            self.assertLess(float(np.max(np.abs(after[1:4]-before[1:4]))),.003)
            previous = candidate

    def test_isolated_protection_and_frozen_v7_contract(self):
        from tools.render_raw import profile_hash, stock_contract
        coords = [(0.,r,float(h)) for r in (0.,.03,.065,.12,.30,.60) for h in range(0,360,30)]
        data = gold.native_samples(gold.color.swatches(coords),revision=8)
        gold.verify_replay(data)
        profiles = data["profiles"]
        self.assertEqual(profile_hash(profiles["baseline"]),stock_contract("gold200")["profile_sha256"])
        self.assertEqual(profiles["baseline"]["response_revision"],"local-response.v2")
        self.assertNotIn("cast_protection_relative_chroma",profiles["baseline"])
        for a,b in (("baseline","cast"),("palette","combined")):
            pa,pb = copy.deepcopy(profiles[a]),copy.deepcopy(profiles[b])
            for p in (pa,pb):
                p.pop("id")
                p.pop("cast_protection_relative_chroma",None)
                p.pop("response_revision")
            self.assertEqual(pa,pb)
        for name in ("cast","combined"):
            rows = data["rows"][name]
            pre = np.array([r["precast_oklab"] for r in rows])
            post = np.array([r["output_oklab"] for r in rows])
            delta = np.linalg.norm((post[:,1:]-pre[:,1:])/pre[:,:1],axis=1).reshape(6,12)
            self.assertTrue(np.all(np.diff(delta,axis=0)<0))
            self.assertLess(float(delta[-1].max()),float(delta[0].min())*.02)

    def test_native_bounds_identity_and_exposure_locality(self):
        result = subprocess.run([str(gold.cast.EXE),"--self-test"],capture_output=True,text=True)
        self.assertEqual(result.returncode,0,result.stderr)
        source = np.array([[0,0,0],[-1,-1,-1],[-.1,.2,4],[8,.3,.2],
            [1e-30,2e-30,4e-30],[1e10,2e10,4e10],[.2,.04,.03]],np.float32)
        base = gold.native_samples(source,revision=8)
        gold.verify_replay(base)
        shifted = gold.native_samples(source,2,revision=8)
        scaled = gold.native_samples(source*4,revision=8)
        alone = gold.native_samples(source[-1:],2,revision=8)
        for name in gold.V2_NAMES:
            rows = base["rows"][name]
            self.assertEqual(rows[0]["output"],[0,0,0])
            self.assertEqual(rows[1]["output"],[-1,-1,-1])
            self.assertTrue(np.isfinite([r["output"] for r in rows]).all())
            self.assertEqual([r["output"] for r in shifted["rows"][name]],
                [r["output"] for r in scaled["rows"][name]])
            self.assertEqual(shifted["rows"][name][-1],alone["rows"][name][0])


if __name__=="__main__":
    unittest.main()
