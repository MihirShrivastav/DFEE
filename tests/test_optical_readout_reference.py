"""Physical optical invariants and explicit missingness/basis boundaries."""

import json
from pathlib import Path
import unittest

import numpy as np
import yaml

from tools import optical_readout_reference as optical
from tools import optical_source_audit as source


class OpticalReferenceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.runtime = optical.OpticalRuntime()
        cls.profiles = [optical.OpticalProfile(name, cls.runtime) for name in optical.NAMES]

    def test_optical_invariants_and_independent_integration(self):
        self.assertTrue(optical.numerical_controls(self.runtime)["zero_density_exact_illuminant"])
        light = self.runtime.illuminant("D50")
        density = np.ones((2, 81))
        before = density.copy()
        self.runtime.transmitted(density, light)
        np.testing.assert_array_equal(density, before)
        for bad in (np.full((1, 81), np.nan), np.full((1, 81), -.1)):
            with self.assertRaises(ValueError):
                self.runtime.transmitted(bad, light)

    def test_base_once_missing_bins_explicit_and_wrong_basis_rejected(self):
        for profile in self.profiles:
            values = np.array([[0., 0., 0.], [.2, .3, .4]])
            state = optical.OpticalAmounts(profile.basis, values)
            density, mask = profile.density(state)
            expected = values @ profile.channel[mask].T + profile.base[mask]
            np.testing.assert_allclose(density, expected, atol=1e-14)
            np.testing.assert_array_equal(density[0], profile.base[mask])
            self.assertFalse(mask.all())
            with self.assertRaises(ValueError):
                profile.density(state, np.ones(81, bool))
            with self.assertRaises(ValueError):
                profile.scan(optical.OpticalAmounts("effective_status_A", values))

    def test_passive_missing_bin_bounds(self):
        profile = self.profiles[0]
        state = profile.develop(np.zeros((1, 3)))
        low, high = profile.scan_bounds(state)
        self.assertTrue((high >= low).all())
        self.assertLess(float((high-low)[0, 1]), .001)
        light = self.runtime.illuminant("D50")
        density, mask = profile.density(state)
        for unknown_transmission in (0., .25, 1.):
            complete = np.full((1, 81), unknown_transmission)*light
            complete[:, mask] = self.runtime.transmitted(density, light[mask])
            xyz = self.runtime.xyz(complete, np.ones(81, bool), light)
            self.assertTrue((xyz >= low-1e-14).all() and (xyz <= high+1e-14).all())

    def test_processed_curve_interpolation_and_no_hidden_extrapolation(self):
        for profile in self.profiles:
            x = np.array([[-1., 0., 1.], [.1, -.2, .3]])
            before = x.copy()
            actual = profile.develop(x)
            for c in range(3):
                np.testing.assert_allclose(actual.values[:, c], np.interp(x[:, c], profile.exposure,
                                            profile.curves[:, c]-profile.minimum[c]), atol=1e-13)
            np.testing.assert_array_equal(x, before)
            with self.assertRaises(ValueError):
                profile.develop(np.full((1, 3), -100.))

    def test_negative_paper_exposure_scaling_and_local_response(self):
        _, negative, paper = self.profiles
        state = negative.develop(np.zeros((1, 3)))
        _, first = optical.paper_chain(negative, paper, state, gain=1.)
        _, second = optical.paper_chain(negative, paper, state, gain=2.)
        np.testing.assert_allclose(second, first*2, rtol=1e-14)
        together = negative.develop(np.array([[0., 0., 0.], [.4, -.5, .2]]))
        np.testing.assert_allclose(optical.paper_chain(negative, paper, together)[0][0],
                                   optical.paper_chain(negative, paper, state)[0][0], atol=1e-14)
        with self.assertRaises(ValueError):
            optical.paper_chain(paper, negative, state)

    def test_negative_total_density_not_clipped_away(self):
        negative = self.profiles[1]
        basis = negative.channel[negative.window]
        _, channel = np.unravel_index(int(np.argmin(basis)), basis.shape)
        amounts = np.zeros((1, 3))
        amounts[0, channel] = 1000
        with self.assertRaises(ValueError):
            negative.scan(optical.OpticalAmounts(negative.basis, amounts))

    def test_output_protection(self):
        with self.assertRaises(ValueError):
            optical.run(Path(__file__).parent)

    def test_chunk_boundaries_match_small_evaluations(self):
        slide, negative, paper = self.profiles
        for profile in (slide, negative):
            small = profile.develop(np.zeros((1, 3)))
            large = optical.OpticalAmounts(profile.basis, np.repeat(small.values, 4101, axis=0))
            actual = profile.scan(large)
            np.testing.assert_allclose(actual, np.repeat(profile.scan(small), 4101, axis=0), atol=1e-14)
            with self.assertRaises(ValueError):
                profile.density(large)
        np.testing.assert_allclose(optical.paper_chain(negative, paper, large)[0],
                                   np.repeat(optical.paper_chain(negative, paper, small)[0], 4101, axis=0), atol=1e-14)


class OpticalSourceTests(unittest.TestCase):
    def test_source_fixture_direction_and_previous_transcription(self):
        data = json.loads((optical.REPO / "cpp_engine/tests/fixtures/optical_source_vectors_v1.json").read_text())
        for stock, value in data["stocks"].items():
            self.assertEqual(value["source_sha256"], source.SOURCES[stock][1])
            filename = "e100_independent_v1.yaml" if stock == "e100" else "portra_400_independent_v1.yaml"
            previous = yaml.safe_load((optical.REPO / "profiles/experimental" / filename).read_text())
            for record, old in zip(value["records"], previous["records"]):
                points = np.array(record["knots"])
                self.assertTrue((np.diff(points[:, 0]) > 0).all())
                self.assertTrue((np.diff(points[:, 1]) <= 1e-8).all() if stock == "e100"
                                else (np.diff(points[:, 1]) >= -1e-8).all())
                self.assertLess(record["previous_transcription_overlap_max_density_delta"], 5.1e-5)
                self.assertLess(abs(record["additional_stops_low_high"][0]), .12)
                old_points = np.array(old["knots"])
                inside = (old_points[:, 0] >= points[0, 0]) & (old_points[:, 0] <= points[-1, 0])
                np.testing.assert_allclose(np.interp(old_points[inside, 0], points[:, 0], points[:, 1]),
                                           old_points[inside, 1], atol=5.1e-5, rtol=0)

    def test_discontinuous_or_nonmonotone_source_rejected(self):
        for items in ([('l', (0, 0), (1, 1)), ('l', (2, 2), (3, 3))],
                      [('l', (1, 0), (0, 1))], [('re', (0, 0), (1, 1))]):
            with self.assertRaises(ValueError):
                source.vector_points({"items": items})


if __name__ == "__main__":
    unittest.main()
