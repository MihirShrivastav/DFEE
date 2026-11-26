"""Processed exposure, printer physics and contract isolation controls."""

import unittest

import numpy as np

from tools import optical_material_reference as material
from tools import optical_readout_reference as optical


class OpticalMaterialTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.runtime = optical.OpticalRuntime()
        cls.mapper = material.MappingRuntime()
        cls.slide, cls.negative, cls.paper = [optical.OpticalProfile(n, cls.runtime) for n in optical.NAMES]
        cls.control = material.OpticalMaterial(cls.slide, cls.mapper)
        cls.printer = material.PrinterLight(cls.runtime)

    def test_exposure_scaling_black_locality_and_no_mutation(self):
        scene = np.array([[.184, .184, .184], [.1, .2, .3], [0., 0., 0.]])
        before = scene.copy()
        a = self.control.expose(scene)
        b = self.control.expose(scene, 1.)
        np.testing.assert_array_equal(scene, before)
        np.testing.assert_array_equal(a.values[-1], np.zeros(3))
        np.testing.assert_allclose(b.values[:2], a.values[:2]*2, rtol=1e-14)
        np.testing.assert_array_equal(self.control.expose(scene[:1]).values[0], a.values[0])
        np.testing.assert_allclose(a.values[0], np.ones(3), atol=.0004)

    def test_direct_upstream_mapping_without_extra_record_normalization(self):
        scene = np.array([[.1, .2, .3], [.184, .184, .184]])
        expected = self.mapper.upstream["rgb_to_raw_hanatos2025"](
            scene[:, None], self.slide.sensitivity, self.mapper.space, False, "D55", self.control.table)[:, 0]
        np.testing.assert_array_equal(self.control.expose(scene).values, expected)

    def test_typed_handoff_and_curve_domain(self):
        exposure = self.control.expose(np.array([[.184]*3, [0.]*3, [1e-8]*3, [1e8]*3]))
        before = exposure.values.copy()
        state, valid, status = self.control.develop(exposure)
        np.testing.assert_array_equal(exposure.values, before)
        np.testing.assert_array_equal(valid, [True, False, False, False])
        self.assertEqual(status[1], "zero_exposure_asymptote_unqualified")
        self.assertEqual(status[2], "below_processed_curve_support")
        self.assertEqual(status[3], "above_processed_curve_support")
        expected = self.slide.develop(np.log10(exposure.values[:1]))
        np.testing.assert_array_equal(state.values[:1], expected.values)
        for basis, convention in (("effective_status_A", material.CONVENTION), (self.slide.basis, "unknown")):
            with self.assertRaises(ValueError):
                self.control.develop(material.ProcessedExposure(basis, convention, exposure.values, exposure.status))
        with self.assertRaises(ValueError):
            material.OpticalMaterial(self.paper, self.mapper)

    def test_invalid_inputs_and_signed_values_not_silently_clipped(self):
        for scene in (np.ones(3), np.empty((0, 3)), np.full((1, 3), np.nan)):
            with self.assertRaises(ValueError):
                self.control.expose(scene)
        for ev in (np.nan, np.inf, True, 17):
            with self.assertRaises(ValueError):
                self.control.expose(np.ones((1, 3)), ev)
        unsupported = self.control.expose(np.full((1, 3), -1.))
        self.assertTrue(np.isnan(unsupported.values).all())
        self.assertFalse(self.control.develop(unsupported)[1].any())

    def test_printer_light_independent_planck_and_filter_expectation(self):
        wl = self.runtime.wavelengths*1e-9
        planck = wl**-5/np.expm1(6.62607015e-34*299792458/(wl*1.380649e-23*3400))
        expected = planck*self.printer.kg3
        expected /= expected.mean()
        light = self.printer.spectrum()
        np.testing.assert_allclose(light, expected, rtol=2e-4)
        cc = np.array([0., 65., 55.])
        filtered = self.printer.spectrum(cc=cc)
        transmission = np.prod(1-(1-self.printer.filters.filters)*(1-10**(-cc/100)), axis=1)
        np.testing.assert_allclose(filtered, light*transmission, rtol=1e-14)
        self.assertTrue((filtered <= light).all())
        self.assertLess(filtered.sum(), light.sum())

    def test_printer_controls_and_fixed_exposure_are_separate(self):
        light = self.printer.spectrum(cc=(0, 65, 55))
        before = light.copy()
        state = self.negative.develop(np.zeros((1, 3)))
        _, a = optical.paper_chain(self.negative, self.paper, state, printer_light=light)
        _, b = optical.paper_chain(self.negative, self.paper, state, 2., printer_light=light)
        np.testing.assert_allclose(b, a*2, rtol=1e-14)
        np.testing.assert_array_equal(light, before)
        for bad in (np.ones(80), np.zeros(81), np.full(81, np.nan), -np.ones(81)):
            with self.assertRaises(ValueError):
                optical.paper_chain(self.negative, self.paper, state, printer_light=bad)
        for cc in ((0, -1, 0), (0, 201, 0), (0, np.nan, 0), (0, 0)):
            with self.assertRaises(ValueError):
                self.printer.spectrum(cc=cc)


if __name__ == "__main__":
    unittest.main()
