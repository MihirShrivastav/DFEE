"""Pinned authored input/output gamut policies, separate from material chemistry."""

import ast
from dataclasses import dataclass

import numpy as np

from tools import forward_mapping_reference as mapping
from tools import optical_readout_reference as optical


def rows(values):
    values = np.asarray(values, float)
    if values.ndim != 2 or values.shape[1] != 3 or not len(values) or not np.isfinite(values).all():
        raise ValueError("Expected nonempty finite three-coordinate rows")
    return values


@dataclass(frozen=True)
class PreparedInput:
    scene: np.ndarray
    original_status: np.ndarray
    prepared_status: np.ndarray
    remapped: np.ndarray
    policy: str


class GamutRuntime:
    """Invoke exact upstream numerical bodies without plotting/package imports."""

    def __init__(self, runtime):
        self.sources = optical.dependency.verify()
        self.colour = runtime.colour
        path = optical.dependency.ROOT / "utils/gamut_compression.py"
        self.namespace = {"np": np, "colour": self.colour}
        constants = {"_SPECTRAL_LOCUS_XY_CACHE", "_OUTPUT_CMAX_CACHE",
                     "_OKLCH_CMAX_TABLE_N_L", "_OKLCH_CMAX_TABLE_N_H", "_OKLCH_CMAX_TABLE_N_BISECT"}
        nodes = []
        found = set()
        for node in ast.parse(path.read_text()).body:
            targets = (node.targets if isinstance(node, ast.Assign) else
                       [node.target] if isinstance(node, ast.AnnAssign) else [])
            names = {t.id for t in targets if isinstance(t, ast.Name)}
            if names & constants:
                nodes.append(node)
                found.update(names & constants)
        if found != constants:
            raise ValueError("Pinned gamut constant selection differs")
        exec(compile(ast.Module(body=nodes, type_ignores=[]), str(path), "exec"), self.namespace)
        mapping.selected_functions(path, ["spectral_locus_xy", "reinhard_knee", "_ray_polygon_distance",
            "compress_xy_radial", "_xy_to_xyz_unit_y", "_c_max_lookup", "_compress_lightness",
            "_build_polar_perceptual_c_max_table", "_get_output_c_max_table",
            "compress_rgb_oklch_chroma"], self.namespace)

    def adapted_xyz(self, scene, mapper, illuminant):
        return self.colour.RGB_to_XYZ(rows(scene), mapper.space,
            illuminant=mapper.upstream["_illuminant_to_xy"](illuminant),
            chromatic_adaptation_transform="CAT16", apply_cctf_decoding=False)

    def prepare(self, scene, mapper, illuminant="D55", policy="strict"):
        scene = rows(scene)
        if policy not in ("strict", "xy") or illuminant != "D55":
            raise ValueError("Unknown input policy or unqualified illuminant")
        prepared = scene.copy()
        xyz = self.adapted_xyz(scene, mapper, illuminant)
        original, _ = mapping.domain_status(xyz)
        changed = np.zeros(len(scene), bool)
        if policy == "xy":
            total = xyz.sum(axis=1)
            # No luminance invention for nonpositive/floored inputs or exact black.
            eligible = (xyz[:, 1] > 0) & (total > 1e-10) & (original != "zero")
            indices = np.flatnonzero(eligible)
            white = mapper.upstream["_illuminant_to_xy"](illuminant)
            for start in range(0, len(indices), 16384):
                selected = indices[start:start+16384]
                xy = xyz[selected, :2]/total[selected, None]
                compressed = self.namespace["compress_xy_radial"](
                    xy, white, threshold=0., limit=1., power=6.)
                if not np.isfinite(compressed).all() or np.any(compressed[:, 1] <= 0):
                    raise ValueError("Input compressor returned invalid chromaticity")
                adjusted = self.namespace["_xy_to_xyz_unit_y"](compressed)*xyz[selected, 1, None]
                prepared[selected] = self.colour.XYZ_to_RGB(adjusted, mapper.space,
                    illuminant=white, chromatic_adaptation_transform="CAT16", apply_cctf_encoding=False)
                changed[selected] = np.max(np.abs(compressed-xy), axis=1) > 1e-10
        after, _ = mapping.domain_status(self.adapted_xyz(prepared, mapper, illuminant))
        return PreparedInput(prepared, original, after, changed, policy)

    def output_rgb(self, xyz_d50, policy="clip", readout_rolloff=False):
        xyz_d50 = rows(xyz_d50)
        if policy not in ("clip", "oklch") or type(readout_rolloff) is not bool:
            raise ValueError("Unknown output policy or invalid rolloff control")
        if policy == "clip" and readout_rolloff:
            raise ValueError("Readout rolloff requires explicit perceptual output policy")
        # D50 material XYZ is adapted once to the display's actual D65 white.
        # The material state and its D50 restricted-band XYZ remain unchanged.
        xyz_d65 = self.colour.adaptation.chromatic_adaptation_VonKries(
            xyz_d50, optical.baseline.SRGB_TO_PCS @ np.ones(3),
            self.colour.xy_to_XYZ(self.colour.RGB_COLOURSPACES["sRGB"].whitepoint), transform="Bradford")
        linear = self.colour.XYZ_to_RGB(xyz_d65, "sRGB", apply_cctf_encoding=False)
        mapped = linear.copy()
        if policy == "oklch":
            mapped = self.namespace["compress_rgb_oklch_chroma"](
                linear, "sRGB", threshold=0., limit=1., power=6.,
                lightness_compression=(.7, 1., 2.2) if readout_rolloff else None)
        if not np.isfinite(mapped).all():
            raise ValueError("Output mapper returned nonfinite values")
        stats = {"policy": policy, "authored_readout_rolloff": readout_rolloff,
                 "input_negative_components": int((linear < 0).sum()),
                 "input_above_one_components": int((linear > 1).sum()),
                 "residual_below_minus_1e_5": int((mapped < -1e-5).sum()),
                 "residual_above_one_plus_1e_5": int((mapped > 1+1e-5).sum()),
                 "max_final_clamp_delta": float(np.max(np.abs(mapped-np.clip(mapped, 0, 1)))),
                 "mapping_max_abs_change": float(np.max(np.abs(mapped-linear))),
                 "display": "linear_sRGB_D65_then_single_sRGB_encoding",
                 "white_adaptation": "Bradford_D50_PCS_to_sRGB_D65",
                 "claim": "authored_display_mapping_not_material_color_compression"}
        return mapped, stats

    def encode(self, linear):
        return self.colour.cctf_encoding(np.clip(rows(linear), 0, 1), function="sRGB")
