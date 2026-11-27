import unittest

import numpy as np

from tools.raw_profile_audit import table_sampler


class ProfileTableDiagnosticTests(unittest.TestCase):
    def test_identity_and_periodic_hue_endpoints(self):
        field = np.zeros((4, 3, 3))
        field[:, :, 1:] = 1
        lookup = table_sampler(field, (4, 3, 1))
        for point in ((0, 0), (1, 0), (.25, .3), (.9999, 1)):
            np.testing.assert_array_equal(lookup(point), [0, 1, 1])

    def test_linear_interpolation_and_last_to_first_hue_wrap(self):
        field = np.zeros((4, 3, 3))
        field[:, :, 1:] = 1
        field[:, :, 0] = np.arange(4)[:, None] * 2
        field[:, :, 1] += np.linspace(0, 1, 3)
        lookup = table_sampler(field, (4, 3, 1))
        np.testing.assert_allclose(lookup((.125, .25)), [1, 1.25, 1])
        np.testing.assert_allclose(lookup((.875, .5)), [3, 1.5, 1])

    def test_unsupported_table_domains_fail_visibly(self):
        for dimensions in ((4, 3, 2), (1, 3, 1), (4, 1, 1)):
            with self.assertRaises(ValueError):
                table_sampler([], dimensions)
        lookup = table_sampler(np.ones((4,3,3)), (4,3,1))
        for point in ((-.1, .5), (.5, 1.1), (1.1, .5)):
            with self.assertRaises(ValueError):
                lookup(point)


if __name__ == "__main__":
    unittest.main()
