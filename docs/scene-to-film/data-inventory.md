# Data Inventory And Gaps

Audited: 2026-11-26. Status labels describe availability, not physical accuracy.

2026-11-27 follow-up: [Analysis handoff 01](analysis-handoff-01.md) verifies these
capabilities against code and a retained real-RAW report. [Implementation 10](implementation-10.md)
now provides the native rich bundle and offline report attachment. The film color
renderer does not yet consume it; spatial descriptors remain proxy-scale estimates
and capture reliability remains summary-only. These limits are not erased by the
new attachment or scoped numerical controls.

## Availability

| Data / capability | Current location and status | Decision for new contract |
| --- | --- | --- |
| Camera, lens, ISO, shutter, aperture, capture time, dimensions | App metadata in `NativeRawMetadata`; not all fields are propagated into the offline scene object | Carry available facts with missingness; never use metadata defaults as evidence of a real measurement. |
| Black-corrected camera CFA, actual CFA phase and geometry | Offline shared float decode hook; supported Bayer and X-Trans paths | Technical input evidence, not a film exposure representation. Keep source read-only. |
| Float demosaiced camera RGB | Offline RCD / Markesteijn workers | Derived estimates; three output channels are not three independent sensor observations at each site. |
| As-shot neutral, effective camera white and profile interpolation | `develop_scene_linear` context | Available technical provenance; WB is not a measured illuminant spectrum. |
| Characterization matrices, profile source/content identity, matrix checks | `SceneLinearRaw` and context | Reuse; record effective transform and already-applied EV to prevent double WB/exposure. Profile identity is not calibration certification. |
| Signed, above-one linear ProPhoto/D50 | `SceneLinearRaw.rgb` | Available offline canonical scene input; preserve signs and headroom. |
| Extrema, negative/above-one counts | Scene context and offline adapter reports | Available diagnostics; distinguish full resolution from proxy measurements. |
| Nominal white, observed ceiling/plateau and changed CFA counts | Float reference reports | Preserve as separate evidence. Counts are not spatial reliability masks or proof of sensor saturation. |
| Observed-plateau treatment | Offline explicit experiment; user accepts intended new-path default | Record exact policy/version/thresholds and estimate status; no claim that app default changed. |
| Default policy selection/fallback | Native selector and optional runner `--clip-policy auto` implemented/tested on real RAWs; app unchanged | Plateau when eligible, otherwise explicit nominal-ceiling policy. Worker errors and unsupported layouts remain errors. |
| Decoder-to-film reference normalization | Decoder normalization exists; cross-camera film normalization is not qualified | Carry technical units now; require separately identified authored/control/measured film reference later. No hidden median matching. |
| WB and film illumination separation | Applied technical WB is recorded; new user-adjustment/illumination interface is not implemented | Technical WB once, optional user adjustment creates a new revision; unknown scene illumination is not daylight evidence. |
| ACES no-film view, independent scene/view EV | Offline `raw_baseline_reference.py` and float runner | Reference viewing only. Never sample film input or analysis from its PNG output. |
| Tonal percentiles, key, range, zones | Existing analyzer and app analysis cache | Reusable ingredients, but domain/scale/negative-Y audit required before new-path qualification. |
| Hue, relative chroma, exposure-hue-chroma occupancy | `ColorAnalysis`; explicit ProPhoto/D50 mode exists | Reuse explicit working-space mode; attach scale, validity and histogram-tail semantics. |
| Texture, edges, noise estimate/confidence, bright regions | `SpatialAnalysis` | Optional descriptive evidence; proxy scale and algorithm thresholds affect results. Not light-source classification. |
| Existing grain/halation masks | `SpatialMasks` in old renderer | Do not inherit as physical exposure transport or new material API requirements. |
| Camera-cast estimation | Existing `CameraBiasEstimator`; default developed-RAW app route skips it | No automatic re-WB in new film stage. Any future estimate is a separately named recommendation. |
| Density/transmittance separation | Offline `FilmDensityPrototype` | Reuse as labeled control machinery, not validated film-layer mapping. |
| Exposure-dependent stock tone/color and finishing controls | Current app solver/renderer | Legacy behavioral reference only; not the new contract's data model. |

## Concrete Compatibility Traps Found In Code

- `analyze_tonal` accepts only nonnegative luminance. Signed RGB can yield
  nonpositive Y; a new adapter must expose validity rather than silently clamp.
- `compute_working_luminance` itself clamps Y to zero. A new signed-Y path must
  precede analysis validity reporting; do not change this legacy helper underneath
  its existing callers. Distinguish negative, zero and positive Y, including inputs
  with no valid logarithmic samples.
