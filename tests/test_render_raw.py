import copy
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from tools import render_raw as renderer


class RenderRawTests(unittest.TestCase):
    def test_gold_profile_and_separate_exposure_controls(self):
        self.assertEqual(renderer.stock_contract("gold200")["recipe"],"gold200-combined07")
        self.assertEqual(renderer.exposure_controls(2,1,-1),3)
        self.assertEqual(renderer.exposure_controls(2,0,0),2)
        for controls in ((12,12,0),(0,True,0),(0,0,float("nan")),(0,0,13)):
            with self.assertRaises(ValueError):
                renderer.exposure_controls(*controls)

    def test_exposure_arguments_reach_guarded_worker(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root/"test-outputs").mkdir()
            source = root/"photo.nef"
            source.touch()
            python = root/"python.exe"
            python.touch()
            with patch.object(renderer,"REPO",root),patch.object(renderer,"PYTHON",python), \
                    patch.object(renderer.research_storage,"run",return_value=0) as guard, \
                    patch.object(renderer,"publish"):
                self.assertEqual(renderer.main([str(source),"--stock","gold200","--exposure","2",
                    "--film-exposure","1","--readout-exposure","-1"]),0)
                command = guard.call_args.args[2]
                self.assertEqual(command[command.index("--film-exposure")+1],"1.0")
                self.assertEqual(command[command.index("--readout-exposure")+1],"-1.0")

    def test_known_stocks_are_versioned_and_do_not_depend_on_test_outputs(self):
        self.assertEqual(renderer.stock_contract("portra800")["recipe"],"finished-tone01")
        self.assertEqual(renderer.stock_contract("k64")["recipe"],"kodachrome64-punch-combined02")
        for stock in ("portra800","k64"):
            self.assertEqual(len(renderer.stock_contract(stock)["profile_sha256"]),64)
        with self.assertRaises(ValueError):
            renderer.stock_contract("unknown")

    def test_control_bounds_and_missing_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/"photo.nef"
            path.write_bytes(b"test")
            self.assertEqual(renderer.validate_options(path,"k64",0,1024),path.resolve())
            for ev,size in ((float("nan"),640),(float("inf"),640),(13,640),
                            (True,640),(0,1025),(0,127),(0,True)):
                with self.assertRaises(ValueError):
                    renderer.validate_options(path,"k64",ev,size)
        with self.assertRaises(ValueError):
            renderer.validate_options("not-a-real-raw.nef","k64",0,640)

    def test_auto_output_is_unique_and_refuses_existing_or_outside_path(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(renderer,"REPO",Path(tmp)):
            root = Path(tmp)
            (root/"test-outputs").mkdir()
            a = renderer.output_path(Path("spaces and symbols!.nef"),"k64")
            b = renderer.output_path(Path("spaces and symbols!.nef"),"k64")
            self.assertNotEqual(a,b)
            self.assertEqual(a.parent,root/"test-outputs")
            self.assertNotIn(" ",a.name)
            a.mkdir()
            for bad in (a,root/"photo.nef",root/"test-outputs"):
                with self.assertRaises(ValueError):
                    renderer.output_path(Path("file.nef"),"k64",bad)

    def test_profile_hash_canonicalization_and_stale_profile_rejection(self):
        self.assertEqual(renderer.profile_hash({"b":2,"a":1}),renderer.profile_hash({"a":1,"b":2}))
        profile = {"id":"authored:test"}
        contract = {"recipe":"test","profile_id":profile["id"],"profile_sha256":renderer.profile_hash(profile)}
        entry = {"variant":"selected","recipe":"test","region":"overview","film_ev":1.,
            "profile":profile,"sample_traces":[{}]*9}
        renderer.validate_entry(entry,contract,1.)
        for field,value in (("film_ev",2.),("profile",{"id":"authored:test","gain":2}),
                            ("sample_traces",[]),("recipe","identity"),("region","crop0")):
            changed = copy.deepcopy(entry)
            changed[field] = value
            with self.assertRaises(ValueError):
                renderer.validate_entry(changed,contract,1.)

    def test_launcher_uses_guard_and_does_not_create_output_before_guard(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root/"test-outputs").mkdir()
            source = root/"photo.nef"
            source.write_bytes(b"test")
            python = root/"python.exe"
            python.touch()
            with patch.object(renderer,"REPO",root), patch.object(renderer,"PYTHON",python), \
                    patch.object(renderer.research_storage,"run",return_value=0) as guard, \
                    patch.object(renderer,"publish") as publish:
                self.assertEqual(renderer.main([str(source),"--stock","k64","--exposure","2"]),0)
                repo,output,command,limit = guard.call_args.args
                self.assertEqual(repo,root)
                self.assertFalse(output.exists())
                self.assertEqual(limit,14*1024**2)
                self.assertEqual(command[0],str(python))
                self.assertIn("--worker",command)
                self.assertIn(str(source.resolve()),command)
                self.assertEqual(publish.call_args.args[1].parent,root/"user-exports")

    def test_export_is_verified_and_existing_exports_are_protected(self):
        import hashlib
        import json
        with tempfile.TemporaryDirectory() as tmp, patch.object(renderer,"REPO",Path(tmp)):
            root = Path(tmp)
            work = root/"test-outputs/work"
            work.mkdir(parents=True)
            payload = b"test image bytes"
            (work/"render.png").write_bytes(payload)
            (work/"report.json").write_text(json.dumps({"status":"complete",
                "render_sha256":hashlib.sha256(payload).hexdigest()}))
            target = renderer.export_path(Path("source.nef"),"k64",root/"user-exports/my-export")
            renderer.publish(work,target)
            self.assertEqual((target/"render.png").read_bytes(),payload)
            self.assertTrue((target/"settings.json").is_file())
            self.assertFalse((work/"render.png").exists())
            self.assertTrue((work/"export.json").is_file())
            with self.assertRaises(ValueError):
                renderer.publish(work,target)
            with self.assertRaises(ValueError):
                renderer.export_path(Path("source.nef"),"k64",root/"test-outputs/nope")

    def test_bad_input_fails_before_guard(self):
        with patch.object(renderer.research_storage,"run") as guard:
            self.assertEqual(renderer.main(["missing-file.nef","--stock","k64"]),1)
            guard.assert_not_called()

    def test_protocol_roi_and_unsupported_failure_report(self):
        import json
        from types import SimpleNamespace
        from tools import float_raw_reference as raw
        from tools import raw_baseline_reference as baseline
        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp)/"result"
            with patch.object(baseline,"AcesView",return_value=SimpleNamespace(provenance={})), \
                    patch.object(raw,"run_case",side_effect=raw.UnsupportedCase("Unsupported test camera")) as decode:
                with self.assertRaises(raw.UnsupportedCase):
                    renderer.render(Path("test.nef"),"k64",0,640,output)
                self.assertEqual(decode.call_args.kwargs["regions"],[[0,0,16,16]])
                request = decode.call_args.kwargs["character"]
                self.assertTrue(callable(request))
                self.assertTrue(request({"width":640,"height":480,"output_flip":0})["trace_crop_samples"])
            report = json.loads((output/"report.json").read_text())
            self.assertEqual(report["status"],"unsupported")
            self.assertFalse((output/"render.png").exists())

    def test_finish_frame_uses_exact_oriented_native_header(self):
        from tools import kodachrome64_finish as finish
        config = finish.settings()
        for flip,expected in ((0,[36.,24.]),(5,[24.,36.]),(6,[24.,36.])):
            self.assertEqual(finish.spatial({"width":6000,"height":4000,"output_flip":flip},config)["frame_mm"],expected)
        self.assertFalse(config["acutance"])

    def test_grain_pipe_matches_existing_file_worker_and_off_is_exact(self):
        import json
        import subprocess
        import cv2
        import numpy as np
        from tools import kodachrome64_finish as finish
        config = finish.settings()
        scene = {"pixels":{"width":64,"height":48},"source_identity":"sha256:"+"1"*64}
        source = np.random.default_rng(64).random((24,32,3),dtype=np.float32)
        result,metadata = finish.grain_pipe(source,scene,config,[3,5])
        again,_ = finish.grain_pipe(source,scene,config,[3,5])
        off,_ = finish.grain_pipe(source,scene,config,[3,5],strength=0)
        np.testing.assert_array_equal(off,source)
        np.testing.assert_array_equal(result,again)
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            cv2.imwrite(str(root/"input.pfm"),source[:,:,::-1])
            request = {"schema":"dfee.readout-grain-request.v1","full_wh":[64,48],
                "source_id":finish.grain.source_id(scene["source_identity"]),"seed":config["seed"],
                "jobs":[{"id":"test","input":str(root/"input.pfm"),"sampling":"native-crop",
                    "origin_xy":[3,5],**config["grain"]}]}
            (root/"request.json").write_text(json.dumps(request))
            subprocess.run([str(finish.grain.EXE),str(root/"request.json"),str(root/"output")],check=True,capture_output=True)
            np.testing.assert_array_equal(result,finish.helpers.load_crop(root/"output","test.pfm"))
        self.assertEqual(metadata["origin_xy"],[3,5])

    def test_grain_pipe_rejects_malformed_payload_and_invalid_controls(self):
        import json
        import subprocess
        import numpy as np
        from tools import kodachrome64_finish as finish
        image = np.full((2,2,3),.18,np.float32)
        request = {"schema":"dfee.grain-pipe.v1","render_wh":[2,2],"full_wh":[2,2],
            "source_id":1,"seed":1,"sampling":"whole-frame-area","origin_xy":[0,0],"controls":finish.settings()["grain"]}
        payload = image.tobytes()
        for header,body in ((request,payload[:-1]),(request,payload+b"x"),
                            ({**request,"schema":"wrong"},payload),
                            ({**request,"controls":{**request["controls"],"strength":-1}},payload)):
            result = subprocess.run([str(finish.grain.EXE),"--pipe"],input=json.dumps(header).encode()+b"\n"+body,
                capture_output=True)
            self.assertNotEqual(result.returncode,0)
            self.assertEqual(result.stdout,b"")


if __name__=="__main__":
    unittest.main()
