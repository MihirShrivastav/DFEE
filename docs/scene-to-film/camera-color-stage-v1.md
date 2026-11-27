# Camera Color Stage v1

Date: 2026-11-27. Status: **integrated into the native offline character pipeline;
no shipping-app promotion**. See [cross-camera findings](camera-color-review-01.md)
and [integration record](implementation-17.md).

## Ownership

```text
captured CFA + reliability evidence
  -> existing reconstruction/demosaic
  -> camera RGB + declared white balance/profile
  -> camera color characterization
  -> NEW scene input identity + freshly computed analysis
  -> film character/material processing
  -> explicit readout/viewing
```

This stage is not film color profiling, a camera JPEG look, highlight recovery,
exposure matching or a replacement analysis model. Original technical pixels and
capture evidence remain available. RAW WB does not identify an illuminant spectrum.

The selected candidate is the established DNG inverse ColorMatrix/Bradford route.
The existing native developer already has a no-forward-matrix branch using this
normalization; this milestone evaluates an explicit alternate selection, not a new
solver. The existing forward matrix is not universally wrong. Its matrix-only
appearance is camera/profile dependent, and a complete bounded DCP development
route has different range constraints from a scene-referred film input.

## Implemented Offline API

`tools.raw_baseline_reference.inverse_camera_characterization(context)` returns
`(technical_to_candidate, camera_to_working)`, both finite 3x3 matrices.

The context must include the actual selected camera profile matrices, interpolant,
inferred white xy and applied camera-to-working matrix. Existing explicit scene
gain must match its declared EV; it is preserved, never undone or applied twice.
Malformed/singular matrices, impossible white coordinates, invalid weights and
inconsistent gain/EV fail visibly. No automatic profile-name or scene-name tuning.

`tools.camera_color.inverse_color_matrix(scene, context)` accepts finite signed/HDR
HxWx3 linear ProPhoto/D50 coordinates and returns a newly owned float64 image plus
`dfee.camera-color-stage.v1` metadata:

| Field | Meaning |
| --- | --- |
| `route` | `inverse-color-matrix-bradford.v1` |
| `shape_hwc`, `working_space` | Actual geometry, `linear_prophoto_d50` |
| `source_pixel_sha256`, `corrected_pixel_sha256` | Actual input/output buffer identities |
| `camera_to_working_matrix` | Candidate camera-to-ProPhoto/D50 matrix |
| `technical_to_corrected_matrix` | Offline adapter from the retained technical buffer |
| `source_technical_context` | Original camera/profile/WB/decode provenance, not relabeled |
| `analysis_reuse_allowed` | Always false for this handoff |
| `requires_fresh_analysis_before_film` | Always true |
| `signed_hdr_preserved`, `clipping_applied` | True / false |
| `additional_exposure_ev` | Zero |
| `source_exposure_ev_preserved` | Previously applied explicit scene exposure |
| `exposure_calibrated` | False |
| `film_applied`, `look_tone_or_hue_sat_used` | False / false |

Hashes describe the actual typed buffer bytes; geometry and working-space fields
must accompany them. They are not substitutes for source RAW identity or native
scene-input revision/provenance. The batch report links these separately.

For the offline adapter, let P be ProPhoto-to-PCS, C the interpolated ColorMatrix,
B the Bradford D50-to-inferred-white adaptation, N the existing neutral
normalization and g the already-declared scene gain:

```text
M_candidate = inverse(P) * inverse(C * B / N) * g
T = M_candidate * inverse(M_retained_technical)
candidate_pixels = T * retained_technical_pixels
```

These are relative camera coordinates, not recovered spectra, radiometric film
exposure or manufacturer-measured film chemistry. The native integration should
compute `M_candidate * camera_RGB` directly, avoiding a forward/inverse detour
through an already-rounded technical image. Qualify that direct computation
against this reference before integration.

## Bounded DCP Comparison

`read_profile(context)` verifies installed DCP byte count and FNV identity against
the actual native producer and records SHA-256. It reads only HueSat corrections;
creative LookTable/ToneCurve are not consumed. Missing tables are explicit.

`HueSatMap` uses owned/read-only values and SciPy's existing linear regular-grid
interpolator. Tests cover periodic hue, single-hue tables, two illuminants,
value-dependent tables and sRGB value indexing. This is standard interpolation,
not a custom color solver. OpenCV supplies HSV conversions; scalar colorsys is an
independent oracle. No Adobe implementation was copied.

`bounded_hue_sat(scene, tables, weight)` is deliberately a **bounded DNG diagnostic**:
it clips incoming RGB to [0,1], applies the documented HSV table, and limits
saturation/value as specified. Reports count every negative/above-one input clamp
and saturation/value ceiling. It does not claim signed/HDR preservation.

The standard bounded behavior loses information needed by our film input. Do not
promote it or silently invent a signed/HDR LUT extension. Such an extension remains
separate proposed work, unnecessary for the selected linear candidate.

## Gates

Delivered: independent matrix expectation, exposure scaling/superposition, exact
black, neutral adaptation, round trips, signed/HDR survival, immutable source,
unrelated-image independence, AREA/matrix commutation, and creative-setting
independence. Actual photographic results are recorded separately.

Delivered: explicit native offline route selection, accurate context, a new pixel
revision and fresh rich analysis. Seven-camera agreement and unchanged five-RAW
Portra controls are recorded in [17](implementation-17.md). Next: evaluate tone/readout.
Do not reuse histograms, exposure summaries, hue distributions or spatial features
from the old matrix-only image. Shipping migration and stock tuning are not implied.
