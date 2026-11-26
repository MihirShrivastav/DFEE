import copy
import json
import unittest

import numpy as np

from tools import exposure_placement as p
from tools.portra_character_reference import CASES, DEFAULT_CASES, display_statistics, parse_assignments, resolve_placement, variant_specs


class PlacementTests(unittest.TestCase):
    def setUp(self):
        self.scene = {"source_identity": "source", "pixel_revision": "pixels",
                      "technical_context": {"explicit_exposure_ev": 0.}}
        self.image = np.full((4, 6, 3), .09, np.float32)

    def meter(self, image=None, region=(0, 0, 1, 1), target=.18):
        return p.area_meter(self.image if image is None else image, self.scene, region, target)

    def test_known_exposure_and_immutable_source(self):
        before = self.image.copy()
        proposal = self.meter()
        self.assertAlmostEqual(proposal["suggested_readout_ev"], 1., places=6)
        self.assertFalse(proposal["automatic_application"])
        np.testing.assert_array_equal(before, self.image)
        ledger = p.placement(self.scene, proposal=proposal)
        self.assertEqual(p.validate_placement(ledger, self.scene), 0)
        accepted = p.placement(self.scene, proposal=proposal, accept_meter=True)
        self.assertEqual(p.validate_placement(accepted, self.scene), proposal["suggested_readout_ev"])

    def test_fractional_rectangle_support_not_nearest_pixel(self):
        image = np.repeat(np.array([[1., 3.], [5., 7.]])[..., None], 3, axis=2)
        # x supports [.5,2], y supports [0,1.5]: weights [.5,1;.25,.5].
        proposal = self.meter(image, (.25, 0, 1, .75), target=1.)
        self.assertAlmostEqual(proposal["mean_signed_y"], (0.5 + 3 + 1.25 + 3.5) / 2.25)
        self.assertEqual(proposal["area_in_grid_pixels"], 2.25)
        self.assertEqual(p.validate_proposal(proposal, self.scene), proposal["suggested_readout_ev"])

    def test_geometry_orientation_and_area_reduction(self):
        image = np.repeat(np.arange(1., 9.).reshape(2, 4)[..., None], 3, axis=2)
        top_left = self.meter(image, (0, 0, .5, .5), target=1.)
        self.assertAlmostEqual(top_left["mean_signed_y"], 1.5)
        full = self.meter(image, target=1.)
        reduced = image.reshape(2, 2, 2, 3).mean(axis=2)
        self.assertAlmostEqual(self.meter(reduced, target=1.)["mean_signed_y"], full["mean_signed_y"])
        # Noncontiguous oriented views honor their actual coordinates/stride.
        reverse = self.meter(image[:, ::-1], (0, 0, .5, .5), target=1.)
        self.assertAlmostEqual(reverse["mean_signed_y"], 3.5)

    def test_signed_contribution_is_not_discarded(self):
        image = np.array([[[-.1] * 3, [.3] * 3]])
        proposal = self.meter(image, target=.2)
        self.assertAlmostEqual(proposal["mean_signed_y"], .1)
        self.assertEqual(proposal["nonpositive_area_fraction"], .5)
        self.assertIn("region_contains_nonpositive_luminance_included_in_mean", proposal["warnings"])

    def test_hdr_not_clipped_and_capture_warning(self):
        proposal = self.meter(np.full((2, 2, 3), 4.), target=2.)
        self.assertAlmostEqual(proposal["suggested_readout_ev"], -1.)
        self.assertIn("capture_reliability_summary_only_highlight_region_requires_review", proposal["warnings"])

    def test_manual_override_and_saved_scalar_roundtrip(self):
        proposal = self.meter()
        ledger = p.placement(self.scene, manual_ev=.75, proposal=proposal, accept_meter=True)
        restored = json.loads(json.dumps(ledger))
        self.assertEqual(p.validate_placement(restored, self.scene), .75)
        self.assertEqual(restored["meter_proposal"], proposal)
        self.assertEqual(restored["origin"], "manual")

    def test_stock_and_unrelated_content_independence(self):
        image = self.image.copy()
        original = self.meter(image, (0, 0, .5, .5))
        image[2:, 3:] = 200
        changed = self.meter(image, (0, 0, .5, .5))
        self.assertEqual(original["suggested_readout_ev"], changed["suggested_readout_ev"])
        ledger = p.placement(self.scene, proposal=original, accept_meter=True)
        altered_metadata = dict(self.scene, stock_id="different", crop="different")
        self.assertEqual(p.validate_placement(ledger, altered_metadata), original["suggested_readout_ev"])
        resolved = resolve_placement(self.scene, image, "portrait", {}, {}, (), {"portrait": ledger})
        self.assertEqual(resolved, ledger)

    def test_stale_scene_and_tampered_scalar_rejected(self):
        proposal = self.meter()
        ledger = p.placement(self.scene, proposal=proposal, accept_meter=True)
        for key, value in (("pixel_revision", "other"), ("source_identity", "other")):
            bad_scene = dict(self.scene, **{key: value})
            with self.assertRaises(ValueError):
                p.validate_placement(ledger, bad_scene)
        bad_scene = copy.deepcopy(self.scene)
        bad_scene["technical_context"]["explicit_exposure_ev"] = 1.
        with self.assertRaises(ValueError):
            p.validate_placement(ledger, bad_scene)
        for key, value in (("readout_ev", 7), ("origin", "unknown"),
                           ("automatic_recomputation", True), ("manual_override", True),
                           ("camera_exposure_calibrated", True)):
            bad = dict(ledger, **{key: value})
            with self.assertRaises(ValueError):
                p.validate_placement(bad, self.scene)

    def test_malformed_meter_and_targets_rejected(self):
        for region in ((0, 0, 0, 1), (-.1, 0, 1, 1), (0, 0, 1.1, 1),
                       (0, 0, 1), (0, 0, float("nan"), 1)):
            with self.assertRaises(ValueError):
                self.meter(region=region)
        for target in (0, -1, float("inf"), float("nan"), True, np.bool_(True), "0.18", 1e20):
            with self.assertRaises(ValueError):
                self.meter(target=target)
        for image in (np.zeros((2, 2, 3)), -np.ones((2, 2, 3)),
                      np.full((2, 2, 3), np.nan), np.zeros((2, 3))):
            with self.assertRaises(ValueError):
                self.meter(image)
        with self.assertRaises(ValueError):
            p.placement(self.scene, accept_meter=True)

    def test_saved_meter_geometry_and_mean_checked(self):
        proposal = self.meter()
        for key, value in (("suggested_readout_ev", 4), ("measurement_grid_wh", [0, 1]),
                           ("region_normalized", [0, 0, 2, 1]), ("mean_signed_y", -1),
                           ("technical_samples_sha256", "not-a-hash"), ("area_in_grid_pixels", 1),
                           ("stock_consulted", True), ("nonpositive_area_fraction", 2)):
            with self.assertRaises(ValueError):
                p.validate_proposal(dict(proposal, **{key: value}), self.scene)

    def test_cli_explicit_controls_and_fixed_comparisons(self):
        self.assertEqual(parse_assignments(["night=1.5"]), {"night": 1.5})
        self.assertEqual(parse_assignments(["flower=2"]), {"flower": 2.})
        self.assertEqual(CASES["flower"], "9503186366.rw2")
        self.assertNotIn("flower", DEFAULT_CASES)
        self.assertEqual(len(DEFAULT_CASES), 4)
        self.assertEqual(len(parse_assignments(["portrait=0,0,1,1,0.18"], meter=True)["portrait"]), 5)
        for items in (["night=1", "night=2"], ["unknown=1"], ["night=nan"], ["night=1,2"]):
            with self.assertRaises(ValueError):
                parse_assignments(items)
        rows = variant_specs(1.5)
        self.assertEqual(len(rows), 6)
        self.assertEqual([row[2] for row in rows], [0, 1.5, 1.5, 1.5, 1.5, 0])

    def test_display_encoding_excursion_is_reported_before_png_clamp(self):
        image = np.array([[[-.1, .5, 1.2]]])
        before = image.copy()
        stats = display_statistics(image)
        self.assertEqual(stats["below_zero_channels"], 1)
        self.assertEqual(stats["above_one_channels"], 1)
        self.assertAlmostEqual(stats["png_clamp_max_delta"], .2)
        np.testing.assert_array_equal(image, before)
        with self.assertRaises(ValueError):
            display_statistics(np.full((1, 1, 3), np.nan))


if __name__ == "__main__":
    unittest.main()
