"""Compact full test reporting without dumping embedded JPEG bytes on failures."""

import argparse
import importlib.metadata
import io
import logging
from pathlib import Path
import sys
import tempfile
import time
import traceback
import unittest

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import research_storage
from tools.halation_reference import save_json
from tools.install_film_research_venv import verify


class CompactResult(unittest.TextTestResult):
    def _exc_info_to_string(self, error, test):
        kind, value, trace = error
        return "".join(traceback.format_list(traceback.extract_tb(trace))) + f"{kind.__name__}: {str(value)[:1000]}"


def run(output, group):
    verify()
    output = research_storage.validate_output(REPO, output)
    output.mkdir()
    scratch = output / "scratch"
    scratch.mkdir()
    previous_temp = tempfile.tempdir
    tempfile.tempdir = str(scratch.resolve())
    started = time.perf_counter()
    try:
        suite = unittest.TestSuite()
        for path in sorted((REPO / "tests").glob("test_*.py")):
            app = path.stem in ("test_native_bridge", "test_server_errors")
            if group == "all" or app == (group == "app"):
                suite.addTests(unittest.defaultTestLoader.discover(str(REPO / "tests"), pattern=path.name))
        logging.getLogger().setLevel(logging.CRITICAL)
        result = unittest.TextTestRunner(stream=io.StringIO(), resultclass=CompactResult).run(suite)
        report = {"schema": "dfee.engine-regressions.v1", "group": group, "tests_run": result.testsRun,
            "successful": result.wasSuccessful(), "seconds": time.perf_counter() - started,
            "failures": [{"test": t.id(), "detail": detail} for t, detail in result.failures],
            "errors": [{"test": t.id(), "detail": detail} for t, detail in result.errors],
            "skipped": [{"test": t.id(), "reason": reason} for t, reason in result.skipped],
            "packages": {p: importlib.metadata.version(p) for p in
                ("numpy", "scipy", "typing_extensions", "fastapi", "httpx", "pydantic", "rawpy", "pillow", "tifffile")}}
        save_json(output / "report.json", report)
        print({k: v for k, v in report.items() if k not in ("failures", "errors", "packages", "skipped")})
        print({k: len(report[k]) for k in ("failures", "errors", "skipped")})
        return 0 if result.wasSuccessful() else 1
    finally:
        tempfile.tempdir = previous_temp


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--group", choices=("all", "research", "app"), default="all")
    args = parser.parse_args()
    raise SystemExit(run(args.output, args.group))
