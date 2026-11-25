import copy
import unittest

from tools import mosaic_bridge_reference as bridge


def metadata():
    result = {"schema": "dfee.mosaic-bridge-audit.v1", "status": "complete",
              "reconstruction_applied": False, "app_changed": False, "cases": []}
    for scale in (4096, 16384):
        result["cases"].append({"scale": scale, "decode_context": {
            "settings": {"no_auto_scale": 1, "highlight": 1}, "mosaic_reference": {
                "schema": "dfee.raw-mosaic-bridge.v1", "codes_per_balanced_unit": scale,
                "source_unchanged": True, "output_lut_identity": True,
                "returned_camera_wb_undone": True, "changed_estimated_sites": 0,
                "ceiling_is_verified_sensor_saturation": False, "estimate_is_measured_exposure": False,
                "output_integer_ceiling_rgb": [0, 0, 0], "maximum_packing_error_balanced": .5 / scale,
                "width": 96, "height": 96, "filters": 2492765332, "cfa_tile_rgb": [[0, 1], [1, 2]],
                "raw_margins": [0, 0], "raw_extent": [96, 96], "cropbox": [0, 0, 96, 96],
                "output_flip": 0, "normalization_denominator": 4095,
                "corrected_channel_maxima": [4095, 4095, 4095], "wb_gains": [1, .5, .8]}}})
    return result


class MosaicBridgeContractTests(unittest.TestCase):
    def test_valid_contract_is_read_only(self):
        value = metadata()
        original = copy.deepcopy(value)
        bridge.validate(value)
        self.assertEqual(value, original)

    def test_identity_contract_rejects_reconstruction_or_shipping_changes(self):
        for key in ("reconstruction_applied", "app_changed"):
            value = metadata()
            value[key] = True
            with self.assertRaises(ValueError):
                bridge.validate(value)

    def test_geometry_levels_and_wb_must_match(self):
        for key in ("width", "height", "filters", "normalization_denominator", "output_flip"):
            value = metadata()
            value["cases"][1]["decode_context"]["mosaic_reference"][key] += 1
            with self.assertRaises(ValueError):
                bridge.validate(value)
        value = metadata()
        value["cases"][1]["decode_context"]["mosaic_reference"]["wb_gains"] = [1, 1, 1]
        with self.assertRaises(ValueError):
            bridge.validate(value)

    def test_unreliable_transport_is_rejected(self):
        for key, invalid in (("source_unchanged", False), ("output_lut_identity", False),
                             ("returned_camera_wb_undone", False), ("changed_estimated_sites", 1),
                             ("ceiling_is_verified_sensor_saturation", True),
                             ("estimate_is_measured_exposure", True), ("output_integer_ceiling_rgb", [0, 1, 0])):
            value = metadata()
            value["cases"][0]["decode_context"]["mosaic_reference"][key] = invalid
            with self.assertRaises(ValueError):
                bridge.validate(value)

    def test_nonfinite_or_excessive_precision_error_is_rejected(self):
        for error in (float("nan"), float("inf"), -1, 1 / 4096):
            value = metadata()
            value["cases"][0]["decode_context"]["mosaic_reference"]["maximum_packing_error_balanced"] = error
            with self.assertRaises(ValueError):
                bridge.validate(value)

    def test_wrong_scale_or_builtin_reconstruction_is_rejected(self):
        value = metadata()
        value["cases"][0]["scale"] = 65535
        with self.assertRaises(ValueError):
            bridge.validate(value)
        value = metadata()
        value["cases"][0]["decode_context"]["settings"]["highlight"] = 5
        with self.assertRaises(ValueError):
            bridge.validate(value)


if __name__ == "__main__":
    unittest.main()
