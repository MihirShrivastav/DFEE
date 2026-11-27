import copy
from pathlib import Path
import unittest
from unittest.mock import patch

from tools import depth_readout_reference as runner


class DepthReadoutTests(unittest.TestCase):
    def controls(self):
        profile = {"id": "authored:curve01-standard.v2", "tone_ev_curve": [[0, .1]],
                   "zones_shadow_mid_highlight": [{"hue_lightness_ev": [-.4, -.2], "gain": 1.2}]}
        sample = {s: [1, 2, 3] for s in ("input", "exposed", "toned", "chroma_mapped", "density_mapped")}
        sample["proxy_xy"] = [0, 0]
        records = {"full": {"profile": profile, "sample_traces": [sample]}}
        for key, amplitude in (("zero", 0.), ("half", .5)):
            record = copy.deepcopy(records["full"])
            record["profile"]["id"] = f"authored:depth02-{key}.v1"
            record["profile"]["zones_shadow_mid_highlight"][0]["hue_lightness_ev"] = [-.4 * amplitude, -.2 * amplitude]
            records[key] = record
        return records

    def test_fixed_arms_reuse_materials_without_early_exposure_changes(self):
        self.assertEqual(len(runner.ARMS), 6)
        self.assertEqual([a[1] for a in runner.ARMS], ["full", "full", "full", "zero", "half", "half"])
        self.assertEqual([a[2] for a in runner.ARMS], [0., .5, 1., 0., 0., .5])

    def test_ablation_only_changes_declared_depth_controls(self):
        runner.verify_profiles(self.controls())
        records = self.controls()
        records["half"]["profile"]["zones_shadow_mid_highlight"][0]["gain"] = 1.3
        with self.assertRaisesRegex(ValueError, "unrelated"):
            runner.verify_profiles(records)

    def test_upstream_changes_and_disabled_depth_failure_rejected(self):
        for stage in ("exposed", "toned", "chroma_mapped", "density_mapped"):
            records = self.controls()
            records["zero"]["sample_traces"][0][stage] = [9, 2, 3]
            with self.assertRaises(ValueError):
                runner.verify_profiles(records)

    def test_crop_controls_have_no_serialized_point_traces(self):
        records = self.controls()
        for record in records.values():
            del record["sample_traces"]
        runner.verify_profiles(records)

    def test_finished_tone_preserves_palette_and_requires_qualification(self):
        import json
        records = self.controls()
        target = json.loads(runner.finished.TARGET.read_text())
        records["candidate"] = copy.deepcopy(records["full"])
        records["candidate"]["profile"].update(id=target["proposal"]["id"],tone_ev_curve=target["proposal"]["knots"])
        for record in records.values():
            record.pop("sample_traces",None)
        runner.verify_profiles(records,"finished-tone")
        records["candidate"]["profile"]["zones_shadow_mid_highlight"][0]["gain"] += .1
        with self.assertRaisesRegex(ValueError,"palette/depth"):
            runner.verify_profiles(records,"finished-tone")
        with self.assertRaisesRegex(ValueError,"requires completed"):
            runner.run(Path("unused"),[],experiment="finished-tone")

    def test_no_empty_or_duplicate_inputs(self):
        with patch.object(runner.research_storage, "validate_output") as output:
            for references in ([], [Path("x"), Path("x")]):
                with self.assertRaises(ValueError):
                    runner.run(Path("unused"), references)
            output.assert_not_called()


if __name__ == "__main__":
    unittest.main()
