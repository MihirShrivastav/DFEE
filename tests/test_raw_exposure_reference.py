"""Exposure observation logic, including intentionally uncalibrated/uncertain inputs."""

import argparse
import copy
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools import raw_exposure_reference as audit


def fixture():
    level = {"black": 0, "maximum": 4000, "data_maximum": 3999,
             "cblack_prefix": [0] * 6, "pre_mul": [1] * 4}
    observation = {
        "schema": "dfee.raw-normalization-observation.v1",
        "stages": {name: copy.deepcopy(level) for name in
                   ("after_unpack", "before_scale_colors", "after_scale_colors", "after_process")},
        "capture": {"iso": 100, "shutter_seconds": 1 / 125, "aperture_fnumber": 4},
        "dng_baseline_exposure_present": False, "dng_baseline_exposure_ev": None,
        "filters": 9, "is_sraw": False}
    decode = {"libraw_version": "0.22.1-Release", "normalization_audit": observation,
              "decoded_maximum_codes": [2, 3, 4], "source_wb_already_applied": False,
              "settings": {"no_auto_bright": 1, "no_auto_scale": 0, "highlight": 0,
                           "output_color": 0, "use_camera_wb": 0, "use_auto_wb": 0,
                           "half_size": False, "gamma": [1, 1], "user_multipliers": [1] * 4,
                           "adjust_maximum_thr": .75}}
    return {"schema": "dfee.raw-exposure-input.v1", "status": "complete", "reports_only": True,
            "image_artifacts_written": False, "full_width": 100, "full_height": 80,
            "source": "source.raw", "camera_float32_fnv1a64": "1234", "full_camera_mean_rgb": [.1] * 3,
            "camera_to_prophoto_d50": [1.5, 0, 0, 0, 1, 0, 0, 0, 2],
            "technical_full_resolution": {"minimum": 0, "maximum": 2},
            "technical_context": {"camera": {"model": "synthetic"}, "camera_white_applied": [.6, 1, .5],
                                  "baseline_exposure_applied": False, "explicit_exposure_ev": 0,
                                  "decode": decode}}


