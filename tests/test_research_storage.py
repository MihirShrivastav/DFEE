"""Storage budgets and cleanup safety must hold without touching real artifacts."""

import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
from types import SimpleNamespace
import unittest
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("research_storage", ROOT / "tools/research_storage.py")
storage = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(storage)


class ResearchStorageTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.repo = Path(self.temp.name)
        (self.repo / "test-outputs").mkdir()
        self.output = self.repo / "test-outputs/run"
        self.environment = patch.dict(os.environ, {"LOCALAPPDATA": str(self.repo / "local")})
        self.environment.start()
        self.addCleanup(self.environment.stop)

    def test_reserve_and_both_limits(self):
        for free, used, run, limit in [(storage.MIN_FREE - 1, 0, 0, 100),
                                      (storage.MIN_FREE + 100, storage.MAX_GENERATED + 1, 0, 100),
                                      (storage.MIN_FREE + 100, 0, 101, 100)]:
            with self.subTest(run=run, used=used), self.assertRaises(RuntimeError):
                storage.check_budget(free, used, run, limit)
        storage.check_budget(storage.MIN_FREE + 100, 0, 100, 100)

    def test_reject_existing_and_outside_outputs(self):
        with self.assertRaises(ValueError):
            storage.validate_output(self.repo, self.repo / "outside")
        self.output.mkdir()
        with self.assertRaises(ValueError):
            storage.validate_output(self.repo, self.output)

    def test_count_duplicates_but_preserve_source_and_active_build_exemptions(self):
        (self.repo / "test-outputs/user.jpg").write_bytes(b"original" * 100)
        active = self.repo / "cpp_engine/out/build/windows-msvc-vcpkg"
        active.mkdir(parents=True)
        (active / "core.lib").write_bytes(b"active" * 100)
        snapshot = active.parent / "tex01a-snapshot"
        snapshot.mkdir()
        (snapshot / "copy.raf").write_bytes(b"copy")
        self.assertEqual(storage.generated_bytes(self.repo), 4)

    def test_successful_child_has_small_ownership_manifest(self):
        command = [sys.executable, "-c", "import pathlib; pathlib.Path('test-outputs/run').mkdir()"]
        with patch.object(storage.shutil, "disk_usage", return_value=SimpleNamespace(free=10 * storage.GIB)):
            self.assertEqual(storage.run(self.repo, self.output, command, storage.MIB), 0)
        record = json.loads((self.output / ".dfee-research-run.json").read_text())
        self.assertEqual(record["status"], "complete")

    def test_scanner_tolerates_queued_directory_disappearing(self):
        (self.repo / "stable.bin").write_bytes(b"stable")
        vanished = self.repo / "temporary"
        vanished.mkdir()
        original_scandir = os.scandir
        def remove_before_scan(path):
            if Path(path) == vanished:
                vanished.rmdir()
            return original_scandir(path)
        with patch.object(storage.os, "scandir", side_effect=remove_before_scan):
            self.assertEqual(storage.tree_bytes(self.repo), 6)

    def test_scanner_permission_errors_remain_fail_closed(self):
        with patch.object(storage.os, "scandir", side_effect=PermissionError("denied")):
            with self.assertRaises(PermissionError):
                storage.tree_bytes(self.repo)

    def test_scanner_rechecks_queued_links(self):
        child = self.repo / "replaced"
        child.mkdir()
        (child / "outside.bin").write_bytes(b"never-follow")
        visits = 0
        def replaced_after_enqueue(path):
            nonlocal visits
            if Path(path) == child:
                visits += 1
                return visits >= 2
            return False
        with patch.object(storage, "is_link", side_effect=replaced_after_enqueue):
            self.assertEqual(storage.tree_bytes(self.repo), 0)

    def test_over_budget_child_is_stopped(self):
        code = "import pathlib,time; p=pathlib.Path('test-outputs/run'); p.mkdir(); (p/'dump.bin').write_bytes(b'x'*1048576); time.sleep(30)"
        start = time.monotonic()
        with patch.object(storage.shutil, "disk_usage", return_value=SimpleNamespace(free=10 * storage.GIB)):
            self.assertEqual(storage.run(self.repo, self.output, [sys.executable, "-c", code], 512 * 1024), 1)
        self.assertLess(time.monotonic() - start, 10)
        record = json.loads((self.output / ".dfee-research-run.json").read_text())
        self.assertEqual(record["status"], "stopped_by_storage_guard")

    @unittest.skipUnless(os.name == "nt", "PowerShell workspace safety test")
    def test_cleanup_keeps_originals_reports_and_active_build(self):
        (self.repo / "cpp_engine").mkdir()
        (self.repo / "cpp_engine/CMakeLists.txt").write_text("# fixture\n")
        active = self.repo / "cpp_engine/out/build/windows-msvc-vcpkg"
        active.mkdir(parents=True)
        (active / "active.lib").write_bytes(b"active")
        old = active.parent / "tex01a-test"
        old.mkdir()
        (old / "report.json").write_text('{"status":"complete"}')
        (old / "copy.raf").write_bytes(b"duplicate")
        original = self.repo / "test-outputs/original.jpg"
        original.write_bytes(b"untouched")
        generated = self.repo / "test-outputs/tex01c-test"
        generated.mkdir()
        (generated / "report.json").write_text('{}')
        (generated / "report.json.gz").write_bytes(b"archived-evidence")
        (generated / "other.gz").write_bytes(b"disposable")
        (generated / "render.tif").write_bytes(b"generated")
        script = str(ROOT / "tools/clean-research-artifacts.ps1")
        base = ["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", script, "-Repository", str(self.repo)]
        subprocess.run(base, check=True, capture_output=True)
        self.assertTrue((old / "copy.raf").exists())
        subprocess.run(base + ["-Apply"], check=True, capture_output=True)
        self.assertFalse(old.exists())
        self.assertFalse((generated / "render.tif").exists())
        self.assertTrue((generated / "report.json").exists())
        self.assertEqual((generated / "report.json.gz").read_bytes(), b"archived-evidence")
        self.assertFalse((generated / "other.gz").exists())
        self.assertEqual(original.read_bytes(), b"untouched")
        self.assertTrue((active / "active.lib").exists())
        self.assertTrue(list((self.repo / "test-outputs/_retained").rglob("report.json")))

    @unittest.skipUnless(os.name == "nt", "Windows directory junction safety test")
    def test_cleanup_refuses_junction_inside_snapshot(self):
        (self.repo / "cpp_engine").mkdir()
        (self.repo / "cpp_engine/CMakeLists.txt").write_text("# fixture\n")
        old = self.repo / "cpp_engine/out/build/tex01a-test"
        old.mkdir(parents=True)
        outside = self.repo / "protected"
        outside.mkdir()
        photo = outside / "photo.raf"
        photo.write_bytes(b"original")
        junction = old / "linked"
        command = f"New-Item -ItemType Junction -Path '{junction}' -Target '{outside}' | Out-Null"
        subprocess.run(["powershell", "-NoProfile", "-Command", command], check=True, capture_output=True)
        try:
            result = subprocess.run(["powershell", "-NoProfile", "-File",
                str(ROOT / "tools/clean-research-artifacts.ps1"), "-Repository", str(self.repo), "-Apply"], capture_output=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(photo.read_bytes(), b"original")
            with self.assertRaises(ValueError):
                storage.validate_output(self.repo, junction / "output")
        finally:
            os.rmdir(junction)  # Remove only this test's junction, not its target.


if __name__ == "__main__":
    unittest.main()
