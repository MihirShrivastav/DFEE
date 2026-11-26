# Scene Input Contract v1

Draft identifier: `dfee.scene-input.v1`. Companion analysis:
`dfee.scene-analysis.v1`. These are **proposed identifiers**, not existing APIs.
No binary layout, on-disk image format or executable JSON Schema is frozen yet.
MUST / MUST NOT below state the proposed acceptance requirements.

## 1. Pixel Meaning

- `scene_rgb` is finite float32, interleaved **RGB**, linear ProPhoto/D50, with
  explicit dimensions/row stride. It is immutable camera-derived relative scene
  color, after recorded technical processing, not a developed positive photograph.
- Negative and above-one coordinates MUST survive this boundary. Negative RGB
  coordinates are not negative photons. One is not display white or proof of
  capture saturation. There is no implicit [0,1] clamp or log encoding.
- The exact RGB-to-XYZ matrix and reference-white convention MUST be identified,
  not merely the name "ProPhoto". Reuse the existing technical PCS matrix.
- Relative scale MUST name the decoder normalization and applied gains. The
  numerical 0.18 analysis reference is a coordinate convention, not a claim that
  an observed gray card, camera middle gray or film speed has been calibrated.
- Demosaiced/reconstructed values MUST be described as estimates. This contract
  does not assert recovered spectra, absolute radiance or physical film exposure.

## 2. Required Logical Payload

| Group | Required content / semantics |
| --- | --- |
| Identity | Schema ID, producer/version, source content identity, processing revision and immutable pixel revision. Hash source once when practical; cache against file identity, not filename alone. |
| Pixels | Buffer reference, dimensions/stride, channel order, dtype, space/matrix/white IDs and signed relative-linear domain. No PNG/JPEG as material input. |
| Geometry | Oriented full-frame extent; active-area crop and sensor/CFA origin; orientation transform; current buffer's crop/scale mapping; pixel aspect. No approximate CFA registration. |
| Capture | Camera/model, RAW kind/CFA layout, original dimensions and available exposure/lens metadata. Every optional fact has availability/source; fabricated defaults are prohibited. |
| Technical history | Decoder settings/version; black/white normalization; demosaic implementation/version; selected neutral/WB source and effective gains or equivalent transform; camera profile identity/hash and matrices. |
| Exposure ledger | Applied scene EV, whether embedded in the effective matrix, nominal normalization reference, and no absolute-calibration claim. Separate film and view controls live downstream. |
| Reliability | Evidence origin, per-channel level/plateau summaries, policy/version/thresholds, observed versus estimated status, map availability and known limitations. |
| Statistics | Full-buffer extrema, negative/above-one/nonpositive-Y counts with denominators; proxy statistics separately labeled. Nonfinite values cause validation failure. |
| Exclusions | Explicitly no Adobe tone/look, automatic baseline compensation, display rendering, creative gamut mapping, highlight whitening, grain or bloom baked into this input. |

The adapter MUST expose both applied operations and unavailable evidence. A
boolean such as `sensor_saturated=true` MUST NOT replace nominal-ceiling or
plateau evidence unless its source actually supports that interpretation.

The existing technical matrix includes WB/profile normalization and explicit
scene EV. It MUST NOT be followed by another unconditional WB or scene gain.
Decomposed metadata is provenance, not instructions to repeat those operations.

## 3. Exposure Ownership

| Control | Owner | Effect |
| --- | --- | --- |
| Scene EV | Technical input producer | Gain `2^EV` applied once to relative scene coordinates and recorded in the scene revision. Default 0. |
| Film EV | Film exposure stage | Gain on mapped effective incident exposures before transport/development. Default 0; does not mutate `SceneInput`. |
| View EV | Diagnostic/output branch | Changes viewing only; cannot change scene pixels, material exposure or density. Default 0. |
| Auto placement | Optional policy module | Returns a named recommendation. Application requires explicit mode/recording and cannot change stock curves. Off for physical control tests. |

Moving EV between stages is not assumed equivalent across reconstruction,
nonlinear mappings, transport or development. Each module declares its domain.

## 4. Reliability And Highlight Policy

Keep these separate: original code evidence, black-corrected nominal ceiling,
observed near-ceiling plateau, processing clamp, altered CFA site and estimated
output influence. Unknown evidence MUST remain unknown, not confidence zero/one.

The user-approved intended default is the explicitly versioned observed-plateau
treatment used in the reviewed experiment, within supported input paths. Its
exact numeric settings and upstream worker revision MUST accompany a result.
It can misclassify valid near-white colors. This is an accepted processing policy,
not physical-saturation proof. Unsupported RAW types MUST fail explicitly or use
an explicitly selected separate route, never a hidden legacy-development fallback.