class ExposureTests(unittest.TestCase):
    def setUp(self):
        self.data = fixture()
        self.decode = self.data["technical_context"]["decode"]
        self.observation = self.decode["normalization_audit"]

    def test_normalization_and_exif_not_physical_calibration(self):
        result = audit.summarize(self.data)
        self.assertEqual(result["scale_denominator_code_units"], 4000)
        self.assertEqual(result["derived_code_to_camera_unit_gains"], [1 / 4000] * 4)
        self.assertAlmostEqual(result["capture_ev100_from_settings_only"], 10.96578428466)
        self.assertFalse(result["capture_ev100_is_scene_luminance_or_film_exposure"])
        self.assertFalse(result["automatic_brightness_fitting"])
        self.assertFalse(result["highlight_reconstruction"])

    def test_unused_fourth_multiplier_zero_before_scale_is_valid(self):
        self.observation["stages"]["after_unpack"]["pre_mul"][3] = 0
        self.observation["stages"]["before_scale_colors"]["pre_mul"][3] = 0
        audit.summarize(self.data)
        self.observation["stages"]["after_scale_colors"]["pre_mul"][3] = 0
        self.observation["stages"]["after_process"]["pre_mul"][3] = 0
        with self.assertRaises(ValueError):
            audit.summarize(self.data)

    def test_mapped_ceiling_is_not_a_measured_neutral(self):
        result = audit.summarize(self.data)
        self.assertEqual(result["equal_decoded_camera_one_maps_to_prophoto"], [1.5, 1, 2])
        self.assertFalse(result["equal_decoded_camera_one_is_a_measured_neutral"])

    def test_black_subtraction_denominator_verified(self):
        self.observation["stages"]["before_scale_colors"].update(black=100, maximum=4100)
        audit.summarize(self.data)
        self.observation["stages"]["before_scale_colors"]["maximum"] = 4101
        with self.assertRaises(ValueError):
            audit.summarize(self.data)

    def test_invalid_capture_is_unknown_not_an_exposure_guess(self):
        for value in (0, -1, float("nan"), float("inf"), None):
            self.observation["capture"]["iso"] = value
            result = audit.summarize(self.data)
            self.assertIsNone(result["capture_ev100_from_settings_only"])

    def test_dng_offset_is_recorded_but_not_implicitly_applied(self):
        self.observation.update(dng_baseline_exposure_present=True, dng_baseline_exposure_ev=.75)
        result = audit.summarize(self.data)
        self.assertEqual(result["dng_baseline_exposure_ev"], .75)
        self.assertFalse(result["dng_baseline_exposure_applied"])
        self.observation["dng_baseline_exposure_ev"] = float("nan")
        with self.assertRaises(ValueError):
            audit.summarize(self.data)

    def test_uncertainty_warning_for_sraw_and_source_wb(self):
        self.observation.update(is_sraw=True, filters=0)
        self.decode["source_wb_already_applied"] = True
        warnings = " ".join(audit.summarize(self.data)["warnings"])
        self.assertIn("Non-mosaic", warnings)
        self.assertIn("already applied", warnings)

    def test_unqualified_versions_and_settings_fail(self):
        for key, value in (("no_auto_scale", 1), ("adjust_maximum_thr", 0), ("gamma", [2.2, 1])):
            data = fixture()
            data["technical_context"]["decode"]["settings"][key] = value
            with self.assertRaises(ValueError):
                audit.summarize(data)
        self.decode["libraw_version"] = "0.23.0"
        with self.assertRaises(ValueError):
            audit.summarize(self.data)

    def test_missing_callback_and_bad_counts_rejected(self):
        for value in (-1, 9000, .5, float("nan")):
            data = fixture()
            data["technical_context"]["decode"]["decoded_maximum_codes"][0] = value
            with self.assertRaises(ValueError):
                audit.summarize(data)
        del self.observation["stages"]["before_scale_colors"]
        with self.assertRaises(KeyError):
            audit.summarize(self.data)

    def test_observation_invariance_and_input_immutability(self):
        original = copy.deepcopy(self.data)
        control = copy.deepcopy(self.data)
        del control["technical_context"]["decode"]["normalization_audit"]
        audit.compare_observation(control, self.data)
        self.assertEqual(self.data, original)
        for key, value in (("camera_float32_fnv1a64", "changed"), ("full_width", 99),
                           ("technical_full_resolution", {"maximum": 3})):
            changed = copy.deepcopy(self.data)
            changed[key] = value
            with self.assertRaises(ValueError):
                audit.compare_observation(control, changed)

    def test_run_failure_checkpoints_and_existing_output_rejected(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            raw = root / "source.raw"
            raw.touch()
            adapter = root / "adapter.exe"
            adapter.touch()
            output = root / "output"
            args = argparse.Namespace(output=output, raw=raw, adapter=adapter)
            with mock.patch.object(audit.research_storage, "validate_output", return_value=output), \
                    mock.patch.object(audit.subprocess, "run", side_effect=OSError("test failure")):
                with self.assertRaises(OSError):
                    audit.run(args)
            self.assertEqual(json.loads((output / "report.json").read_text())["status"], "failed")
            with self.assertRaises(ValueError):
                audit.research_storage.validate_output(root, root / "test-outputs")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if args.output.exists():
        raise SystemExit("Output must be new")
    args.output.mkdir()
    result = unittest.TextTestRunner(verbosity=2).run(unittest.defaultTestLoader.loadTestsFromTestCase(ExposureTests))
    audit.save_json(args.output / "report.json", {"schema": "dfee.raw-exposure-tests.v1", "tests": result.testsRun,
        "failures": len(result.failures), "errors": len(result.errors), "passed": result.wasSuccessful()})
    raise SystemExit(not result.wasSuccessful())
