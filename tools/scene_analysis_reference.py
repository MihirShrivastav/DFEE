"""Reports-only native feature handoff smoke corpus; run through research_storage.py."""

import argparse
import json
import logging
from pathlib import Path
import sys
import time

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import float_raw_reference as raw
from tools import research_storage
from tools.clipped_highlight_reference import digest
from tools.halation_reference import save_json

LOG = logging.getLogger("scene-analysis-reference")
CASES = {"daylight": raw.CORPUS["lighthouse"], "night": raw.CORPUS["night"],
         "reflective": raw.CORPUS["reflective"],
         "portrait": "free raws from www.signatureedits.com - tag @signatureeditsco DAO_5332.nef"}


def run(output, cases):
    if not cases or len(set(cases)) != len(cases) or any(case not in CASES for case in cases):
        raise ValueError("Select unique known cases")
    output = research_storage.validate_output(REPO, output)
    output.mkdir()
    started = time.perf_counter()
    native_sha = digest(raw.EXE)
    report = {"schema": "dfee.scene-analysis-reference.v1", "status": "running", "cases": [],
              "native_sha256": native_sha, "app_changed": False, "film_appearance_changed": False,
              "visual_review": "not_applicable_reports_only_feature_handoff_not_appearance_acceptance"}
    save_json(output / "report.json", report)
    try:
        for case in cases:
            LOG.info("%s: full technical decode and bounded native analysis", case)
            _, trace = raw.run_case(Path("E:/new_raws") / CASES[case], output / case,
                                    "on", bounded=True, clip_policy="auto", reports_only=True)
            native = json.loads((output / case / "report.json").read_text())
            analysis = native["film_analysis"]
            report["cases"].append({"case": case, "source": CASES[case], "status": "verified",
                "scene_input_verified": trace["scene_input_verified"],
                "geometry": analysis["geometry"], "tonal": analysis["tonal"],
                "spatial_status": analysis["spatial"]["status"],
                "analysis_seconds": analysis["seconds"], "case_seconds": trace["seconds"]})
            save_json(output / "report.json", report)
        if digest(raw.EXE) != native_sha:
            raise ValueError("Native producer changed during the corpus run")
        report["status"] = "complete"
    except Exception:
        report["status"] = "failed"
        LOG.exception("Native analysis smoke corpus failed")
        raise
    finally:
        report["seconds"] = time.perf_counter() - started
        save_json(output / "report.json", report)
    print(json.dumps({"status": report["status"], "seconds": report["seconds"],
                      "cases": [{"case": c["case"], "analysis_seconds": c["analysis_seconds"]} for c in report["cases"]]}))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cases", nargs="+", choices=CASES, default=list(CASES))
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    run(args.output, args.cases)
