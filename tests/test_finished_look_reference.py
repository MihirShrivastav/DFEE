import copy
import json
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from tools import finished_look_reference as review


class FinishedLookTests(unittest.TestCase):
    def corpus(self, root):
        source = root / "source.nef"
        source.touch()
        return {"schema": "dfee.finished-look-corpus.v1", "cases": [{"id": "test",
            "source": str(source), "coverage": "holdout", "input_ev": 1.,
            "crop_xywh": [10, 20, 192, 192]}]}

    def test_corpus_is_explicit_bounded_and_unique(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            document = self.corpus(root)
            path = root / "corpus.json"
            path.write_text(json.dumps(document))
            self.assertEqual(review.read_corpus(path), document)
            invalid = []
            for key, value in (("id", "../escape"), ("input_ev", float("nan")),
                    ("input_ev", True), ("coverage", "unqualified"),
                    ("crop_xywh", [0, 0, 513, 100]), ("crop_xywh", [-1, 0, 10, 10]),
                    ("source", "relative.nef")):
                changed = copy.deepcopy(document)
                changed["cases"][0][key] = value
                invalid.append(changed)
            changed = copy.deepcopy(document)
            changed["cases"].append(copy.deepcopy(changed["cases"][0]))
            invalid.append(changed)
            for bad in invalid:
                path.write_text(json.dumps(bad))
                with self.assertRaises(ValueError):
                    review.read_corpus(path)

    def records(self):
        profile = {"id": "frozen"}
        records = {}
        for key, recipe, delta in review.VARIANTS:
            records[key] = {"recipe": recipe, "film_ev": 1 + delta, "profile": profile,
                "sample_traces": [{"input": [.25, .5, 1.],
                    "exposed": [v * 2. ** (1 + delta) for v in (.25, .5, 1.)]}]}
        return records, profile

    def test_brackets_change_exposure_not_profile(self):
        records, profile = self.records()
        review.verify_variants(records, profile, 1)
        for field, bad in (("profile", {"id": "retuned"}), ("film_ev", 2), ("recipe", "other")):
            records, profile = self.records()
            records["nominal"][field] = bad
            with self.assertRaises(ValueError):
                review.verify_variants(records, profile, 1)

    def test_mutation_missing_bracket_and_wrong_exposure_are_rejected(self):
        records, profile = self.records()
        records.pop("plus")
        with self.assertRaises(ValueError):
            review.verify_variants(records, profile, 1)
        records, profile = self.records()
        records["plus"]["sample_traces"][0]["exposed"][0] = 100
        with self.assertRaises(ValueError):
            review.verify_variants(records, profile, 1)
        records, profile = self.records()
        records["plus"]["sample_traces"][0]["input"][0] = 1
        records["plus"]["sample_traces"][0]["exposed"][0] = 4
        with self.assertRaises(ValueError):
            review.verify_variants(records, profile, 1)
        for record in records.values():
            record.pop("sample_traces")
        review.verify_variants(records, profile, 1)

    def test_qualification_precedes_any_production(self):
        with patch.object(review, "read_corpus", return_value={"cases": []}), \
                patch.object(review, "qualify", side_effect=ValueError("unqualified")), \
                patch.object(review.raw, "run_case") as producer:
            with self.assertRaisesRegex(ValueError, "unqualified"):
                review.run(Path("unused"), Path("corpus.json"), Path("qualification.json"))
            producer.assert_not_called()

    def test_explicit_unsupported_case_is_reported_without_fallback(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            document = self.corpus(root)
            output = root / "review"
            with patch.object(review, "read_corpus", return_value=document), \
                    patch.object(review, "qualify", return_value={}), \
                    patch.object(review, "digest", return_value="hash"), \
                    patch.object(review.research_storage, "validate_output", return_value=output), \
                    patch.object(review.baseline, "AcesView", return_value=SimpleNamespace(provenance={})), \
                    patch.object(review, "ColorMetrology", return_value=SimpleNamespace(provenance={})), \
                    patch.object(review, "Readout"), \
                    patch.object(review.raw, "run_case", side_effect=review.raw.UnsupportedCase("Missing technical DCP")) as producer:
                review.run(output, root / "corpus.json", root / "qualification.json")
            result = json.loads((output / "report.json").read_text())
            self.assertEqual(result["status"], "complete_with_unsupported")
            self.assertEqual(result["cases"][0]["status"], "unsupported")
            self.assertFalse(result["cases"][0]["fallback_used"])
            self.assertEqual(producer.call_count, 1)

    def test_reuse_requires_matching_case_producer_and_retained_evidence(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            document = self.corpus(root)
            case = document["cases"][0]
            evidence = root / case["id"]
            (evidence / "technical").mkdir(parents=True)
            (evidence / "technical/report.json").write_text("{}")
            for name in ("overview", "crop0"):
                (evidence / f"{name}.png").touch()
            entry = {"id": case["id"], "source_identity": "sha256:hash", "outputs": [{}]*8,
                "pruned_proxies": [], "native_report_sha256": "hash"}
            (evidence / "report.json").write_text(json.dumps(entry))
            previous = {"schema": "dfee.finished-look-review.v1", "status": "failed",
                "profile": {}, "native_sha256": "hash", "view": {}, "target_sha256": "hash",
                "corpus": document, "cases": [entry]}
            path = root / "report.json"
            path.write_text(json.dumps(previous))
            with patch.object(review, "digest", return_value="hash"):
                result = review.reuse_case(path, case, {}, SimpleNamespace(provenance={}))
                self.assertEqual(result["id"], case["id"])
                previous["cases"] = [result]
                second = root / "second.json"
                second.write_text(json.dumps(previous))
                self.assertEqual(review.reuse_case(second, case, {}, SimpleNamespace(provenance={}))["id"], case["id"])
                changed = {**case, "input_ev": 2}
                self.assertIsNone(review.reuse_case(path, changed, {}, SimpleNamespace(provenance={})))
                with self.assertRaises(ValueError):
                    review.reuse_case(path, case, {"retuned": True}, SimpleNamespace(provenance={}))
                (evidence / "overview.png").unlink()
                with self.assertRaises(ValueError):
                    review.reuse_case(path, case, {}, SimpleNamespace(provenance={}))


if __name__ == "__main__":
    unittest.main()
