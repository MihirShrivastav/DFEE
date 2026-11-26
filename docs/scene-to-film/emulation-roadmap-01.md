# Emulation Roadmap 01: Reference-First Material Pipeline

2026-11-26. F1 source/architecture review. **Proposal for user review, not approval
or implementation of a new rendering path.** No packages installed or code adopted.

Execution update: the independent controls and approved mapping/readout experiment
are now documented in [03](implementation-03.md), [04A](implementation-04a.md) and
[04B](implementation-04b.md). These supersede the historical implementation status
below, not its stage boundaries. Numerical diagnostics are accepted; photographic
output is held pending positive-readout and curve-support review. No app promotion.

## F1B Design Dossier Addendum

The user approved a documentation-only expansion, now recorded in the
[stock evidence atlas](stock-evidence-atlas-01.md),
[behavior specification](film-behavior-spec-01.md) and
[evaluation protocol](film-behavior-evaluation-01.md). This does not approve a
novel solver or promote a rendering candidate. The architecture/M1-M3 below remain
proposals; the dossier makes their color-behavior questions and review gates explicit.

- Detailed anchors are CineStill 800T/5219 and Portra 400/E100, with evidence gaps
  for all 33 current stock IDs. Current 5219 undercoat and historical remjet are
  separate generation assumptions, not interchangeable halation defaults.
- Evaluate independent effective-record responses first, then a reviewed local
  interaction candidate, then an optional named creative residual only if a
  demonstrated gap remains. Unknown coefficients are not chemistry defaults.
- Exposure-dependent hue, compression and cast are inspected in material and
  readout stages separately. Preserve reference neutral curves without assuming
  equal status records or forcing a neutral display at every exposure.
- The effective-record atlas does not require qualified camera mapping; a complete
  photographic renderer does. Spatial work and automatic stock adaptation are
  not prerequisites for this local-material evaluation.

No new implementation, photographic test or numerical model acceptance is implied
by this addendum. See the evaluation protocol for proposed tolerances and commands.

## F2 Contract Draft Addendum

The [material contract draft](material-contract-v1-draft.md) and
[response-space draft](film-response-space-v1-draft.md) make profile independence
explicit: anchor products validate common interfaces, never define other stocks
as relative contrast/color offsets. Fixed coordinate windows and sample pointers
describe response under declared conditions. They are not unique fingerprints,
automatic rendering rules or permission to infer missing chemistry.

Review these boundaries before native implementation. First proposed batch:
generic supported-domain independent curves and authored direction/count fixtures,
then separately sourced Portra/E100 controls and compact material descriptors.
Readout-conditioned appearance descriptors remain unavailable until their explicit
readout is qualified. Existing prototype behavior/goldens remain untouched.

## Goal And Present Boundary

Implementation update: [implementation 03](implementation-03.md) delivers generic
independent material controls, source-audited Portra/E100 fixture bindings and
compact material descriptors. Eleven native suites and 84 focused Python tests
pass. This is numerical candidate A scope, not completion of M1 readout, M2 camera
mapping or M3 photography. Historical proposal sections below retain their original
scope; next gate is the bounded mapping/readout implementation proposal.

Produce a useful, modular RAW-to-film renderer whose exposure, color, density and
readout behavior can be inspected separately. Improving photographs is the goal;
passing numerical tests or calling a model spectral is not sufficient.

C2 qualified the input boundary on scoped Bayer/X-Trans cases, basic signed-Y
accounting and an optional exposure summary. It did NOT qualify the entire old
color/spatial analyzer, camera radiometry or camera-to-film spectral equivalence.
Use the new `SceneInput`, never an Adobe-developed photograph or ACES preview.

Recommended first stocks: Portra 400 negative and Ektachrome E100 reversal. These
are representative material controls, not a claim that their complete calibration
is available. No all-stock migration or app/default/preset changes in this phase.

## Findings In Our Code

- `FilmDensityPrototype` usefully separates material evaluation from diagnostic
  viewing. Keep its current goldens/control behavior intact.
- Its constructor requires density to increase with exposure, and its inverse/
  authored toe assume that direction. It cannot be relabeled as E100 development.
