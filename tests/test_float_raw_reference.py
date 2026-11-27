import subprocess
import copy
import unittest
from unittest.mock import patch

import numpy as np

from tools import float_raw_reference as reference


class FloatRawContractTests(unittest.TestCase):
    def test_camera_route_is_verified_before_processing(self):
        context = {"uses_forward_matrix":False,"camera_color": {
            "schema":"dfee.camera-color-selection.v1","requested":"inverse-color-matrix",
            "applied":"inverse-color-matrix-bradford.v1",
            "application":"direct_camera_to_working_before_analysis",
            "look_tone_or_hue_sat_used":False,"clipping_applied":False}}
        reference.verify_camera_color(context,"inverse-color-matrix")
        for key,value in (("requested","profile-matrix"),("applied","profile-forward-matrix.v1"),
                ("clipping_applied",True),("application","after_analysis")):
            changed = copy.deepcopy(context)
            changed["camera_color"][key] = value
            with self.assertRaises(ValueError):
                reference.verify_camera_color(changed,"inverse-color-matrix")
        with self.assertRaises(ValueError):
            reference.verify_camera_color({},"inverse-color-matrix")
        with self.assertRaises(ValueError):
            reference.verify_camera_color({**context,"uses_forward_matrix":True},"inverse-color-matrix")
        profile_context = copy.deepcopy(context)
        profile_context["camera_color"]["requested"] = "profile-matrix"
        reference.verify_camera_color(profile_context,"profile-matrix")
        for invalid in (None, 0, "false"):
            with self.assertRaises(ValueError):
                reference.verify_camera_color({**profile_context,"uses_forward_matrix":invalid},"profile-matrix")

    def test_route_identity_changes_revision_even_when_matrix_is_equal(self):
        args = dict(source_sha256="raw",cfa_sha256="cfa",rgb_sha256="rgb",
            workers=dict(native="n",runner="r",demosaic="d",repair="p"),mode="on",
            clip_policy="auto",selected_policy="nominal",threshold=1.)
        header = {"cfa_tile_rgb":[[0,1],[1,2]],"technical_context": {
            "camera_to_working_matrix":[1]*9,"camera_color":{"requested":"profile-matrix"}}}
        first = reference.scene_descriptor(header=header,**args)
        header["technical_context"]["camera_color"]["requested"] = "inverse-color-matrix"
        second = reference.scene_descriptor(header=header,**args)
        self.assertNotEqual(first["pixel_revision"],second["pixel_revision"])

    def test_feature_envelope_binding_accounting_and_missingness(self):
        matrix = [.7977, .1352, .0313, .288, .7119, .0001, 0, 0, .8249]
        scene = dict(source_identity="raw", pixel_revision="pixels",
            pixels=dict(width=96, height=96, working_space="linear_prophoto_d50", rgb_to_xyz=matrix),
            technical_context=dict(explicit_exposure_ev=0), statistics=dict(pixels=9216))
        analysis = dict(schema="dfee.film-analysis-input.v1", source_identity="raw", pixel_revision="pixels",
            working_space="linear_prophoto_d50", rgb_to_xyz=matrix, scene_ev=0,
            geometry=dict(full_frame=[96, 96], proxy=[48, 48], origin_xy=[0, 0], pixel_footprint_xy=[2, 2],
                          sampling="AREA_linear_RGB_before_nonlinear_analysis"),
            tonal=dict(positive_samples=2304, negative_y=0, zero_y=0, below_range=0,
                       above_or_equal_range=0, ev_histogram_counts=[2304]+[0]*63),
            occupancy=dict(denominator=2304, excluded_nonpositive_y=0, shape=[16, 13, 8],
                           values=[1]+[0]*1663), full_frame_statistics=scene["statistics"],
            color=dict(status="available_descriptive", denominator=2304),
            local_signals=dict(status="available_on_demand"), spatial=dict(status="unavailable"),
            highlight_reliability=dict(status="summary_only", pixel_maps="unavailable"),
            pixel_changes=False, consumed_by_film=False)
        reference.verify_film_analysis(analysis, scene)
        for path, value in ((["source_identity"], "other"), (["pixel_revision"], "stale"),
                            (["scene_ev"], 1), (["scene_ev"], float("nan")),
                            (["geometry", "proxy"], [0, 48]),
                            (["geometry", "pixel_footprint_xy"], [1, 1]),
                            (["occupancy", "denominator"], 0),
                            (["occupancy", "values"], [float("nan")]*1664),
                            (["tonal", "positive_samples"], 2303),
                            (["color", "denominator"], 9216),
                            (["color", "values"], {"mean_chroma": float("inf")}),
                            (["local_signals", "status"], "unavailable"),
                            (["highlight_reliability", "pixel_maps"], "spatial")):
            changed = copy.deepcopy(analysis)
            target = changed
            for key in path[:-1]:
                target = target[key]
            target[path[-1]] = value
            with self.subTest(path=path), self.assertRaises(ValueError):
                reference.verify_film_analysis(changed, scene)
        with self.assertRaises(ValueError):
            reference.verify_film_analysis({}, scene)
        empty = copy.deepcopy(analysis)
        empty["tonal"].update(positive_samples=0, zero_y=2304, ev_histogram_counts=[0]*64)
        empty["occupancy"].update(denominator=0, excluded_nonpositive_y=2304, values=[0]*1664)
        reference.verify_film_analysis(empty, scene)

    def test_auto_selection_uses_native_choice_and_rejects_bad_threshold(self):
        header = {"normalization_denominator":3840,"corrected_channel_maxima":[3839]*3,
                  "default_highlight_selection":{"selector":"observed_plateau_else_nominal_v1",
                      "policy":"observed-common-ceiling", "threshold":float(np.float32(3839/3840)),
                      "ineligibility_reasons":[]}}
        threshold, evidence = reference.clipping_policy(header,None,None,"auto")
        self.assertEqual(threshold,float(np.float32(3839/3840)))
        self.assertTrue(evidence["policy_selected_automatically"])
        header["default_highlight_selection"].update(policy="nominal",threshold=1.0,
            ineligibility_reasons=["unequal_channel_maxima"])
        self.assertEqual(reference.clipping_policy(header,None,None,"auto")[0],1)
        for bad in (0,2,float("nan"),.9999):
            header["default_highlight_selection"]["threshold"] = bad
            with self.assertRaises(ValueError):
                reference.clipping_policy(header,None,None,"auto")

    def test_descriptor_revision_binds_sources_controls_and_characterization(self):
        header = {"cfa_tile_rgb":[[0,1],[1,2]],"technical_context":{"camera_to_working_matrix":[1]*9}}
        workers = dict(native="n",runner="r",demosaic="d",repair="p")
        def build(**changes):
            values = dict(source_sha256="raw",cfa_sha256="cfa",rgb_sha256="rgb",header=header,
                          workers=workers,mode="on",clip_policy="auto",selected_policy="nominal",threshold=1.0)
            values.update(changes)
            return reference.scene_descriptor(**values)
        base = build()
        self.assertEqual(base,build())
        for changed in (dict(source_sha256="other"),dict(rgb_sha256="other"),dict(mode="off"),
                        dict(workers={**workers,"native":"other"}),dict(threshold=.99),
                        dict(header={**header,"technical_context":{"camera_to_working_matrix":[2]*9}})):
            self.assertNotEqual(base["pixel_revision"],build(**changed)["pixel_revision"])
        off = build(mode="off")
        self.assertIsNone(off["applied_policy"])
        self.assertIsNone(off["applied_threshold"])
        self.assertEqual(off["reconstruction_version"],"")

    def test_report_validation_rejects_wrong_identity_threshold_and_geometry(self):
        descriptor = dict(source_identity="raw",producer_version="producer",pixel_revision="pixels",
            demosaic_id="RCD",demosaic_version="version",requested_highlights="auto",
            reconstruction_applied=True,applied_policy="nominal",applied_threshold=1.0,reconstruction_version="worker")
        header = dict(width=96,height=36,output_flip=4,
            technical_context={"camera_to_working_matrix":[1]*9,"profile":{"name":"control"}})
        scene = {k:descriptor[k] for k in ("source_identity","producer_version","pixel_revision")}
        scene.update(schema="dfee.scene-input.v1",pixels=dict(width=36,height=96,channel_order="RGB",
            working_space="linear_prophoto_d50"),statistics=dict(pixels=3456,negative_y=1,zero_y=1,positive_y=3454),
            scale=dict(units="decoder_relative"),demosaic=dict(id="RCD",version="version"),
            highlights=dict(requested_mode="observed_plateau_else_nominal_v1",selected_policy="nominal",
                selected_threshold_float32=1.0,reconstruction_applied=True,applied_policy="nominal",
                applied_threshold=1.0,worker_version="worker"),user_wb="identity",film_illumination="unknown",
            film_rendering_applied=False,app_changed=False,technical_context=header["technical_context"])
        report = dict(scene_input=scene,exposure_summary=dict(pixel_revision="pixels",positive_samples=3454))
        reference.verify_scene_report(report,descriptor,header,"nominal",1)
        for path,value in ((["source_identity"],"wrong"),(["highlights","applied_threshold"],.5),
                           (["pixels","width"],96),(["statistics","positive_y"],3000)):
            changed = copy.deepcopy(report)
            target = changed["scene_input"]
            for key in path[:-1]:
                target = target[key]
            target[path[-1]] = value
            with self.assertRaises(ValueError):
                reference.verify_scene_report(changed,descriptor,header,"nominal",1)

    def test_exact_phases_and_no_xtrans_fallback(self):
        for name, tile in reference.demosaic.PHASES.items():
            self.assertEqual(reference.phase_from_header({"cfa_tile_rgb":tile}),name)
            np.testing.assert_array_equal(reference.tile_channels((37,39),name)[:2,:2],tile)
        with self.assertRaises(reference.UnsupportedCase):
            reference.phase_from_header({"cfa_tile_rgb":[[1]*6]*6})

    def test_upstream_mask_bounds_without_geometry_changes(self):
        for shape in ((5504,8256),(4000,6000),(96,96)):
            trace = reference.mask_geometry(shape)
            self.assertLess(trace["last_lookup_index"],trace["plane_capacity"])
        for shape in ((3264,4894),(3841,6000)):
            with self.assertRaises(reference.UnsupportedCase):
                reference.mask_geometry(shape)

    def test_all_flip_bits_match_independent_libraw_index_expectation(self):
        source = np.arange(4*6*3).reshape(4,6,3)
        for flip in range(8):
            actual = reference.orient(source,flip)
            for y in range(actual.shape[0]):
                for x in range(actual.shape[1]):
                    row,col = (x,y) if flip&4 else (y,x)
                    if flip&2:
                        row = source.shape[0]-1-row
                    if flip&1:
                        col = source.shape[1]-1-col
                    np.testing.assert_array_equal(actual[y,x],source[row,col])

    def test_review_regions_are_native_scale_and_in_bounds(self):
        rgb = np.zeros((420,610,3),np.float32)
        rgb[0,0] = 4
        for flip in range(8):
            displayed = reference.orient(rgb,flip)
            for x,y,w,h in reference.review_regions(rgb,flip):
                self.assertEqual((w,h),(384,384))
                self.assertGreaterEqual(min(x,y),0)
                self.assertLessEqual(x+w,displayed.shape[1])
                self.assertLessEqual(y+h,displayed.shape[0])

    def test_repair_rejects_modification_of_valid_cfa(self):
        field = np.full((96,96),.5,np.float32)
        bad = field.copy()
        bad[20,20] = .8
        result = subprocess.CompletedProcess([],0,bad.tobytes(),b"trace")
        with patch.object(reference.subprocess,"run",return_value=result):
            with self.assertRaisesRegex(ValueError,"below-ceiling"):
                reference.repair(field,np.ones(3,np.float32),"RGGB")


@unittest.skipUnless(reference.opposed.EXE.exists(),"Build isolated opposed worker")
class FloatRawNativeTests(unittest.TestCase):
    def test_partial_bottom_geometry_and_all_bayer_phases(self):
        # Width is divisible by three; incomplete bottom bins fit in the
        # upstream zero-initialized plane, without altering source dimensions.
        field = np.full((100,96),.5,np.float32)
        for phase in reference.demosaic.PHASES:
            result, trace = reference.repair(field,np.ones(3,np.float32),phase)
            np.testing.assert_array_equal(field,result)
            self.assertEqual(trace["changed_sites"],0)

    def test_full_width_rcd_preserves_uniform_observations(self):
        field = np.full((36,2050),2,np.float32)
        rgb, _ = reference.demosaic.run_kernel(field,full_frame=True)
        np.testing.assert_allclose(rgb,2,atol=2e-5)


if __name__ == "__main__":
    unittest.main()
