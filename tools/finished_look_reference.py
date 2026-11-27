"""Frozen-look holdout/exposure review; offline, guarded, no profile fitting."""

import argparse
import io
import json
import logging
from pathlib import Path
import re
import sys
import time

import numpy as np

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0, str(REPO))
from tools import character_exposure as exposure
from tools import finished_tone_reference as finished
from tools import float_raw_reference as raw
from tools import raw_baseline_reference as baseline
from tools import research_storage
from tools.character_foundation_reference import ColorMetrology, measure_trace
from tools.clipped_highlight_reference import digest, load_crop, panel
from tools.film_character_reference import verify_character, write_png
from tools.halation_reference import save_json
from tools.portra_character_reference import display_statistics
from tools.tone_readout_reference import Readout, prune_proxies

LOG = logging.getLogger("finished-look-reference")
RECIPE = "finished-tone01"
VARIANTS = (("identity", "identity", 0.), ("minus", RECIPE, -1.),
            ("nominal", RECIPE, 0.), ("plus", RECIPE, 1.))


def read_corpus(path):
    document = json.loads(path.read_text())
    cases = document.get("cases")
    if document.get("schema") != "dfee.finished-look-corpus.v1" or not isinstance(cases, list) or not cases:
        raise ValueError("Expected a nonempty versioned review corpus")
    names, sources = set(), set()
    for case in cases:
        name, source = case["id"], Path(case["source"])
        if (not isinstance(name, str) or not re.fullmatch(r"[a-z][a-z0-9-]{0,47}", name)
                or name in names or not source.is_absolute() or not source.is_file()
                or source.resolve() in sources):
            raise ValueError("Corpus requires safe unique IDs and existing unique absolute sources")
        exposure.ev(case["input_ev"])
        if case.get("coverage") not in ("holdout", "anchor"):
            raise ValueError("Declare anchor or holdout coverage")
        # Exactly one authored native-scale crop keeps this review bounded.
        box = case["crop_xywh"]
        if (not isinstance(box, list) or len(box) != 4
                or any(type(n) is not int for n in box) or min(box[:2]) < 0
                or min(box[2:]) <= 0 or max(box[2:]) > 512):
            raise ValueError("Invalid explicit native review crop")
        names.add(name)
        sources.add(source.resolve())
    return document


def qualify(path):
    report = json.loads(path.read_text())
    controls = Path(report["native_controls"])
    if (report.get("schema") != "dfee.finished-tone-reference.v1"
            or report.get("status") != "complete"
            or not isinstance(report.get("proposal_native_verification"), dict)
            or report["proposal_native_verification"].get("passed") is not True
            or report["results"]["proposal"].get("target_passed") is not True
            or report["target_sha256"] != digest(finished.TARGET)
            or report["native_controls_sha256"] != digest(controls)):
        raise ValueError("Stale or failed tone qualification")
    native = json.loads(controls.read_text())
    if native["native_sha256"] != digest(raw.EXE):
        raise ValueError("Qualified native producer changed")
    target = json.loads(finished.TARGET.read_text())
    finished.validate_target(target)
    candidate = native["finished_tone_controls"][RECIPE]
    finished.verify_native_candidate(candidate, native["curve01_controls"]["curve01-standard"], target)
    return candidate["profile"]


def verify_variants(records, profile, input_ev):
    if set(records) != {v[0] for v in VARIANTS}:
        raise ValueError("Missing or unexpected review variants")
    for key, recipe, delta in VARIANTS:
        record = records[key]
        if record["recipe"] != recipe or record["film_ev"] != input_ev + delta:
            raise ValueError("Review exposure or recipe changed")
        if key != "identity" and record["profile"] != profile:
            raise ValueError("Frozen look changed across exposure/scene")
        for sample, control in zip(record.get("sample_traces", []),
                records["identity"].get("sample_traces", []), strict=True):
            if sample["input"] != control["input"] or sample.get("proxy_xy") != control.get("proxy_xy"):
                raise ValueError("Exposure brackets changed source samples or coordinates")
            expected = np.array(sample["input"]) * 2. ** (input_ev + delta)
            if not np.allclose(sample["exposed"], expected, atol=1e-12, rtol=1e-12):
                raise ValueError("Native exposure does not match the declared ledger")


