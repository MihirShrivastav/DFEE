import unittest

import numpy as np

from tools import kodachrome64_punch_reference as punch


class PunchReferenceTests(unittest.TestCase):
    def test_cli_uses_exact_reviewed_profile_and_unchanged_finish(self):
        from tools import render_raw
        contract = render_raw.stock_contract("k64")
        profile = punch.native_samples([[.18, .18, .18]])["profiles"]["combined"]
        # The RAW adapter includes response metadata absent from the sample CLI.
        profile = {**profile, "evidence": "authored_not_stock_calibration",
            "hue_nodes": "12_uniform_radian_centres_from_zero",
            "hue_kernel": "normalized_periodic_exp_4_cos_minus_one",
            "response_revision": "local-response.v2"}
        self.assertEqual(contract["profile_id"], profile["id"])
        self.assertEqual(contract["profile_sha256"], render_raw.profile_hash(profile))
        self.assertEqual(contract["finish"]["id"], "authored:k64-finish.v1")
        self.assertFalse(contract["finish"]["acutance"])

    def test_invalid_samples(self):
        for samples in ([], [[1, 2]], [[0, 0, np.nan]], [[1e30, 0, 0]]):
            with self.assertRaises(ValueError):
                punch.native_samples(samples)

    def test_unchanged_baseline_and_local_independence(self):
        samples = [[.1, .2, .4], [0, 0, 0], [-.1, .2, 4]]
        data = punch.native_samples(samples)
        prior = punch.palette.native_samples(samples)
        self.assertEqual(data["rows"]["baseline"], prior["rows"]["candidate"])
        self.assertEqual(data["profiles"]["baseline"], prior["profiles"]["candidate"])
        alone = punch.native_samples(samples[:1])
        for name in punch.NAMES:
            self.assertEqual(alone["rows"][name][0], data["rows"][name][0])

    def test_numerical_and_ablation_contract(self):
        result = punch.numerical(punch.palette.color.baseline.AcesView())
        self.assertEqual(result["ablation_isolation"], "passed")
        self.assertEqual(result["black_signed_hdr"], "passed")
        for profile in result["profiles"].values():
            curve = dict(profile["tone_ev_curve"])
            self.assertEqual(curve[0], .5)
        for a, b in (("baseline", "color"), ("tone", "combined")):
            np.testing.assert_allclose(result["neutral"][a]["display_linear_Y"],
                result["neutral"][b]["display_linear_Y"], rtol=2e-5, atol=1e-8)


if __name__ == "__main__":
    unittest.main()