- Its `highlight_headroom = 1 - p95` is distance to a working-coordinate value,
  not sensor headroom. Above-one scene samples make the old interpretation fail.
- `generate_zone_masks` has two reference systems: `exposure_ev` uses 0.18,
  while its seven masks use the supplied image-median anchor. Do not call both
  fixed material-exposure zones.
- Existing `AnalysisProvenance` defaults to linear sRGB and a 0.99 working-RGB
  clipping threshold. Neither default is correct evidence for the new RAW path.
- The app analyzes its Adobe-compatible developed RAW in linear sRGB. Removing
  encoding does not remove the earlier tone/look processing or clipping.
- The color analyzer supports signed ProPhoto input, but its hue reliability
  heuristic concerns chroma/lightness, not known capture-clipping provenance.
- Existing distributions fold outliers into terminal bins. Without tail counts,
  a compact histogram cannot describe the true extent of very bright sources.
- Implementation 10 now binds native rich measurements to immutable scene instances
  and exports geometry/revision/reliability alongside them. This is not a portable
  deserializable cache or qualification of spatial descriptors across resolutions.

## Missing: Required Before Qualified Material Evaluation

1. A declared film-reference normalization with evidence and a supported domain.
   The native adapter/runner now provide qualified decoder-relative handoffs on
   scoped actual inputs, not calibrated cross-camera film exposures.
2. A declared scene-to-effective-film-exposure mapping, supported domain and
   out-of-domain behavior. Identity records remain a control, not measured sensitivity.
3. Basic signed-Y accounting and, only for modules opting into analysis, new-path
   analysis qualification: correct-space Y, invalid/zero sample handling, explicit
   reference scale, histogram tails and no hidden exposure placement. Fixed-control
   material evaluation must not depend on optional histograms or masks.
4. One coherent reliability summary distinguishing processing ceilings, inferred
   plateaus and reconstruction. Absent per-pixel support must be declared, not guessed.
5. Negative/reversal material and readout contracts, with stock data provenance,
   curve domains, extrapolation and authored parameters separated from measurements.

## Missing: Needed Before Spatial Integration / App Promotion

- Spatial masks of suspect CFA observations, changed sites and propagated
  reconstruction/demosaic influence, with exact alignment. These are different
  concepts; a changed-site mask alone is not uncertainty in every output channel.
- Full-frame geometry shared across crops, proxies and effects. Physical film
  format is an explicit simulation choice; camera sensor size is not film size.
- Validated linear area reduction and effect-specific multiscale representations.
  Tiny-source area and integrated contribution must survive preview reduction.
- A declared noise model/measurement domain. Proxy texture estimates are not a
  calibrated sensor-noise model and must not erase actual grain or scene texture.
- Expanded skin qualification. [09](implementation-09.md) verifies and renders a
  genuine full-CFA Nikon portrait (`DAO_5332.nef`) through the technical route.
  This is not colorimetric skin calibration. The existing Canon sRAW portrait is
  still not a CFA fixture and must not silently fall back into this path.
- Licensing/deployment review for research workers before any shipping reuse.

## Useful Later, Not Prerequisites

- Optional local contrast and exposure/chroma neighborhood summaries, if a
  demonstrated module needs them; do not build a large feature cloud speculatively.
- Calibrated camera captures and film exposure brackets to constrain scale/color.
- Measured film sensitivities, dye data and process conditions where obtainable.
- More capture types and mixed-light/high-chroma controls, beyond one night RAW.

Unknown spectra, original clipped brightness, true material identity, absolute
scene radiance and actual illuminant distributions are not recoverable facts from
the present three-band input. Missing calibration is not solved by more features.

## Audit Anchors

- `cpp_engine/include/dfee/dcp_developer.hpp`: `RawInput`, `SceneLinearRaw`, float hook.
- `cpp_engine/src/dcp_developer.cpp`: `develop_scene_linear`, explicit context/matrix.
- `cpp_engine/include/dfee/analyzer.hpp`, `cpp_engine/src/analyzer.cpp`.
- `cpp_engine/include/dfee/color_spaces.hpp`: explicit working-space luminance.
- `cpp_engine/src/raw_decode.cpp`: `decode_developed_raw`, shipping dispatch.
- `cpp_engine/src/session.cpp`: `populate_preview_analysis_cache`, solver handoff.
- `cpp_engine/include/dfee/film_density.hpp`: material/diagnostic separation.
- `tools/float_raw_reference.py`: supported paths and reconstruction reports.
