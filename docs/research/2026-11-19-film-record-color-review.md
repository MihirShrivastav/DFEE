# Film-Record Color Review

Date: 2026-11-19. Branch: `scene-analysis-v2`.
Status: COL-01A approved, implemented and validated; single candidate rejected.
Results: [worklog](film-rendering-worklog.md#col-01a-validation-and-decision).
Reproduction/API: [benchmark contract](film-record-benchmark-v1-contract.md).

## Goal

Replace the untested assumption that ProPhoto channels ARE film records with a
bounded, reproducible comparison against published-sensitivity-derived targets.
First build an offline benchmark. Do not fit attractive colors to the car image,
invent chemical coupling, or change renderer defaults before the evidence exists.

The user confirmed on 2026-11-19 that no gray-card/ColorChecker RAW captures are
available. This does not block the benchmark. It DOES prevent claiming a measured
camera/film exposure calibration. CAL-01/CAL-02 remain open.

## What Is Verified In This Checkout

- `profiles/experimental/portra_400_density_v0.yaml` has an IDENTITY record matrix.
  Native material evaluation multiplies signed ProPhoto RGB by that matrix before
  its explicit record floor and exposure-to-density curves.
- Matrix rows must currently be nonnegative and sum to one. These are prototype
  domain/neutral-preservation constraints, not established film sensitivity.
- The local coupling term is `c*(activity_i-mean_activity)`, with tanh activity and
  c in 0..0.25. Default is OFF. Its coefficients are not fitted interimage data.
- SH-01 solves the unsupported-tail numerical plateau as an authored opt-in toe.
  OUT-01 supplies a neutral reference output. Neither establishes colored-record
  behavior, dye absorption or true scanner response.
- Technical RAW is as-shot-white-balanced, camera-profile-converted relative
  ProPhoto/D50. It is not a recovered spectral scene or absolute film-plane exposure.
- `develop_scene_linear` deliberately does not apply the separate Adobe/Lightroom
  baseline exposure machinery. `profiles/raw/baseline_exposure.yaml` has older
  digital-parity offsets, including +0.29 EV for the two Nikon model entries used
  by the current examples. That table is not a measured film exposure calibration
  and must not be silently injected into this path.
- `E:/new_raws` includes matching-name TIFFs as well as NEFs. File pairing alone
  does not establish edit-free development, camera profile, ICC correctness,
  geometry or a known neutral target. The existing parity scorer checks some of
  these conditions; it is not an absolute radiometric calibrator.

## Source Evidence And Interpretation

[Kodak E-4050, January 2025](https://www.kodakprofessional.com/sites/default/files/2025-07/e4050.pdf),
page 4, was visually rechecked against the existing rendered page. Its sensitivity
plot names yellow-, magenta- and cyan-forming records. Coordinates are log
sensitivity versus wavelength, under a stated exposure/density criterion. Use the
blue/yellow-forming, green/magenta-forming and red/cyan-forming correspondence;
do not infer channel identity from vector-path order or graph position alone.

The footnote defines sensitivity via reciprocal radiometric exposure. A proposed
integration must therefore use compatible energy-based spectral units, not add a
photon weighting factor without changing the sensitivity convention. These are
effective responses at the published criterion, not complete layer chemistry.
The two spectral-dye-density traces are minimum and midscale-neutral densities,
not three isolated dye-absorption functions. They cannot determine dye mixing or
inter-record development coefficients.

Keep the already reviewed PDF SHA-256:
`70b15171673c5d01505f58ace448995ad72acbe5e401d1966563a61ac0712838`.
The next extractor must validate chart axes, record identities and path support,
not reuse the characteristic-curve path selector for a different chart.

Other primary references reviewed:

- [CIE 1931 2-degree observer dataset](https://cie.co.at/datatable/cie-1931-colour-matching-functions-2-degree-observer):
  candidate XYZ integration reference, with published metadata/checksum. Pin the
  actual dataset, illuminants, wavelength units and integration procedure.
- [BabelColor's chart measurements](https://babelcolor.com/colorchecker-2.htm):
  candidate measured reflectance corpus. Its chart formulation/version matters;
  averaged pre-November-2014 measurements are not measurements of a user's current
  chart. Audit download terms before bundling any data.
- [Jakob and Hanika 2019](https://rgl.epfl.ch/publications/Jakob2019Spectral):
  established RGB-to-spectral upsampling approach, relevant if a reconstruction
  experiment is later justified. It supplies suitable reflectance hypotheses,
  not unique recovery of actual light spectra.
- [Colour's Meng2015 recovery API](https://colour.readthedocs.io/en/develop/generated/colour.recovery.XYZ_to_sd_Meng2015.html):
  exposes observer and illuminant assumptions explicitly. Such methods require
  domain checks; arbitrary signed/unbounded RAW RGB cannot simply be treated as
  bounded surface reflectance. No new runtime dependency is proposed here.

## Approaches Compared

| Approach | Benefit | Main limitation / decision |
| --- | --- | --- |
| Author a pleasant 3x3 matrix by eye | Fast visible difference | No identified target; reject as calibration |
| Fit from neutral characteristic curves alone | Existing evidence available | Neutral curves cannot identify off-neutral record response; reject |
| Reconstruct a spectrum at every image pixel | Can exercise a spectral model | Underidentified, illuminant/reflectance assumptions, RAW domain issues and CPU/memory cost; defer |
| Project known spectra offline, then compare compact RGB models | Traceable target and measurable approximation error | Targets remain model-derived, with plot/tail/illumination uncertainty; recommended |
| Fit paired RAW/film chart brackets with characterized output | Strongest reproduction evidence | No controlled captures available; retain as future calibration requirement |

Known spectra avoid needing RGB-to-spectrum reconstruction in the FIRST benchmark:
compute both colorimetric RGB and film-record targets from the same spectrum.
RGB ambiguities can then be exposed rather than hidden behind one reconstruction.

## Proposed COL-01A Benchmark

### A. Evidence Fixtures

Extract the three published log-sensitivity paths into a versioned research fixture
with PDF hash/page, chart axes, units, record mapping, wavelength support and
digitization precision. Store plotted support separately for each record. Never
call zero outside a traced path a measured zero. Unsupported wavelength tails need
explicit sensitivity bounds/assumptions in the report; if they dominate a result,
mark it inconclusive rather than fitting around them.

Retain the existing 30 characteristic-curve samples unchanged. No claim of a new
Kodak measurement, spectral dye decomposition or physical chemical calibration.

### B. Forward Spectral Reference

For known reflectance R, declared illuminant I and effective sensitivity S:

```text
record_exposure_i = integral I(lambda) * R(lambda) * S_i(lambda) d_lambda
```

Compute XYZ and technical ProPhoto input separately using the pinned observer,
illuminant and declared adaptation to D50. Start with D50 as a computational
reference matching the working PCS; do not claim the datasheet's daylight is
therefore measured D50. Normalize record gains ONCE at the declared reference
neutral as an explicit model assumption. Do not rebalance targets independently
for every patch or illuminant to force neutral results.

Use bounded synthetic spectra/reflectances first, then a permitted measured
reflectance set. Fit under the reference illumination; reserve different spectra
and illuminants (daylight variation/tungsten) as separate stress tests. The
as-shot-WB RAW pipeline has not retained a unique illumination spectrum, so a
single white-balanced-RGB matrix may be incapable of matching those stress cases.
Document that limitation rather than inventing a scene-wide chemistry adaptation.

### C. Compact Approximation Comparison

Compare the current identity matrix with ONE nonnegative, row-normalized 3x3 fit,
using an established constrained solver offline. A signed least-squares fit may
be reported as a diagnostic representability bound, but must not bypass the native
record-domain guard or become a shipping alternative in this milestone.

Evaluate held-out spectra, not merely exposure copies of training patches.
Record median/p95/maximum per-record exposure error, hue/spectral families,
neutral preservation, nonpositive projections and illumination/tail sensitivity.
Relative errors near black must use an explicitly declared exclusion/floor and
report excluded samples. Do not use display Delta E as a chemical accuracy metric.

Run any candidate through BOTH diagnostic and neutral-density outputs with the
same controls. Neutral output must not conceal a material color regression.
Keep experimental coupling OFF: sensitivity overlap and development interaction
are different mechanisms; this dataset cannot identify both simultaneously.

### D. Separate RAW Exposure Audit

Inventory paired NEF/TIFF metadata and identify what is actually known. A future
explicit camera-reference offset can be proposed only with declared provenance.
Do not repurpose a Lightroom appearance fit as lux-seconds or film-plane exposure.
No automatic +1 EV, median normalization or stock-curve changes are part of this
audit. Missing chart captures leave absolute calibration open, not the whole task
blocked. Native C++ remains the eventual runtime; offline extraction/fitting tools
may use Python without becoming desktop/Python-service dependencies.

## Gates And Stop Rules

| Step | Current state | Exit |
| --- | --- | --- |
| COL-01.1 Research and proposal | Complete; approved | This document and worklog |
| COL-01.2 Fixtures and reference benchmark | Complete | Source/units/support verified; reproducible reference; no rendering defaults changed |
| COL-01.3 One constrained fit and held-out evaluation | Complete | One candidate evaluated; both D50 gates fail |
| COL-01.4 Separate integration decision | Complete: reject this candidate | No renderer/profile deployment; next representation requires review |
| CAL-02.1 Paired-file metadata audit | Complete; calibration still open | TIFF Adobe processing identified; no absolute calibration claim |

Proposed gates before an integration proposal:

- Wavelength integration and normalization use finite values, declared units,
  source hashes and explicit support. Neutral/zero/gain equivalence tests pass;
  synthetic input exposure scaling doubles each reference record without clipping.
- Neutral row sums agree with one within 1e-5; no hidden negative-RGB clipping.
- Predeclare the held-out spectral split. Seek at least 20% lower median record
  exposure error than identity, with no worse p95. For a zero-error identity
  subset, require nonregression rather than a percentage improvement. Report
  maximum/error families even when the aggregate passes.
- An apparent gain that reverses under documented tail assumptions is not enough
  to accept a fit. Illuminant stress failures are reported separately, not hidden
  by re-white-balancing the target. Thresholds are engineering selection criteria,
  not measured stock-accuracy guarantees.
- Preserve native baseline PNG hashes, SH-01/OUT-01 fixtures and source RAWs.
  A future renderer experiment requires a new opt-in profile/version and fresh
  Debug/Release checks; never overwrite the original identity profile.
- Try one constrained candidate. If it fails, record why the compact model is
  inadequate and propose the next representation. Do not repeatedly hand-tune
  the matrix, coupling, toe or output exposure against these NEFs.

Deliverable for the first approved implementation: evidence fixture, reproducible
offline benchmark/report and a fit/no-fit decision. NOT a finished Portra renderer,
new desktop mode, installer build or calibrated-camera claim.
