import json
import subprocess
import unittest
from unittest.mock import patch

import numpy as np

from tools import float_demosaic_reference as reference


class FloatDemosaicContractTests(unittest.TestCase):
    def test_four_exact_cfa_phases(self):
        for phase, tile in reference.PHASES.items():
            field = reference.colors((5, 7), phase)
            np.testing.assert_array_equal(field[:2, :2], tile)
            np.testing.assert_array_equal(field[2:4, 2:4], tile)
        with self.assertRaises(ValueError):
            reference.colors((32, 32), "XTRANS")

    def test_source_fingerprint(self):
        self.assertEqual(reference.fnv(b"hello"), "a430d84680aabd0b")

    @unittest.skipUnless((reference.VENDOR / "demosaic-manifest.json").is_file(), "Prepare pinned source cache first")
    def test_pinned_extraction_and_safe_cache_names(self):
        sources = {name.rsplit("/", 1)[-1]: (reference.VENDOR / reference.SOURCE_NAMES[name]).read_bytes().decode()
                   for name in reference.SOURCES}
        self.assertEqual(reference.sha(reference.extract(sources)), reference.EXTRACTED_SHA256)
        generated = reference.extract(sources).decode()
        self.assertIn("static void pre_median_b", generated)
        self.assertIn("static void demosaic_ppg", generated)
        self.assertIn("static void rcd_demosaic", generated)
        self.assertIn("#define DT_RCD_TILESIZE 112", generated)
        self.assertNotIn("process_rcd_cl", generated)
        self.assertNotEqual(reference.SOURCE_NAMES["src/common/math.h"], "math.h")

    def test_invalid_inputs_do_not_launch_worker(self):
        with patch.object(reference.subprocess, "run") as runner:
            fields = (np.zeros((31, 32)), np.zeros((2049, 32)), np.zeros((32, 32, 3)),
                      np.full((32, 32), -1), np.full((32, 32), 65),
                      np.full((32, 32), np.nan), np.full((32, 32), np.inf))
            for field in fields:
                with self.assertRaises(ValueError):
                    reference.run_kernel(field)
            for scale in (0, .1, 9, float("nan"), float("inf"), True):
                with self.assertRaises(ValueError):
                    reference.run_kernel(np.zeros((32, 32)), scale=scale)
            for controls in ({"phase": "XTRANS"}, {"poison": 1}, {"fail_allocation": -1}, {"fail_allocation": True}):
                with self.assertRaises(ValueError):
                    reference.run_kernel(np.zeros((32, 32)), **controls)
            runner.assert_not_called()

    def test_protocol_rejects_length_and_provenance_mismatch(self):
        field = np.zeros((32, 32), dtype="<f4")
        trace = {"protocol": reference.PROTOCOL, "source_unchanged": True, "buffer_guards_intact": True,
                 "source_fnv1a64": reference.fnv(field.tobytes()), "width": 32, "height": 32,
                 "phase": "RGGB", "scale": 1, "scratch_poison": True}
        payload = np.zeros((32, 32, 3), dtype="<f4").tobytes()
        for key, bad in (("protocol", "wrong"), ("source_unchanged", False), ("buffer_guards_intact", False),
                         ("source_fnv1a64", "wrong"), ("width", 33), ("phase", "BGGR"), ("scale", 2),
                         ("scratch_poison", False)):
            altered = dict(trace, **{key: bad})
            result = subprocess.CompletedProcess([], 0, payload, json.dumps(altered).encode())
            with patch.object(reference.subprocess, "run", return_value=result):
                with self.assertRaises(ValueError):
                    reference.run_kernel(field)
        result = subprocess.CompletedProcess([], 0, b"short", json.dumps(trace).encode())
        with patch.object(reference.subprocess, "run", return_value=result):
            with self.assertRaises(ValueError):
                reference.run_kernel(field)


@unittest.skipUnless(reference.EXE.is_file(), "Build pinned isolated float demosaic worker first")
class FloatDemosaicNativeTests(unittest.TestCase):
    def test_above_one_and_observed_sites_all_phases(self):
        truth = np.broadcast_to(np.array([2, 4, 16], np.float32), (113, 117, 3))
        for phase in reference.PHASES:
            cfa = reference.colors(truth.shape[:2], phase)
            field = np.take_along_axis(truth, cfa[..., None], axis=2)[..., 0]
            original = field.copy()
            rgb, trace = reference.run_kernel(field, phase)
            np.testing.assert_allclose(rgb, truth, atol=3e-5)
            np.testing.assert_array_equal(field, original)
            self.assertEqual(reference.metrics(rgb, field, phase)["observed_site_max_error"], 0)
            self.assertEqual(trace["scratch_allocations"], 6)

    def test_exact_black_and_non_binary_scale(self):
        rgb, _ = reference.run_kernel(np.zeros((33, 35), np.float32), scale=1.3)
        self.assertEqual(np.count_nonzero(rgb), 0)

    def test_native_payload_and_controls_rejected(self):
        command = [str(reference.EXE), reference.PROTOCOL, "32", "32", "RGGB", "1", "1", "0"]
        for payload in (b"", b"short", b"\0" * (32*32*4+4),
                        np.full((32, 32), np.nan, np.float32).tobytes(),
                        np.full((32, 32), -1, np.float32).tobytes(),
                        np.full((32, 32), 65, np.float32).tobytes()):
            result = subprocess.run(command, input=payload, capture_output=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(result.stdout, b"")
        for index, value in ((1, "v0"), (2, "31"), (3, "2049"), (4, "XTRANS"),
                             (5, "nan"), (5, "0"), (6, "2"), (7, "-1")):
            altered = command.copy()
            altered[index] = value
            result = subprocess.run(altered, input=np.zeros((32, 32), np.float32).tobytes(), capture_output=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(result.stdout, b"")

    def test_all_six_scratch_allocations_fail_closed(self):
        field = np.ones((96, 96), np.float32)
        for index in range(1, 7):
            with self.assertRaises(subprocess.CalledProcessError) as context:
                reference.run_kernel(field, fail_allocation=index)
            self.assertEqual(context.exception.returncode, 1)
            self.assertEqual(context.exception.stdout, b"")
            self.assertIn(b"authored allocation failure", context.exception.stderr)

    def test_repeatable_fine_texture_across_partial_tiles(self):
        yy, xx = np.indices((203, 205))
        field = (.05 + ((xx*37 + yy*19) % 97) / 97 * 3).astype(np.float32)
        a, _ = reference.run_kernel(field)
        b, _ = reference.run_kernel(field)
        c, _ = reference.run_kernel(field, poison=False)
        np.testing.assert_array_equal(a, b)
        np.testing.assert_array_equal(a, c)


if __name__ == "__main__":
    unittest.main()