Map capability states are `unavailable`, `summary_only` or `spatial`. Spatial
maps, when implemented, MUST specify grid/coordinate mapping, per-channel versus
site meaning, and algorithm version. Do not invent a probabilistic confidence
without calibration. Summary-only inputs may support explicitly uncertain global
material experiments; they cannot pass a gate requiring spatial source reliability.

## 5. Analysis Sidecar

Analysis MUST identify scene pixel revision, working space, applied scene EV,
sampling method, source/proxy geometry, algorithm version and evidence limitations.
Never reuse analysis of an Adobe-developed image or an ACES preview here.

- Tonal measurements use space-correct Y. Report finite signed-Y extrema and
  counts; log-EV statistics use only positive Y with explicit validity/exclusion
  counts. Exact zero has no finite logarithmic EV. A numerical floor may be
  used internally only when declared; do not rewrite source pixels or present
  floored values as observed exposures.
- Fixed-coordinate EV uses `log2(Y / 0.18)` only for valid positive Y. Median-
  centered contrast zones, if retained, are separately named and not film exposure.
- Color summaries identify the metric, hue reliability heuristic, bin edges,
  normalized weight denominator, and tails/invalid samples. Relative chroma is a
  descriptor, not film saturation or spectral composition.
- Compact/broad bright regions, edges and noise are descriptive estimates, not
  proof of emissive objects, specular reflection, hard-shadow geometry or sensor noise.
- Source reliability and perceptual hue reliability are separate fields.
- Missing optional analysis disables its dependent recommendation or reports an
  explicit unsupported capability. It MUST NOT trigger hidden pixel correction.

With fixed input exposure and stock/process controls, identical local effective
exposures receive identical non-spatial material response regardless of unrelated
image content. Any future neighborhood/global adaptation must be a separately
named optional process with a physical rationale, not silent stock retuning.

## 6. Film Boundary And Modularity

`FilmExposureInput` is a separate future contract. A mapper consumes `SceneInput`
and explicit film/WB assumptions, then produces finite nonnegative effective
exposure bands with named units, normalization, band meaning, mapping/version,
domain diagnostics and uncertainty. Those bands are not automatically RGB dye
amounts or recovered spectral energy. Band count is not frozen by this draft.

Mapping signed scene coordinates into that supported domain is **unresolved**.
Neither identity RGB nor `max(rgb,0)` is approved as a physically calibrated map.
The existing identity-effective-record density prototype remains a labeled control
with reported nonpositive/floored/tail behavior, not a qualified mapper.

Material development consumes exposures and stock/process parameters, returning
density/transmittance with measured, derived and authored parameters distinguished.
Negative and reversal development/readout are separate; neither is a late positive
image inversion. Keep material output independent of its diagnostic positive view.

Halation transport, grain, print/readout and display are separate modules with
declared domains. Halation must precede the applicable nonlinear development;
grain placement requires its own reviewed model. No reuse of legacy red-object
promotion, hard source vetoes or late screen blending by renaming those operations.

## 7. Geometry, Sampling And Efficiency

- All crops/proxies refer to the same oriented full frame. Buffer dimensions
  alone are insufficient for physically consistent spatial spread.
- Linear AREA reduction records scale and pixel footprint; integrated contribution
  is `sum(sample * footprint_area)`, not an unweighted sum across resolutions.
- Nonlinear viewing/development does not generally commute with reduction. Each
  stage declares its preview approximation and comparison tolerance.
- Simulated film frame dimensions, if used, are explicit authored controls.
  Never infer them silently from camera sensor size or current crop dimensions.
- Immutable shared buffers, lazy optional planes and compact summaries are the
  intended implementation. No full-resolution copies merely to populate metadata.
  Cache keys include pixels, policy, geometry and analysis revisions.
- This contract is an in-memory boundary first, not a mandate to save RAW-sized
  intermediates. Existing research storage budgets and guarded runners still apply.

## 8. Validation Gates For Implementation

1. Reject unsupported schema/domain, malformed dimensions, nonfinite pixels/EV,
   inconsistent transforms and missing required provenance. Preserve signed values.
2. Check exact black, explicit exposure scaling, no double WB/EV, independently
   expected matrix conversions and no tone/look leakage.
3. Check known crops/orientation/CFA phase, proxy footprints and linear integrated
   contribution across resolutions. Track source influence separately from edits.
4. Check pixel immutability, cache invalidation and view independence. Shader/view
   output must never become material input accidentally.
5. Exercise unclipped color/neutral ramps, clipped channels, valid near-white
   plateaus, negative coordinates, above-one samples and genuinely different RAWs.
6. Require material-only response invariance to unrelated image content when auto
   policies are off. Inspect real skin, foliage, sky, lamps/chrome and deep shadows.
7. Report numerical passes separately from visual acceptance and unsupported cases.
   No automatic golden replacement or promotion from one attractive lamp result.

No tests in this list are claimed newly implemented by this documentation change.
