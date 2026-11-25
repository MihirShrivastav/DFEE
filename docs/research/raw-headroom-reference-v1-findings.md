# RAW Headroom V1 Findings

Date: 2026-11-25. Branch: `scene-analysis-v2`.
Decision: **accept the offline experiment and narrow code-headroom result;
HOLD general RAW/app promotion**. No stock/default/saved-edit behavior changed.

## What Was Tested

Implemented the [approved plan](raw-headroom-candidate-v1-plan.md), using one
decoder with existing, fixed/scaled and deferred-normalization modes.
[Contract, schemas and startup commands](raw-headroom-reference-v1-contract.md).
No second decoder, reconstruction, auto exposure, whitening or film effects.

Actual LibRaw open_bayer fixtures passed five grouped checks: known black/colored/
neutral/above-white patches with unchanged input storage; flat incident-code
doubling; nonzero black correction and its denominator; invalid input rejection;
and measured ramps, impulse, hard edge and fine-pattern differences. The output
LUT is identity across all 65536 codes in qualified fixed modes. These checks do
not establish photographic superiority or radiometric calibration.

Eight new Python checks, 21 baseline checks, 11 exposure-reference checks and 44
exposure/HAL/storage regressions pass: **84 Python tests**. All nine rebuilt Release
native CTests pass in 38.54 seconds. The final synthetic assay also verifies its
read-only pre-interpolation maxima against known fixture codes.

Four real RAWs completed all three modes, sequentially, with the same matrix,
geometry and fixed-mode denominator. All four existing-control full-camera
fingerprints match the preceding exposure audit exactly. Fixed-EV ACES overviews
and selected native-scale crops were actually opened, including all four overviews,
the lamp, night sign, forehead, chrome and all four maximum-difference crops.

## Useful Result: Narrow Processing Headroom

The Canon portrait sRAW retains **62 green samples above nominal white**, with
maximum **1.0377830**, instead of 62 samples clipped to one. Its denominator stays
16383 and the decoded peak remains 17002 code units. The fixed/scaled and existing
controls agree on this case; mean camera difference from deferred normalization
is 0.000002185. Other channel differences stay below one 16-bit normalized output
unit; only those 62 green samples exceed that unit.

The maximum-change crop is at source coordinate `(1380,5395)`, on the textured
garment, **not the forehead**. The real-image and forehead comparisons show no
meaningful global exposure or skin improvement. This is preservation of already
decoded sRAW values, not recovery of clipped sensor amplitudes or spectra. Keep
the result and implementation; do not sell it as a broad portrait fix.

## Important Limit: Above White Is Not Automatically Headroom

The first real run produced candidate values above one in the night and car.
Read-only full-image integer maxima were then measured immediately before
pre_interpolate, without changing the candidate settings or its pixels:

| Case | Actual pre-interpolation channel maxima | Fixed nominal denominator | Candidate maximum RGB |
| --- | --- | ---: | --- |
| Night | 3839 / 3839 / 3839 / 0 | 3840 | 1.4226563 / 0.9997396 / 1.0552083 |
| Reflective car | 15375 / 15375 / 15375 / 15375 | 15375 | 1.3440651 / 1.0000000 / 1.4777236 |

Both observed candidate camera fingerprints exactly match the originally rendered
candidate. The night's maximum red output corresponds to **5463 codes**, despite
all pre-interpolation channels being at most 3839. The car similarly produces
values above its entire input maximum. These are interpolation-stage overshoots,
not brighter captured source samples rescued from normalization clipping.

This does not establish that every overshoot or every baseline pixel is wrong.
It establishes that treating all candidate above-one values as returned physical
headroom would be incorrect, especially for a future light-transport source.

The existing and fixed/scaled night denominators differ by one code, 3839 versus
3840. That small change also affects some interpolation choices. It must not be
explained as a large frame-exposure correction. Comparing candidate primarily
with fixed/scaled control isolates deferred normalization from that convention.