def reuse_case(previous_path, case, profile, view):
    if previous_path is None:
        return None
    previous = json.loads(previous_path.read_text())
    if (previous.get("schema") != "dfee.finished-look-review.v1" or previous["profile"] != profile
            or previous["native_sha256"] != digest(raw.EXE) or previous["view"] != view.provenance
            or previous["target_sha256"] != digest(finished.TARGET)):
        raise ValueError("Retained review belongs to a different producer/look/view")
    if case not in previous["corpus"]["cases"]:
        return None  # Changed crop/placement requires a fresh render, never a silent replay.
    entry = next((r for r in previous["cases"] if r["id"] == case["id"]), None)
    if entry is None or entry.get("status") == "unsupported":
        return None
    root = Path(entry.get("evidence_directory", previous_path.parent / case["id"]))
    original = json.loads((root / "report.json").read_text())
    replay_fields = {"evidence_directory", "reused_from", "reused_report_sha256"}
    original_fields = {k: v for k, v in original.items() if k not in replay_fields}
    retained_fields = {k: v for k, v in entry.items() if k not in replay_fields}
    if (entry["source_identity"] != "sha256:" + digest(Path(case["source"]))
            or len(entry["outputs"]) != 8 or "pruned_proxies" not in entry
            or original_fields != retained_fields
            or entry.get("reused_report_sha256", digest(root / "report.json")) != digest(root / "report.json")
            or digest(root / "technical/report.json") != entry["native_report_sha256"]
            or not all((root / f"{r}.png").is_file() for r in ("overview", "crop0"))):
        raise ValueError("Retained case is incomplete or its source/evidence changed")
    return {**entry, "evidence_directory": str(root.resolve()), "reused_from": str(previous_path),
        "reused_report_sha256": digest(root / "report.json")}


def run(output, corpus_path, qualification, reuse=None):
    corpus = read_corpus(corpus_path)
    profile = qualify(qualification)
    output = research_storage.validate_output(REPO, output)
    view, metrology = baseline.AcesView(), ColorMetrology()
    readout = Readout(view)
    report = {"schema": "dfee.finished-look-review.v1", "status": "running",
        "corpus": corpus, "corpus_sha256": digest(corpus_path),
        "qualification": str(qualification), "qualification_sha256": digest(qualification),
        "native_sha256": digest(raw.EXE), "runner_sha256": digest(Path(__file__)),
        "target_sha256": digest(finished.TARGET), "profile": profile,
        "view": view.provenance, "metrology": metrology.provenance,
        "automatic_placement": False, "app_changed": False, "stock_tuning": False,
        "visual_review": "pending_separate_review_record", "cases": []}
    output.mkdir()
    started = time.perf_counter()
    save_json(output / "report.json", report)
    try:
        for case in corpus["cases"]:
            name, placement = case["id"], float(case["input_ev"])
            retained = reuse_case(reuse, case, profile, view)
            if retained is not None:
                LOG.info("%s: reusing completed case without another RAW decode", name)
                report["cases"].append(retained)
                save_json(output / "report.json", report)
                continue
            LOG.info("%s: one RAW decode, frozen look at -1/0/+1 film EV", name)
            root = output / name
            root.mkdir()
            technical = root / "technical"
            try:
                _, transport = raw.run_case(Path(case["source"]), technical, "on",
                    regions=[case["crop_xywh"]], bounded=True, clip_policy="auto",
                    camera_color="inverse-color-matrix", character={"long_edge": 640,
                        "crop_edge": 192, "trace_samples": True,
                        "variants": [{"id": key, "recipe": recipe, "film_ev": placement + delta}
                            for key, recipe, delta in VARIANTS]})
            except raw.UnsupportedCase as error:
                LOG.warning("%s: explicitly unsupported, no fallback: %s", name, error)
                report["cases"].append({"id": name, "status": "unsupported",
                    "source": case["source"], "source_sha256": digest(Path(case["source"])),
                    "reason": str(error), "fallback_used": False})
                save_json(output / "report.json", report)
                continue
            native = json.loads((technical / "report.json").read_text())
            scene = native["scene_input"]
            entry = {"id": name, "status": "complete", "coverage": case["coverage"], "source": case["source"],
                "evidence_directory": str(root.resolve()),
                "source_identity": scene["source_identity"], "pixel_revision": scene["pixel_revision"],
                "seconds": transport["seconds"], "highlights": scene["highlights"],
                "native_report_sha256": digest(technical / "report.json"), "outputs": []}
            for region in ("overview", "crop0"):
                records = {r["variant"]: r for r in native["character"] if r["region"] == region}
                verify_variants(records, profile, placement)
                panels = []
                for key, recipe, delta in VARIANTS:
                    record = records[key]
                    filename = f"character-{key}-{region}.pfm"
                    if record["filename"] != filename:
                        raise ValueError("Unexpected review output filename")
                    material = load_crop(technical, filename)
                    verify_character(record, scene, material)
                    if region == "overview" and len(record.get("sample_traces", [])) != 9:
                        raise ValueError("Missing native overview traces")
                    ledger = exposure.context(scene, view, input_ev=placement, film_ev=delta,
                        readout_ev=0., origin="authored_review")
                    before = baseline.array_sha256(material)
                    shown = exposure.display(material, ledger, scene, view, readout)
                    traces = []
                    for sample in record.get("sample_traces", []):
                        x, y = sample["proxy_xy"]
                        if not np.array_equal(material[y, x], sample["output"]):
                            raise ValueError("Native trace does not match retained material")
                        metrics, pixel = measure_trace(sample, readout, 0., view, metrology)
                        if not np.allclose(pixel, shown[y, x], atol=3e-6, rtol=0):
                            raise ValueError("Point and image viewing disagree")
                        traces.append({"xy": [x, y], "measurements": metrics})
                    if baseline.array_sha256(material) != before:
                        raise ValueError("Viewing mutated source material")
                    label = "no film" if key == "identity" else f"film {delta:+.0f} EV"
                    panels.append(panel(shown, label))
                    entry["outputs"].append({"variant": key, "region": region,
                        "exposure": ledger, "material_sha256": before,
                        "display_range": display_statistics(shown), "traces": traces})
                comparison = np.concatenate([np.concatenate(panels[:2], axis=1),
                    np.concatenate(panels[2:], axis=1)], axis=0)
                write_png(root / f"{region}.png", comparison)
            entry["pruned_proxies"] = prune_proxies(technical)
            save_json(root / "report.json", entry)
            report["cases"].append(entry)
            save_json(output / "report.json", report)
        if digest(raw.EXE) != report["native_sha256"] or digest(finished.TARGET) != report["target_sha256"]:
            raise ValueError("Producer or tone target changed during evaluation")
        report["status"] = ("complete_with_unsupported" if any(
            c.get("status") == "unsupported" for c in report["cases"]) else "complete")
    except Exception as error:
        report.update(status="failed", failure={"type": type(error).__name__, "message": str(error)})
        LOG.exception("Frozen-look review failed")
        raise
    finally:
        report["seconds"] = time.perf_counter() - started
        save_json(output / "report.json", report)


