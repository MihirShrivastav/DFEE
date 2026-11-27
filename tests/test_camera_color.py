import colorsys
from types import SimpleNamespace
import unittest
from unittest import mock

import cv2
import numpy as np

from tools import camera_color as color
from tools import raw_baseline_reference as baseline


def table(h=4, s=3, v=1, encoding=0, shift=0., saturation=1., value=1.):
    field = np.empty((v,h,s,3))
    field[:] = [shift,saturation,value]
    return color.HueSatMap((h,s,v), encoding, field)


class CameraColorTests(unittest.TestCase):
    def test_profile_is_parsed_from_the_hash_verified_byte_snapshot(self):
        context = {"profile":{"source_file":"not-opened-twice.dcp","source_bytes":3,
            "source_fnv1a64":"e71fa2190541574b"},"calibration_weight_first":1.}
        with mock.patch.object(color.Path,"read_bytes",return_value=b"abc") as read:
            with mock.patch.object(color.tifffile,"TiffFile") as reader:
                reader.return_value.__enter__.return_value.pages = [SimpleNamespace(tags={})]
                maps, provenance = color.read_profile(context)
                self.assertEqual(reader.call_args.args[0].getvalue(),b"abc")
                self.assertEqual(maps,[None,None])
                self.assertEqual(provenance["sha256"],color.hashlib.sha256(b"abc").hexdigest())
            read.assert_called_once()

    @staticmethod
    def context():
        white = np.array([.3457/.3585, 1., (1-.3457-.3585)/.3585])
        return {"profile": {"color1": np.diag(1/white).tolist(), "has_color2": False},
            "calibration_weight_first": 1., "inferred_white_xy": [.3457,.3585],
            "camera_to_working_matrix": np.eye(3).tolist()}

    def test_inverse_matches_independent_xyz_camera_control(self):
        context = self.context()
        source = np.array([[[-.4,.2,4.],[0,0,0],[.2,.7,.1]]])
        before = source.copy()
        corrected, report = color.inverse_color_matrix(source,context)
        d50 = np.array([.3457/.3585, 1., (1-.3457-.3585)/.3585])
        expected_matrix = np.linalg.solve(baseline.PROPHOTO_TO_PCS, np.diag(d50))
        np.testing.assert_allclose(corrected,source @ expected_matrix.T,atol=1e-14)
        np.testing.assert_array_equal(source,before)
        np.testing.assert_array_equal(corrected[0,1],[0,0,0])
        self.assertLess(corrected.min(),0)
        self.assertGreater(corrected.max(),1)
        self.assertFalse(report["clipping_applied"])
        self.assertFalse(report["analysis_reuse_allowed"])
        self.assertTrue(report["requires_fresh_analysis_before_film"])
        self.assertEqual(report["source_pixel_sha256"],baseline.array_sha256(source))
        self.assertEqual(report["corrected_pixel_sha256"],baseline.array_sha256(corrected))

    def test_declared_source_exposure_is_preserved_not_undone(self):
        context = self.context()
        source = np.array([[[.2,.4,.7]]])
        before,_ = color.inverse_color_matrix(source,context)
        context["explicit_exposure_ev"] = 2.
        context["explicit_exposure_gain"] = 4.
        context["camera_to_working_matrix"] = (np.eye(3)*4).tolist()
        after, report = color.inverse_color_matrix(source*4,context)
        np.testing.assert_allclose(after,before*4,atol=1e-14)
        self.assertEqual(report["source_exposure_ev_preserved"],2.)
        context["explicit_exposure_gain"] = 2.
        with self.assertRaises(ValueError):
            color.inverse_color_matrix(source,context)

    def test_inverse_exposure_superposition_and_round_trip(self):
        context = self.context()
        rng = np.random.default_rng(3)
        a,b = rng.normal(size=(2,8,9,3))
        first, report = color.inverse_color_matrix(a,context)
        second,_ = color.inverse_color_matrix(b,context)
        combined,_ = color.inverse_color_matrix(a+b,context)
        np.testing.assert_allclose(combined, first+second, atol=2e-14)
        for ev in (-8,0,8):
            scaled,_ = color.inverse_color_matrix(a*2.**ev,context)
            np.testing.assert_allclose(scaled, first*2.**ev, atol=2e-12)
        matrix = np.array(report["technical_to_corrected_matrix"])
        np.testing.assert_allclose(first @ np.linalg.inv(matrix).T,a,atol=1e-14)

    def test_inverse_is_independent_of_adobe_creative_settings(self):
        context = self.context()
        source = np.array([[[.2,.4,.7]]])
        before,_ = color.inverse_color_matrix(source,context)
        context["profile"].update(tone_curve=[0,1,1,0],look=[999],hue_sat1=[999],baseline_exposure_offset=12)
        context["baseline_exposure_applied"] = False
        after,_ = color.inverse_color_matrix(source,context)
        np.testing.assert_array_equal(before,after)

    def test_linear_camera_stage_commutes_with_area_reduction(self):
        context = self.context()
        source = np.random.default_rng(5).normal(size=(29,43,3))
        corrected,_ = color.inverse_color_matrix(source,context)
        before = cv2.resize(corrected,(7,5),interpolation=cv2.INTER_AREA)
        after,_ = color.inverse_color_matrix(cv2.resize(source,(7,5),interpolation=cv2.INTER_AREA),context)
        np.testing.assert_allclose(before,after,atol=1e-12)

    def test_unrelated_image_content_cannot_retune_a_pixel(self):
        source = np.ones((4,6,3))*.2
        first,_ = color.inverse_color_matrix(source,self.context())
        source[1:,:,:] = [100,-2,30]
        second,_ = color.inverse_color_matrix(source,self.context())
        np.testing.assert_array_equal(first[0],second[0])

    def test_identity_preserves_exact_neutral_black_and_bounded_colors(self):
        pixels = np.array([[[0,0,0],[.18,.18,.18],[1,1,1],[.13,.7,.26]]])
        before = pixels.copy()
        result, report = color.bounded_hue_sat(pixels, [table(),None], .2)
        np.testing.assert_allclose(result, pixels, atol=3e-7)
        np.testing.assert_array_equal(result[0,:3], pixels[0,:3].astype(np.float32))
        np.testing.assert_array_equal(pixels, before)
        self.assertEqual(report["value_ceiling_pixels"], 0)

    def test_scalar_colorsys_oracle_and_dual_illuminant_interpolation(self):
        rng = np.random.default_rng(17)
        source = rng.uniform(.02,.7,(1,200,3))
        result, _ = color.bounded_hue_sat(source, [table(shift=30,saturation=1.1,value=1.2),
            table(shift=-5,saturation=.9,value=.8)], .25)
        expected = []
        for pixel in source[0]:
            h,s,v = colorsys.rgb_to_hsv(*pixel)
            expected.append(colorsys.hsv_to_rgb((h+3.75/360)%1, s*.95, v*.9))
        np.testing.assert_allclose(result[0], expected, atol=5e-7)

    def test_saturation_and_value_clamps_are_reported_not_hidden(self):
        source = np.array([[[.9,.2,.1]]])
        result, report = color.bounded_hue_sat(source,[table(saturation=2,value=2),None],1.)
        self.assertEqual(report["saturation_ceiling_pixels"], 1)
        self.assertEqual(report["value_ceiling_pixels"], 1)
        self.assertEqual(float(result.max()),1.)
        self.assertFalse(report["scene_referred_qualified"])

    def test_signed_hdr_not_claimed_preserved_by_bounded_dcp(self):
        source = np.array([[[-.1,.3,2.],[0,0,0]]])
        result, report = color.bounded_hue_sat(source,[None,None],0.)
        self.assertEqual(report["input_negative_channels_clipped"],1)
        self.assertEqual(report["input_above_one_channels_clipped"],1)
        self.assertGreaterEqual(result.min(),0)
        self.assertLessEqual(result.max(),1)

    def test_single_hue_dimension_is_constant_and_periodic_wrap_is_continuous(self):
        single = table(h=1,shift=15)
        hsv = np.array([[0,.5,.3],[.99999,.5,.3]])
        np.testing.assert_array_equal(single.sample(hsv), [[15,1,1],[15,1,1]])
        field = table().values.copy()
        field[0,:, :,0] = np.arange(4)[:,None]*2
        lookup = color.HueSatMap((4,3,1),0,field)
        at = lookup.sample(np.array([[0,.3,.5],[1,.3,.5],[.875,.3,.5]]))
        np.testing.assert_allclose(at[:,0],[0,0,3], atol=1e-12)

    def test_value_dependent_table_and_srgb_indexing(self):
        for encoding in (0,1):
            field = table(v=2,encoding=encoding).values.copy()
            field[0,...,1] = .5
            field[1,...,1] = 1
            lookup = color.HueSatMap((4,3,2), encoding, field)
            value = .25
            indexed = 1.055*value**(1/2.4)-.055 if encoding else value
            self.assertAlmostEqual(lookup.sample(np.array([[.3,.5,value]]))[0,1], .5+.5*indexed)
            result, report = color.bounded_hue_sat(np.array([[[value,.1,.05]]]),[lookup,None],1.)
            self.assertTrue(report["value_dependent"])
            self.assertTrue(np.isfinite(result).all())

    def test_table_is_owned_and_read_only(self):
        source = np.ones((1,4,3,3))
        lookup = color.HueSatMap((4,3,1),0,source)
        source[:] = 8
        self.assertEqual(lookup.values.max(),1)
        with self.assertRaises(ValueError):
            lookup.values[0,0,0,0] = 2

    def test_malformed_controls_and_tables_fail(self):
        for dims, encoding, data in (((0,3,1),0,[]),((4,3,1),2,np.ones(36)),
                ((4,3,1),0,np.full(36,np.nan)), ((4,3,1),0,np.full(36,-1.))):
            with self.assertRaises(ValueError):
                color.HueSatMap(dims,encoding,np.asarray(data))
        for weight in (-1,np.inf,np.nan,2):
            with self.assertRaises(ValueError):
                color.bounded_hue_sat(np.zeros((1,1,3)),[None,None],weight)


if __name__ == "__main__":
    unittest.main()