- Portra's existing profile contains effective Status M neutral characteristic
  records, not isolated CMY dye amounts. The identity record matrix is a control.
- `DensityReferenceOutput` is authored neutral diagnostic readout, not a measured
  scanner or optical printer. Do not present it as the final photographic pipeline.
- The old filmic stock controls and print YAML are not calibrated replacements
  for effective sensitivities, dye spectra and material process conditions.
- The rejected COL-01A matrix and parked recovery solver remain rejected/parked.
  Reuse their benchmark evidence; do not rename either as a new solution.

Audit anchors: `cpp_engine/src/film_density.cpp`, `film_density_output.cpp`,
`include/dfee/film_density.hpp`, `profiles/experimental/portra_400_density_v0.yaml`,
and the [existing color review](../research/2026-11-19-film-record-color-review.md).

## Primary Evidence And Reuse Review

### Kodak Material Data

[Portra E-4050, January 2025](https://www.kodakprofessional.com/sites/default/files/2025-07/e4050.pdf)
provides characteristic and sensitivity data with specified processing and
densitometry. Reuse our audited transcription and source hash, not a fresh fit
to one photograph. Its neutral minimum/midscale spectral traces do not identify
three isolated dye spectra or off-neutral interimage coefficients.

[E100 E-4000, August 2018](https://www.kodakprofessional.com/sites/default/files/wysiwyg/pro/resources/e4000_ektachrome_100.pdf)
specifies E-6, Status A characteristic curves and sensitivity/dye-density plots.
Its characteristic density decreases with exposure, unlike a negative. The dye
plot is normalized for a stated viewing condition, not a complete measurement of
every dye concentration under every exposure. Status A and M are different
measurement conventions; their channels cannot be interchanged as RGB dye amounts.

Keep spectral sensitivity's radiometric exposure convention distinct from a
characteristic plot's photometric exposure axis. Any bridge needs declared
illumination and normalization. Published plots remain representative data, not
measurements of our camera/film pair or permission to redistribute every asset.

### Pinned External Reference

Source audit: [spektrafilm commit
3bb2c2d2801ff68b92019cf1dbcbb133d60832bc](https://github.com/andreavolpato/spektrafilm/tree/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc).
GitHub API identified this revision on the review date; project metadata declares
0.3.4. Read selected source files remotely; no checkout, dataset or environment
was downloaded into the workspace.

- [Filming stage](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/src/spektrafilm/runtime/stages/filming.py)
  separates RGB-to-record mapping, exposure, spatial treatment and development.
  It also contains optional highlight boosting, reference corrections and a log
  floor. These are not automatically accepted parts of our model.
- [Spectral upsampling](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/src/spektrafilm/utils/spectral_upsampling.py)
  offers a precomputed chromaticity-table route with intensity scaling and a
  Mallett basis route. The former includes chromatic adaptation, bounded lookup
  coordinates, optional input compression and sensitivity corrections. This is a
  hypothesis with domain policies, not unique spectral recovery or transparent
  support for every signed HDR coordinate.
- [Development](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/src/spektrafilm/model/develop.py)
  keeps density evaluation distinct from readout. Its
  [coupler model](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/src/spektrafilm/model/couplers.py)
  adjusts its pre-coupler curves to avoid simply applying a second contrast change
  to the supplied neutral response. Coefficients still need evidence; copying a
  parameter default does not measure our stock's chemistry.
- [Printing](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/src/spektrafilm/runtime/stages/printing.py)
  and [scanning](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/src/spektrafilm/runtime/stages/scanning.py)
  are separate optical/readout stages. Readout also contains reference correction
  and output gamut management; its final RGB is not raw material density.

[Colour's Mallett API](https://colour.readthedocs.io/en/latest/generated/colour.recovery.RGB_to_sd_Mallett2019.html)
is an established alternative basis reference. A linear RGB basis integrated
against film sensitivities is still effectively a linear record mapping. It does
not cure metameric ambiguity or become a new winner merely by using spectral names.

### Integration, Rights And Cost

The pinned [package metadata](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/pyproject.toml)
includes GUI and substantial runtime dependencies by default. Blind installation
would duplicate our RAW/Qt stack and potentially disturb existing scientific
packages. Recommendation: no installation in this review; audit the exact minimal
dependency closure before any isolated reference execution. Reuse our shared
research cache and storage guard, not a new environment per experiment.

Git tree metadata reports a 5,972,096-byte spectra array, a 4,194,741-byte coefficient
table and a 207,169-byte Portra JSON profile. These are source asset sizes, not a
complete required installation or measured runtime footprint. A per-pixel spectral
image is not proposed for native runtime; benchmark tables/patches first.

The code declares GPLv3. The pinned [profile/LUT notice](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/SPEKTRAFILM_LICENSE.txt)
states CC BY-SA 4.0 and distinguishes legal conditions from requests. README wording
also describes LUT terms differently. No final compatibility conclusion is made:
review exact code, profiles, tables and generated outputs before adopting or
shipping them. An isolated research comparison is not automatic permission for
product incorporation. Do not translate GPL code or bake restricted assets into
shipping tables while claiming an independent implementation.

## Approaches Compared

| Approach | Benefit | Limit / decision |
| --- | --- | --- |
| Late creative LUT on a developed image | Cheap and easy to compare | Cannot supply pre-development exposure for physical transport. Legacy comparison only. |
| Existing identity records / another fitted 3x3 | Fast controls; existing tests | Identity is uncalibrated; old fit failed. Preserve controls, do not restart the rejected fit. |
| Full spectral image and custom inverse solve | Rich explicit hypotheses | Underidentified input, prior failed qualification and high cost. Remains parked. |
| Established forward reference plus a compact exposure mapper | Separates mechanisms and offers practical runtime | Requires domain, illumination, error, asset-rights and readout review. Recommended candidate route, not yet qualified. |

## Proposed Native Architecture

```text
SceneInput (unchanged signed relative color)
  -> explicit user/illumination assumptions and film-reference normalization
  -> FilmExposureMap (effective nonnegative incident bands + domain diagnostics)
  -> optional optical/halation transport in a declared exposure representation
  -> negative OR reversal material development (separate process semantics)
  -> typed material state (effective density records OR qualified dye basis)
  -> negative scan interpretation / optical print OR reversal transmission readout
  -> explicit output color/gamut/view encoding
```

This is our proposed interface organization, not a port of external stage code.
The future module contracts must name approximation domains and evidence status.

1. **Exposure mapping:** candidate-specific conversion, fixed normalization,
   separate Film EV and unknown/declared illumination handling. No histogram-based
   stock retuning. Identical supported input exposure gets identical local response.
2. **Material development:** stock/process curves with exposure direction,
   base/minimum density, support and tail policy. Increasing negative and decreasing
   reversal curves are not the same curve followed by positive-image inversion.
3. **Color interactions:** sensitivity overlap, nonlinear material response and
   readout are evaluated before adding an optional interimage model. A measured
   neutral curve may already include interactions; preserve it when evaluating an
   added model rather than double-counting contrast. Unknown coefficients stay off.
4. **Material representation:** effective Status M/A records are explicitly typed.
   They cannot be fed directly into an isolated-dye spectral summation by renaming
   their channels. A dye basis needs separate evidence/qualification.
5. **Readout:** negative scan interpretation and optical printing are explicit
   alternatives. Printing exposes/develops another material; reversal can be viewed
   through transmission. The first authored diagnostic readout remains labeled as
   such, not described as a calibrated scanner or disguised as final print optics.
6. **Spatial effects:** retain separate switches/identities. Halation adds bounded
   returned exposure before applicable development; grain placement must follow its
   own reviewed material model. Lens diffusion, scanner blur and display glow must
   not be conflated under one late bloom control. Reuse prior reference findings,
   not the rejected orange-object promotion or old screen overlay.

Image analysis is optional context for exposure recommendations, reliability,
diagnostics and evaluation planning. Do not require semantic segmentation or a
large feature cloud to implement the local material response. Qualify additional
measurements only when a named module needs them.

## Proposed First Implementation Batch

### M1: Contracts And Two Material Controls

- Define `FilmExposureInput`, typed `MaterialState` and `Readout` contracts, and a
  versioned stock schema carrying source, units, process and evidence status.
- Reuse existing density numerical work behind its named identity control; keep
  current behavior/goldens unchanged. Add a separately versioned curve evaluator
  accepting either monotonic direction, with declared zero-exposure and unsupported
  tail behavior. Do not infer D-max from the last visible point of a truncated plot.
- Reuse audited Portra data. Audit/transcribe E100 only where necessary, validating
  axes, record identity and conditions rather than hand-authoring a stronger look.
- Test material densities and explicit diagnostic readouts on exposure/color ramps.
  No shipping changes and no claim of complete film-layer calibration.

### M2: One Established Mapping Candidate, Not Another Solver Survey

- Subject to asset/dependency review, evaluate the pinned chromaticity-table forward
  mapper as an offline candidate. Reuse the existing known-spectrum COL benchmark,
  held-out splits, illuminant/tail stress and failure history; no fit to the lamp.
- Separate positive valid-domain colors, above-one intensities, negative RGB with
  usable tristimulus values, and nonpositive-Y/invalid chromaticities. Quantify which
  real samples need an explicit domain policy. The Fuji's 12,047 negative-Y samples
  cannot silently become zero light or a different color. No blanket `max(rgb,0)`.
- A proposed established gamut/noise-domain treatment must be reviewed as an
  approximation, with affected samples and continuity/exposure tests. If the mapper
  is not qualified for a sample, report that fact; do not fill it with a fake hue
  and present a complete render as physically supported.
- Require explicit input/reference-white/illumination handling and intensity scaling.
  Test the candidate's own clipping/remapping, not only its ideal interior samples.
- Report held-out record EV errors using the existing benchmark's fixed comparison
  gates, and separate hypothesis error from LUT approximation error. Passing against
  model-derived targets is not proof of camera/film calibration or metamer recovery.
- If suitability fails, document the specific domain/evidence gap once. M1 remains
  useful; do not revive the parked solver or compensate with stronger color/glow.

### M3: First Controlled Photographic Comparison

- With a reviewed mapping/domain policy, render Portra and E100 on daylight,
  reflective highlights and night input using the verified runner. Add a genuine
  CFA skin control when available; the unsupported sRAW is not substituted silently.
- Keep scene/film/view EV separate. Compare fixed exposure brackets, material state
  and selected crops, with scan/print/readout choice explicit. No exposure matching
  to Lightroom, automatic whitening or extra complete ACES tone transform.
- Review skin, foliage, sky, bright sources, hard shadows, color stress and black
  transitions. Keep numerical and visual acceptance separate. Record improvement,
  regressions, approximation scope and an accept/revise/hold decision.
- Only then schedule exposure-first halation integration, material grain refinement,
  stock expansion and app preview/export/preset migration as separate batches.

M1 and M2 may progress together after review because synthetic material testing
does not require perfect RGB mapping. M3 must not claim a qualified complete image
while hiding M2's unsupported-domain samples.

## Efficiency And Exit Conditions

Reference computation stays offline on known spectra, small grids or chunks.
Evaluate the compact mapper without per-pixel runtime spectral optimization or
large wavelength image buffers. Cache by stock/process/mapping/illumination identity;
do not bake an entire exposure/print/spatial pipeline into one uninspectable LUT.
Fast preview approximations need their own error checks, not automatic equivalence.

Use the active build, read-only RAWs, one shared research dependency cache, sequential
guarded producers, a declared 64 MiB artifact budget, the 1 GiB aggregate ceiling
and 5 GiB reserve. Retain metrics plus a few reviewed comparisons, not full exports
for every experiment. Timing is reported, not a machine-load-sensitive blocker.

Exit from this review: a concrete implementation scope and candidate reuse decision
for approval. Exit from the proposed batch: two typed material paths, a measured
mapping/domain verdict and fixed-scale photographic evidence. No claim of exact
stock chemistry, no new solver and no automatic app promotion.

No render, benchmark, dependency install or test suite ran in this source-review
turn. Existing passes remain historical, not tests of this proposed emulation.