def inventory(output, root):
    """Embedded camera previews choose subjects only; they never enter emulation."""
    import rawpy
    from PIL import Image, ImageDraw, ImageOps

    output = research_storage.validate_output(REPO, output)
    sources = sorted(p for p in root.iterdir() if p.suffix.lower() in
        (".nef", ".arw", ".cr2", ".cr3", ".rw2", ".raf", ".orf"))
    if not sources:
        raise ValueError("No RAW files found for subject inventory")
    sheet = Image.new("RGB", (960, ((len(sources) + 3)//4) * 190), "#181818")
    draw, rows = ImageDraw.Draw(sheet), []
    for i, source in enumerate(sources):
        x, y = (i % 4)*240, (i//4)*190
        row = {"index": i, "source": str(source)}
        try:
            with rawpy.imread(str(source)) as capture:
                thumb = capture.extract_thumb()
                image = (Image.open(io.BytesIO(thumb.data)) if thumb.format == rawpy.ThumbFormat.JPEG
                    else Image.fromarray(thumb.data))
                image = ImageOps.exif_transpose(image).convert("RGB")
                image.thumbnail((236, 156))
                sheet.paste(image, (x, y))
                row.update(raw_size=[capture.sizes.width, capture.sizes.height], flip=capture.sizes.flip)
        except (rawpy.LibRawError, OSError, ValueError) as error:
            row["unavailable"] = str(error)
        draw.text((x+2, y+158), f"{i}: {source.name[:28]}", fill="white")
        rows.append(row)
    output.mkdir()
    sheet.save(output / "subjects.jpg", quality=85)
    save_json(output / "report.json", {"schema": "dfee.raw-subject-inventory.v1", "sources": rows,
        "pixels": "embedded camera previews, NOT scene pipeline or film output"})


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--corpus", type=Path)
    parser.add_argument("--qualification", type=Path)
    parser.add_argument("--reuse-completed", type=Path, help="Read-only reuse of verified completed cases from an earlier review")
    parser.add_argument("--inventory", type=Path, help="Read embedded RAW previews to choose review subjects")
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    if args.inventory is not None:
        if args.corpus is not None or args.qualification is not None or args.reuse_completed is not None:
            parser.error("Inventory and film review are separate modes")
        inventory(args.output, args.inventory)
    elif args.corpus is None or args.qualification is None:
        parser.error("Film review requires --corpus and --qualification")
    else:
        run(args.output, args.corpus, args.qualification, args.reuse_completed)
