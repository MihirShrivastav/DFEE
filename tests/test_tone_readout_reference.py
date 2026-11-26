import unittest

import numpy as np

from tools.raw_baseline_reference import AcesView
from tools.tone_readout_reference import Readout, variants


class ReadoutTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.view = AcesView()

    def test_identity_and_exposure_do_not_mutate(self):
        source = np.array([[[-.1, .2, 3.], [0, 0, 0]]], np.float32)
        before = source.copy()
        readout = Readout(self.view)
        np.testing.assert_array_equal(readout.apply(source), source)
        np.testing.assert_array_equal(readout.apply(source, 2), source * 4)
        np.testing.assert_array_equal(source, before)
        np.testing.assert_allclose(self.view.render(readout.apply(source, 1)),
                                   self.view.render(source, 1), atol=2e-6)

    def test_monotonic_neutral_black_and_hdr(self):
        values = np.r_[0., np.geomspace(1e-6, 32, 1024)]
        ramp = np.repeat(values[:, None], 3, axis=1)[None].astype(np.float32)
        for control in (dict(contrast=.9), dict(shadows=1.15, highlights=.9)):
            result = Readout(self.view, **control).apply(ramp)
            np.testing.assert_array_equal(result[0, 0], [0, 0, 0])
            self.assertTrue(np.isfinite(result).all())
            self.assertTrue((np.diff(result[0], axis=0) > 0).all())
            self.assertGreater(result.max(), 1)
            np.testing.assert_allclose(result[..., 0], result[..., 1], rtol=2e-4, atol=1e-6)

    def test_signed_and_colored_inputs(self):
        source = np.array([[[-.1, .2, 3.], [.3, -.01, .1], [.18, .18, .18]]], np.float32)
        before = source.copy()
        result = Readout(self.view, shadows=1.15, highlights=.9).apply(source)
        self.assertTrue(np.isfinite(result).all())
        self.assertTrue((result < 0).any())
        self.assertTrue((result > 1).any())
        np.testing.assert_array_equal(source, before)

    def test_invalid_controls(self):
        for kwargs in (dict(contrast=float("nan")), dict(shadows=.1), dict(highlights=2)):
            with self.assertRaises(ValueError):
                Readout(self.view, **kwargs)
        readout = Readout(self.view)
        for ev in (float("nan"), float("inf"), 17):
            with self.assertRaises(ValueError):
                readout.apply(np.zeros((1, 1, 3)), ev)
        for invalid in (np.zeros((2, 3)), np.full((1, 1, 3), np.nan)):
            with self.assertRaises(ValueError):
                readout.apply(invalid)

    def test_controls_are_not_automatic_or_duplicate_tone_mapping(self):
        rows = variants()
        self.assertEqual(len(rows), 8)
        self.assertEqual(len({r[0] for r in rows}), 8)
        treatment = Readout(self.view, contrast=.9)
        self.assertFalse(treatment.provenance["additional_display_tone_mapper"])
        self.assertEqual(self.view.provenance["ocio_version"], "2.6.0")


if __name__ == "__main__":
    unittest.main()