The [versioned LibRaw CIELAB calculation](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/demosaic/ahd_demosaic.cpp#L23)
uses an integer-range-referenced nonlinear transform for homogeneity calculations;
[X-Trans processing](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/demosaic/xtrans_demosaic.cpp)
also uses it. This supports the inference that changing numerical range can
change interpolation decisions, not just quantization. No claim is made that
this one calculation uniquely explains every changed pixel.

## Full-Resolution Differences

Camera-coordinate errors against fixed/scaled control; not display errors or
ground-truth image-quality scores. P99 is the upper bound of a 1/65536 histogram
bin; all relevant quantiles are in range.

| Case | Mean absolute error | P99 upper bound | Maximum absolute error |
| --- | ---: | ---: | ---: |
| Night | 0.000326888 | 0.00355530 | 0.45629734 |
| Portrait | 0.000002185 | 0.00001526 | 0.03778303 |
| Reflective car | 0.000100610 | 0.00195313 | 0.68926542 |
| Lighthouse | 0.000083681 | 0.00152588 | 0.06418646 |

In synthetic non-clipped patterns, maximum camera differences were approximately
0.000211 for the ramp, 0.000163 for the hard edge and 0.000161 for the fine pattern.
The above-white impulse differs by 0.2210 at its source, as expected when one
control clamps it. Do not apply flat-interior quantization tolerances to all
real edges or infer quality from a lower global mean.

## Visual Review

- Overall zero-EV darkness/contrast is essentially unchanged across modes. This
  experiment does not fix camera middle-gray placement or turn the view into log.
- The night lamp remains flat purple at -2/0/+2 EV. No missing channel color or
  source brightness was recovered; no cosmetic whitening hides the failure.
- Native night sign/metal crops retain the existing noise/color-edge issues.
  Candidate differences are localized; no clear broad improvement is established.
- Portrait skin and forehead texture are effectively unchanged. The affected
  garment samples are not evidence of recovered skin highlights.
- Chrome/paint and lighthouse architectural edges remain recognizable without a
  newly obvious broad halo or whole-image wash in the selected views. That visual
  observation is **not** clearance of the measured interpolation overshoots.

There is no matched-exposure photographic ground truth here. Do not label a
changed edge automatically better or automatically an artifact based only on
its disagreement with the old renderer.

## Decision And Next Segment

Keep the reference code, synthetic fixtures, reports and narrow sRAW benefit.
**Do not promote `deferred_normalization_v1` as a general RAW baseline or feed its
interpolated overshoots straight into physical halation transport.** The proposed
normalization ordering remains useful; simply bypassing scale_colors is not a
qualified general implementation of it.

Stop this candidate at the approved review gate. No decoder-setting sweep,
exposure matching, stronger glow or compensating film curve is justified by these
results. A future headroom integration would need a demosaic-aware precision and
range contract; the current experiment does not solve that engineering problem.

Next major segment is the controlled camera-to-film effective-record interface,
using BASE-01A as the declared diagnostic reference and carrying its input
reliability limits. Review the meaning of scene placement and independent
negative/reversal responses before implementation. Do not call signed ProPhoto
coordinates nonnegative film-band energy or reopen the rejected record matrix /
parked spectral solver under a new name. Absolute camera calibration remains
unknown and is not inferred from these scenes.

## Evidence And Storage

- Full corpus: `test-outputs/base01-headroom-real/report.json` and four case/native
  JSON reports. The main report deliberately retains numerical HOLD-pending-review
  status; the separate committed review record is the manual decision.
- Main-run native executable SHA-256:
  `3c4dacb4fe205dc0f39929756864fca258c9c00dea153d77a5c9b2e0245c9df9`.
- Stage attribution: `base01-headroom-night-stage/report.json` and
  `base01-headroom-car-stage/report.json`; both candidate fingerprints match the
  earlier render. They add observation only, not another rendering candidate.
- Final synthetic assertions: `base01-headroom-synthetic-verified/report.json`.
  Earlier synthetic runs are retained as small historical JSON, not substituted
  for the final assertion set.
- Python results: `base01-headroom-unit-final`,
  `base01-headroom-baseline-regression`, `base01-headroom-exposure-regression`.

All 16 comparison PNGs remain under the four main-run case directories, with
hashes and dimensions in their reports: four overviews plus named native and
maximum-difference crops. Native float PFM proxies/crops are **pruned**. Each native
directory has a SHA-256/size retention manifest listing those missing regenerable
files (44 PFM files in total). All 16 PNG hashes were rechecked and all 44 manifest
entries verified absent after review. Do not confuse historical PFM report paths
with currently available maps.

Main-session peak was **94467790 bytes (90.09 MiB)**, below the 192 MiB budget.
Cases took 29.10..45.23 seconds, informational only. Small additional stage/unit
sessions stayed within 4 MiB guards. Final generated aggregate is approximately
150.43 MiB, with 20.66 GiB free on D:. No RAW copies, duplicate build trees,
dependency environments or C: bulk test outputs. Pruning was explicit and limited
to validated generated PFM names, not source photos or visual references.
