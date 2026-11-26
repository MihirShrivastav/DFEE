"""Established gamut algorithms are technical policies, not repaired scene truth."""

import unittest

import numpy as np

from tools import film_gamut_reference as gamut
from tools import optical_material_reference as material
from tools import optical_readout_reference as optical


class FilmGamutTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.gamut = gamut.GamutRuntime(optical.OpticalRuntime())
        cls.mapper = material.MappingRuntime()

    def test_strict_identity_and_black(self):
        scene = np.array([[.184]*3, [0.]*3, [.1, .2, .3], [-1.]*3])
        before = scene.copy()
        prepared = self.gamut.prepare(scene, self.mapper)
        np.testing.assert_array_equal(prepared.scene, before)
        np.testing.assert_array_equal(scene, before)
        self.assertFalse(prepared.remapped.any())
        np.testing.assert_array_equal(prepared.original_status, prepared.prepared_status)
        compressed = self.gamut.prepare(scene, self.mapper, policy="xy")
        np.testing.assert_array_equal(compressed.scene[1], np.zeros(3))
        np.testing.assert_array_equal(compressed.scene[-1], scene[-1])
        self.assertNotEqual(compressed.prepared_status[-1], "supported_lookup_domain")

    def test_input_luminance_scaling_and_locality(self):
        scene = np.array([[.184]*3, [.1, .2, .8], [1., .001, .001], [-.01, .03, .2]])
        before = scene.copy()
        a = self.gamut.prepare(scene, self.mapper, policy="xy")
        b = self.gamut.prepare(scene*4, self.mapper, policy="xy")
        np.testing.assert_allclose(b.scene, a.scene*4, atol=2e-14)
        np.testing.assert_array_equal(scene, before)
        old_y = self.gamut.adapted_xyz(scene, self.mapper, "D55")[:, 1]
        new_y = self.gamut.adapted_xyz(a.scene, self.mapper, "D55")[:, 1]
        np.testing.assert_allclose(old_y, new_y, atol=1e-13)
        np.testing.assert_allclose(a.scene[0], scene[0], atol=2e-14)
        np.testing.assert_allclose(self.gamut.prepare(scene[1:2], self.mapper, policy="xy").scene[0],
                                   a.scene[1], atol=2e-14)
        self.assertTrue(a.remapped[1:].any())

    def test_original_xy_body_and_continuity(self):
        white = self.mapper.upstream["_illuminant_to_xy"]("D55")
        xy = np.column_stack([np.linspace(white[0], .85, 2001), np.full(2001, white[1])])
        actual = self.gamut.namespace["compress_xy_radial"](xy, white, threshold=0., limit=1., power=6.)
        direction = xy-white
        length = np.linalg.norm(direction, axis=1)
        unit = direction[1:]/length[1:, None]
        boundary = self.gamut.namespace["_ray_polygon_distance"](
            white, unit, self.gamut.namespace["spectral_locus_xy"]())
        normalized = length[1:]/boundary
        expected = white+unit*(normalized/(1+normalized**6)**(1/6)*boundary)[:, None]
        np.testing.assert_allclose(actual[1:], expected, atol=2e-14)
        np.testing.assert_array_equal(actual[0], white)
        self.assertLess(float(np.max(np.linalg.norm(np.diff(actual, axis=0), axis=1))), .001)

    def test_output_black_neutral_single_encoding_and_no_mutation(self):
        white = optical.baseline.SRGB_TO_PCS @ np.ones(3)
        xyz = np.array([0., .18, .5, 1., 4.])[:, None]*white
        before = xyz.copy()
        mapped, stats = self.gamut.output_rgb(xyz, "oklch", True)
        np.testing.assert_array_equal(xyz, before)
        np.testing.assert_array_equal(mapped[0], np.zeros(3))
        # Colour's rounded sRGB matrices and nonzero OkLab D65 chromatic axes
        # are amplified by the optional upstream HDR lightness remap. Bound
        # visible neutral error to one code value, not an exact-neutral claim.
        self.assertLess(float(np.max(np.ptp(self.gamut.encode(mapped), axis=1))), 1/255)
        self.assertEqual(stats["residual_below_minus_1e_5"], 0)
        self.assertEqual(stats["residual_above_one_plus_1e_5"], 0)
        encoded = self.gamut.encode(np.full((1, 3), .18))
        np.testing.assert_allclose(encoded, .4613561295, atol=1e-9)

    def test_output_unclipped_and_display_policy_explicit(self):
        xyz = np.array([[.1, .1, .8], [.3, .15, .01], [.01, .1, .01]])
        raw, raw_stats = self.gamut.output_rgb(xyz)
        mapped, stats = self.gamut.output_rgb(xyz, "oklch", True)
        self.assertGreater(raw_stats["input_negative_components"], 0)
        self.assertGreater(stats["mapping_max_abs_change"], 0)
        self.assertEqual(stats["residual_below_minus_1e_5"], 0)
        self.assertEqual(stats["residual_above_one_plus_1e_5"], 0)
        np.testing.assert_allclose(self.gamut.output_rgb(xyz[:1], "oklch", True)[0][0], mapped[0], atol=1e-14)
        self.assertTrue(np.isfinite(raw).all())

    def test_invalid_policies_and_data(self):
        for policy in ("auto", None):
            with self.assertRaises(ValueError):
                self.gamut.prepare(np.ones((1, 3)), self.mapper, policy=policy)
            with self.assertRaises(ValueError):
                self.gamut.output_rgb(np.ones((1, 3)), policy)
        for values in (np.ones(3), np.empty((0, 3)), np.full((1, 3), np.nan)):
            with self.assertRaises(ValueError):
                self.gamut.output_rgb(values)
        with self.assertRaises(ValueError):
            self.gamut.output_rgb(np.ones((1, 3)), "clip", True)

    def test_output_hue_wrap_table_is_periodic(self):
        table = self.gamut.namespace["_get_output_c_max_table"]("oklch", "sRGB")
        hue = np.array([-np.pi, np.pi, -np.pi+1e-8, np.pi+1e-8])
        maximum = self.gamut.namespace["_c_max_lookup"](np.full(4, .5), hue, *table)
        np.testing.assert_allclose(maximum[[0, 2]], maximum[[1, 3]], atol=1e-14)


if __name__ == "__main__":
    unittest.main()
