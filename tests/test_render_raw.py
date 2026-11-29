import copy
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from tools import render_raw as renderer


class RenderRawTests(unittest.TestCase):
    def test_known_stocks_are_versioned_and_do_not_depend_on_test_outputs(self):
        self.assertEqual(renderer.stock_contract("portra800")["recipe"],"finished-tone01")
        self.assertEqual(renderer.stock_contract("k64")["recipe"],"kodachrome64-character02")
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
                    patch.object(renderer.research_storage,"run",return_value=0) as guard:
                self.assertEqual(renderer.main([str(source),"--stock","k64","--exposure","2"]),0)
                repo,output,command,limit = guard.call_args.args
                self.assertEqual(repo,root)
                self.assertFalse(output.exists())
                self.assertEqual(limit,14*1024**2)
                self.assertEqual(command[0],str(python))
                self.assertIn("--worker",command)
                self.assertIn(str(source.resolve()),command)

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
                self.assertTrue(decode.call_args.kwargs["character"]["trace_crop_samples"])
            report = json.loads((output/"report.json").read_text())
            self.assertEqual(report["status"],"unsupported")
            self.assertFalse((output/"render.png").exists())


if __name__=="__main__":
    unittest.main()
