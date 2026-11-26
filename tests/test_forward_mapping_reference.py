"""Strict domain checks and intact upstream JIT interpolation regression tests."""

import unittest

import numpy as np

from tools import forward_mapping_reference as reference


class MappingDomainTests(unittest.TestCase):
    def test_zero_signed_hdr_and_unreliable_inputs(self):
        values = np.array([[0, 0, 0], [.2, .3, .1], [20, 30, 10],
                           [.2, -.1, .1], [1e-15]*3, [-.01, .3, .1]])
        status, counts = reference.domain_status(values)
        self.assertEqual(status.tolist(), ["zero", "supported_lookup_domain",
                         "supported_lookup_domain", "nonpositive_y", "intensity_floor", "lookup_coordinate_bounded"])
        self.assertEqual(counts["negative_xyz_samples"], 2)

    def test_nonfinite_and_malformed_inputs_rejected(self):
        for values in ([1, 2, 3], [[1, 2]], [[0, float("nan"), 1]], [[0, 1, float("inf")]]):
            with self.subTest(values=values), self.assertRaises(ValueError):
                reference.domain_status(values)

    def test_error_summary_does_not_hide_nonpositive_predictions(self):
        result = reference.summarize_error(np.array([[0., -1., 1.]]), np.ones((1, 3)), 1e-8)
        self.assertEqual(result["nonpositive_predictions"], 2)
        self.assertEqual(result["excluded_target_records"], 0)


class UpstreamJitTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.upstream, cls.fast, _ = reference.load_reference()

    def test_compiled_interpolation_matches_original_python_body(self):
        rng = np.random.default_rng(13)
        table = rng.uniform(.1, 2, (8, 8, 3))
        coordinates = rng.uniform(0, 1, (12, 1, 2))
        compiled = self.fast._apply_lut_cubic_2d(table, coordinates)
        original = self.fast._apply_lut_cubic_2d.py_func(table, coordinates)
        np.testing.assert_allclose(compiled, original, rtol=1e-13, atol=1e-13)
        self.assertTrue(self.fast._apply_lut_cubic_2d.nopython_signatures)

    def test_constant_table_remains_constant_at_lookup_boundaries(self):
        table = np.broadcast_to([.2, .5, 1.3], (8, 8, 3)).copy()
        coordinates = np.array([[[0., 0.]], [[1., 1.]], [[0., 1.]], [[.5, .5]]])
        actual = self.fast.apply_lut_cubic_2d(table, coordinates)
        np.testing.assert_allclose(actual, np.broadcast_to([.2, .5, 1.3], actual.shape), atol=1e-13)


if __name__ == "__main__":
    unittest.main()
