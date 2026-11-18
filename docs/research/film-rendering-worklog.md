# Film Rendering Worklog

Branch: `scene-analysis-v2`. Updated: 2026-11-18.

This is the current task/decision register. Read it before starting another film
rendering iteration. Detailed existing behavior is in
[the density contract](density-prototype-v0-contract.md); the broader direction is
in [the RAW-first roadmap](2026-11-18-film-rendering-upgrade-roadmap.md).

## Current Goal: SH-01

Remove the research renderer's artificial low-exposure plateau so distinct,
positive scene exposures can produce distinct shadow output, without scene-wide
auto-brightening, negative densities, raised zero-input blacks, or hidden changes
to the default renderer. Do not claim sensor detail recovery or calibrated Portra.

Status: SH-01A approved by user; opt-in implementation in progress.
Baseline renderer, stock profiles, desktop and installer remain unchanged.

## Completed Baseline

| Commit | Completed work | Remaining limitation |
| --- | --- | --- |
| `f5e9357` | Explicit scene-linear RAW development and diagnostics | Not absolute scene radiometry |
| `dbb6416` | Wide-gamut analysis and source-traced density prototype | Effective records, not fitted spectral layers |
| `f60a054` | Separate material/view APIs and optional gray-card reference aim | Constant low tail still destroys gradation |

These stages exist. Do not reimplement them to solve the shadow task. The current
shipping appearance pipeline remains unchanged; this work concerns the standalone
RAW density prototype, not a Lightroom TIFF or desktop-default migration.

## Verified Root Cause

1. `FilmDensityPrototype::density_at` returns the first knot's density for EVERY
   exposure below it. The first interpolation slope is zero to join that plateau.
2. `diagnostic_positive` subtracts that same first density as its base. Densities
   at/below it become exact black. The first sample is not established as D-min.
3. Consequently, increasing output-view exposure cannot restore gradation. Film
   Exposure moves some inputs into support, but also changes the whole negative;
   it is not a fix for a defective unsupported-tail policy.
4. For the identity record matrix, EV0 and the default reference, the cutoff is
   `0.18 * 10^(-3.44 - (-1.44)) = 0.0018` per effective record, approximately
   6.64 stops below assumed middle gray. This is a model cutoff, NOT sensor black.
5. Nonpositive effective inputs and the existing 1e-12 numerical floor are separate
   limitations. Do not describe those inputs as recoverable positive exposure.

Rechecked saved reports: first NEF, 1024x682, default placement has 107112 low-tail
record evaluations. Red density aim 0.82 has 183726. These are not unique-pixel
counts and do not measure recovered detail. Changing the reference alone did not
solve SH-01.

## Evidence And Limits

- [Kodak H-740, Basic Photographic Sensitometry](https://www.kodak.com/content/products-brochures/Film/Basic-Photographic-Sensitometry-Workbook.pdf)
  distinguishes film minimum density/base plus fog or stain from exposure-dependent
  image density. This supports separating base from image density, not a particular
  Portra toe coefficient.
- [Kodak E-4050, January 2025](https://www.kodakprofessional.com/sites/default/files/2025-07/e4050.pdf),
  page 4, supplies our neutral Status M curves. It also has a spectral minimum-density
  plot. A spectral trace is not directly interchangeable with the three Status M
  base densities; do not sample three arbitrary wavelengths and call them records.
- [SciPy's PCHIP reference](https://docs.scipy.org/doc/scipy/reference/generated/scipy.interpolate.PchipInterpolator.html)
  describes shape-preserving interpolation and continuous first derivatives.
  This is numerical-method evidence, not film calibration or a new runtime dependency.
- The current ten-knot transcription does not establish exact unexposed record
  bases, sub-support toe shape, or noise visibility. Arbitrary RAW photos cannot
  identify those quantities. Preserve the PDF checksum/source samples.

## Approaches Reviewed

| Approach | Advantage | Reason to accept or reject |
| --- | --- | --- |
| Wait for controlled low-exposure/base measurements | Strongest stock identification | Retain as calibration requirement; cannot fix this prototype immediately with present data |
| Lift shadows or change output brightness only | Small implementation | Reject as SH-01 fix: identical densities remain identical |
| Linear continuation below first knot | Preserves a slope | Reject: unbounded continuation eventually produces negative optical density |
| Broad sigmoid refit of all knots | Smooth global curve | Defer: unnecessary global changes and too many fitted assumptions |
| Explicit asymptotic toe plus separate base | Bounded, local change; testable | Recommended opt-in authored experiment, NOT measured Portra behavior |

## Proposed Experiment: SH-01A

Keep the constant-tail baseline selectable and unchanged by default. Add one
versioned opt-in policy, provisionally `authored_asymptotic_toe_v1`. No GUI sliders,
global-statistics dependency or broad profile migration in this task.

For each record, let `(x0, D0)` and `(x1, D1)` be its first two published knots.
Propose `m0 = (D1-D0)/(x1-x0)` and an authored rate `k = ln(10)`:

```text
base_estimate = D0 - m0/k
image_density(x <= x0) = (m0/k) * exp(k * (x-x0))
total_density = base_estimate + image_density
```

The chosen rate makes the extrapolated image density proportional to effective
exposure below support. That is an explicit modeling assumption, not an assertion
that Portra has a measured linear toe. Reject profiles with nonpositive initial
slope, negative base estimate or an invalid join; do not silently clamp them.

Match the first Hermite slope to `m0` and validate monotonicity across the first
interval. Preserve every published knot and the existing interpolant from the
second knot onward. Retain the upper tail unchanged. The new base must also be
used in the authored positive view/reference normalization; otherwise the new
material shadow values will still be cut to black.

Carry excess/image density independently of rounded total density into the view.
Near base, subtracting two float total densities can erase the very differences
being preserved. Define true zero/nonpositive-input handling explicitly; do not
let the numerical exposure floor create a glowing black. Report the policy,
estimated bases, join slopes/rate, affected records and remaining floor counts.
An extrapolated response is not a recovery measurement.

Changing the view base may change output above the toe even when material curves
there are unchanged. Measure and disclose that difference; do not promise whole
image parity for the NEW opt-in mode. Baseline parity remains mandatory.

## Planned Work And Acceptance Gates

| Step | Status | Deliverable / gate |
| --- | --- | --- |
| SH-01.1 Investigation and proposal | Done; approved | This register, source review, root cause and bounded candidate |
| SH-01.2 Material and view implementation | Done | Explicit opt-in policy; stable image-density boundary; validation and report contract |
| SH-01.3 Synthetic tests | Debug and Release passed | Checks below active in both Debug and Release |
| SH-01.4 Fixed RAW comparison | In progress | Two existing NEFs, same controls, PNG/JSON, visual inspection and before/after metrics |
| SH-01.5 Decision and handoff | Not started | Accept as authored experiment or reject with reason; commit findings and move to next issue |

Synthetic acceptance:

- Exact zero input remains exact output black; no negative/nonfinite density or
  output for signed inputs, extreme controls or very small positive inputs.
- A 0.5-stop positive neutral wedge from -14..-6 stops relative to 0.18 has
  strictly ordered positive-view values in every record at default view controls.
  Do not require strict separation in quantized 16-bit output at arbitrary depth.
- All source knots agree within 1e-6 density; material results from the second knot
  upward agree with baseline within 1e-6. No polynomial undershoot/overshoot.
- Analytic left/right join derivatives agree within 1e-5 density per log-H unit;
  the toe is monotone and tends toward its declared nonnegative base.
- Film Exposure equals input gain (within existing 1e-5 test tolerance for
  non-floored inputs); reference gray stays 0.18 in the zero-EV view within 1e-5.
- View controls never alter material data. Changing composition does not alter
  the same local patch. Invalid policy/profile/control combinations fail clearly.
- Baseline PNG hash stays identical; existing golden images are not re-recorded.
  New tests throw in both configurations. Report the separate legacy Debug failure.

Real-file acceptance:

- Use `E:/new_raws/0905196799.nef` and `E:/new_raws/0992086920.nef` with matching
  reference, exposure, coupling, view and sampling. Preserve originals and prior
  outputs; use new destinations.
- Compare shadow pixel/record counts separately, material/view zero counts,
  shadow-level separation and neutral/chroma changes. Low-tail occupancy need NOT
  decrease: the policy now evaluates those exposures rather than moving them.
- Inspect car underside, dark foliage, lighthouse shade and hard shadow boundaries.
  Do not reward broad brightening, fabricated color, blur or lifted sensor black.
- Exact PNG read-back, diagnostic provenance and finite outputs must pass.
  Record material/view timings; no production-speed claim from these proxies.

## Stop Rules

- Evaluate ONE candidate and at most one bounded correction for a numerical or
  seam defect. No open-ended fitting to make the car photograph attractive.
- If the math gates pass but the appearance is poor, record that outcome and keep
  the mode experimental. Return to output/color calibration, not repeated toe tuning.
- Reopen a recorded decision only with a new failing test, new measurement or
  an explicit user change of direction; document that evidence and affected issue.
- After each slice, update statuses, commit ID, test commands/results and the next
  action here. Keep detailed contracts elsewhere; avoid copying all history again.
- No desktop integration, installer rebuild, noise-recovery claim or calibrated
  stock claim is an exit condition for this shadow milestone.

## Open Issues And Order

| ID | Issue | Status / next action |
| --- | --- | --- |
| SH-01 | Artificial shadow plateau and incorrect base subtraction | Current task; review SH-01A, then implement/tests/compare |
| CAL-01 | Actual base densities and low-exposure sensitometry unknown | Needs controlled evidence; authored toe does not close this |
| CAL-02 | RAW gray/exposure-to-log-H calibration unknown | Keep reference explicit; seek paired gray-card/bracket measurements |
| COL-01 | Identity effective-record basis and unmeasured coupling | Next material-calibration review after bounded shadow experiment |
| OUT-01 | Authored positive view is not scanner/print characterization | Review alongside colored-record targets; do not stack ad hoc grades |
| NUM-01 | Signed/zero records, exposure floor and near-base precision | Test within SH-01; keep projection counts visible |
| TEX-01 | Density-domain grain and pre-development spatial effects absent | Deferred until pointwise material/output boundary is stable |
| PERF-01 | Serial prototype not interactive-speed validated | Deferred optimization/LUT comparison after model gates |
| INT-01 | No desktop opt-in, export parity or installer integration | Deferred until quality/performance gates pass |
| TEST-01 | Known legacy Debug toe assertion remains unresolved | Separate regression investigation; do not weaken it for this task |

## Decision Log

- 2026-11-18: Rechecked `f60a054` code and saved reports. Keep reference placement,
  Film Exposure and output-view exposure separate. No median normalization.
- 2026-11-18: Recommend a versioned authored asymptotic toe rather than pretending
  the first plotted density is measured film base. Await user review before code.
- 2026-11-18: User approved SH-01A. Implemented one candidate with separate
  double image density, analytic derivative/validation and explicit CLI/report
  policy. New Debug tests and all six Release targets passed. No toe retuning.

Next action: finish fixed RAW comparisons, record neutral/color limitations and
accept or reject the authored experiment. Do not begin a second toe candidate.
