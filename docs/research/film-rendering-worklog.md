# Film Rendering Worklog

Branch: `scene-analysis-v2`. Updated: 2026-11-19.

This is the current task/decision register. Read it before starting another film
rendering iteration. Detailed existing behavior is in
[the density contract](density-prototype-v0-contract.md); the broader direction is
in [the RAW-first roadmap](2026-11-18-film-rendering-upgrade-roadmap.md).

## Current Goal: COL-01A

Build an evidence-backed film-record benchmark before replacing the identity
record matrix or inventing development coupling. The [color-record review](2026-11-19-film-record-color-review.md)
compares approaches, defines the proposed fixtures/held-out tests and separates
RAW exposure calibration from output brightness.

Status: code/source review complete; benchmark-first implementation proposal
awaiting review. User confirmed no chart RAW captures are available. Known-spectra
reference work can proceed; measured camera/film calibration cannot be claimed.
No renderer/profile changes in this research step. SH-01/OUT-01 are closed scoped
experiments, not candidates for another appearance-tuning cycle.

## Completed Goal: OUT-01

Produce the approved opt-in neutral-density reference output without changing
the negative material, hiding RAW exposure-placement uncertainty, or claiming a
measured scanner. [Decision/acceptance gates](2026-11-18-negative-positive-output-review.md)
and [API/run contract](density-reference-output-v1-contract.md) define the scope.

Status: scoped output milestone complete; Debug density/output tests and all seven
Release targets pass. Matched output-EV0/+1 comparisons preserve material. One
candidate, zero corrective iterations. COL-01 and CAL-01/CAL-02 remain open.

## Completed Goal: SH-01

Remove the research renderer's artificial low-exposure plateau so distinct,
positive scene exposures can produce distinct shadow output, without scene-wide
auto-brightening, negative densities, raised zero-input blacks, or hidden changes
to the default renderer. Do not claim sensor detail recovery or calibrated Portra.

Status: bounded SH-01A experiment complete; accepted as an opt-in engineering
fix, NOT calibrated film behavior. Implementation: `4f1dc4c`. Baseline renderer,
stock profiles, desktop and installer remain unchanged. Current task: OUT-01,
with COL-01 constraints; see the [output review](2026-11-18-negative-positive-output-review.md).
The OUT-01A output milestone is validated and accepted as an authored reference
only. Next focus: COL-01/CAL-02 evidence and model review. Do not begin another
toe or output-tuning candidate merely to brighten an arbitrary photograph.

## Completed Baseline

| Commit | Completed work | Remaining limitation |
| --- | --- | --- |
| `f5e9357` | Explicit scene-linear RAW development and diagnostics | Not absolute scene radiometry |
| `dbb6416` | Wide-gamut analysis and source-traced density prototype | Effective records, not fitted spectral layers |
| `f60a054` | Separate material/view APIs and optional gray-card reference aim | Constant low tail still destroys gradation |
| `4f1dc4c` | Opt-in asymptotic toe and stable separate image density | Estimated base/toe; shadow neutrality and output calibration unresolved |
| `8048b28` | Separate neutral-density reference output and characterization | Authored normalization, not measured scanner or stock color |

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

## Approved Experiment: SH-01A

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
| SH-01.4 Fixed RAW comparison | Done | Two existing NEFs, same controls, PNG/JSON, visual inspection and before/after metrics |
| SH-01.5 Decision and handoff | Done; experimental acceptance only | Accept as authored experiment; findings below; move to OUT-01/COL-01 |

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
| SH-01 | Artificial shadow plateau and incorrect base subtraction | Scoped fix complete in opt-in mode; baseline deliberately retained |
| CAL-01 | Actual base densities and low-exposure sensitometry unknown | Needs controlled evidence; authored toe does not close this |
| CAL-02 | RAW gray/exposure-to-log-H calibration unknown | No chart captures available; propose metadata/reference audit without silently applying digital-parity offsets |
| COL-01 | Identity effective-record basis and unmeasured coupling | Active: COL-01A benchmark-first review complete; implementation pending review; coupling remains unfitted/OFF |
| OUT-01 | Authored positive view is not scanner/print characterization | Neutral reference milestone complete; measured scanner/print characterization remains open |
| NUM-01 | Signed/zero records, exposure floor and near-base precision | Near-base loss/zero glow prevented in authored view; positive sub-floor separation remains unsupported |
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
- 2026-11-18: Accepted `4f1dc4c` as an opt-in gradation/precision fix after fixed
  RAW comparisons. Zero corrective toe iterations. Overall brightness and color
  remain calibration issues. Do not reopen toe tuning just to beautify these photos.
- 2026-11-18: User approved starting the output milestone. Reviewed current math
  and primary scanner/rendering references. Proposed OUT-01A common neutral-density
  reference view, not full exposure inversion or a measured scanner. Record-specific
  neutral tone-scale normalization is an explicit review decision; see output review.
- 2026-11-18: User approved OUT-01A normalization. Separate reference output and
  bounded inverse/characterization tests implemented. Debug density/output tests
  pass. No material fit or global auto-metering was introduced.
- 2026-11-18: OUT-01A passes fixed numerical and RAW gates. Accept one authored
  neutral reference, not a calibrated stock/scanner. Material fingerprints are
  invariant to view/output exposure. Zero corrective iterations; move to COL-01
  and CAL-02 evidence rather than ad hoc brightness/color tuning.
- 2026-11-19: Reviewed identity record mapping, coupling, published spectral curves
  and existing RAW parity machinery. Proposed a known-spectra forward benchmark
  before compact fitting or per-pixel spectral reconstruction. User has no chart
  captures; absolute calibration remains open. No silent Lightroom exposure gains.

## SH-01 Validation And Handoff

Commands: see the [contract build/run section](density-prototype-v0-contract.md#run).
The full regression command was:

```powershell
$env:OMP_NUM_THREADS = '4'
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
```

- New throwing density tests passed in Debug (0.25 seconds) and Release. All six
  Release targets passed (49.11 seconds during other work). This does not resolve
  the previously documented broader legacy Debug assertion, TEST-01.
- Synthetic gates passed: ordered positive -14..-6 stop shadow wedge, zero-input
  black, signed/extreme inputs, near-base precision, analytic C1 join, monotonicity,
  bounded first interval, unchanged knots and upper material response, gray balance,
  exposure/gain equivalence, no composition state, policy/profile validation and
  view/material independence. Tests include totals rounded to base whose separate
  positive image density still produces a positive view.
- Estimated record bases: [0.20429710, 0.63228029, 0.84350340]. These are derived
  assumptions, not new Kodak measurements. Published samples were not changed.
- Fixed controls: EV0, coupling0, viewEV0, exponent1.5, default reference -1.44,
  same half-size decode and 1024x682 preview. Each policy was rendered twice for
  each RAW; all repeated PNG hashes match and exact 16-bit read-back passes.
- Car baseline SHA-256 remains
  `A631A871C31BB197BDC1D3C7803C7D06FAAE8695ED4F231C81E998DB5363AEB3`.
  No legacy golden image was re-recorded.

| QA metric | Car baseline -> toe | Lighthouse baseline -> toe |
| --- | --- | --- |
| Low-tail record evaluations | 107112 -> 107112 | 525 -> 525 |
| Fully black PNG pixels | 32349 -> 0 | 127 -> 0 |
| Zero image-density records (policy-specific definition) | 107322 -> 0 | 525 -> 0 |
| Fixed shadow-mask pixels | 71739 -> 71739 | 948 -> 948 |
| Occupied mean-RGB shadow codes | 357 -> 1100 | 241 -> 433 |
| Mean shadow linear-sRGB Y | 0.00004345 -> 0.00097892 | 0.00009137 -> 0.00118355 |
| Mean mapped shadow RGB spread | 0.00006247 -> 0.00080238 | 0.00017269 -> 0.00105892 |

All effective records in these proxies were positive. New zero black-pixel counts
are NOT permission to lift actual sensor black; exact nonpositive-input black was
verified separately. Code counts and RGB spread are diagnostics, not perceptual
detail/color-accuracy scores. The brighter shadow average alone is not success.

Visual review of both policy pairs shows gradation under the car and in dark
foliage, while the images remain dark overall. No spatial blur operator was added;
hard shadow boundaries remain. Lighthouse changes are subtler, consistent with
its much smaller low-tail occupancy. This is not a finished Portra reproduction.

The neutral diagnostic exposes a remaining limit: at -14 stops, equal ProPhoto
inputs produce approximately [7.217e-6, 5.523e-6, 4.662e-6], relative channel spread
0.354; at -10 stops the spread is 0.353. The baseline has no gradation there (all
zero), but already has 0.351 spread at -6 stops versus the new mode's 0.344. Gray
at EV0 remains [0.18,0.18,0.18]. Therefore this does not establish neutral shadows.
Do not hide that drift by silently neutralizing records or repeatedly changing toe
coefficients. Investigate the output aim and effective color basis under OUT-01
and COL-01, with reference targets.

Changing the base also affects nonshadow output: at an equal-record +2-stop input,
positive ProPhoto changes from approximately [0.423014,0.424632,0.460858] to
[0.422067,0.423907,0.460189], despite identical material density at that exposure.
This is the documented view-normalization consequence, not a whole-image parity
claim for the opt-in mode.

Unknown, duplicate and missing tail-policy values fail before decode without
creating outputs. Existing output files are rejected before decode and retain
their hash. Serial render/QA times varied substantially with concurrent work;
no speed comparison or interaction-budget claim is supported by these runs.

Final ignored artifacts: `cpp_engine/out/build/sh01-final-car-constant_low.png`,
`sh01-final-car-authored_asymptotic_toe_v1.png`,
`sh01-final-lighthouse-constant_low.png` and
`sh01-final-lighthouse-authored_asymptotic_toe_v1.png`, each with a JSON report.
Initial `shadow-v1-*` images also remain for repeatability checks. No source RAWs
were modified. No desktop or installer rebuild was performed.

## OUT-01 Validation And Handoff

Implementation: `8048b28`. One candidate, zero corrective fitting iterations.
Accepted as the approved neutral reference output only, not a completed scanner
simulation. The diagnostic output remains separately selectable and unchanged.

- Final Debug density/output CTest run passes both targets (0.49 seconds). Final
  Release CTest run passes all SEVEN targets (18.66 seconds), including unchanged
  legacy goldens. The separate broader legacy Debug failure TEST-01 remains open;
  no assertion was weakened or golden image re-recorded.
- Dense 2001-level neutral wedge (-14..+6 stops) and six colored ramps pass finite,
  ordered/continuity and channel-order checks. Gray stays within 1e-5 of 0.18.
  Maximum relative neutral spread is 7.84187e-6 versus the 1e-4 acceptance limit.
- Maximum inverse discrepancy from known model exposure is 3.09644e-5 stops;
  discrepancy against a separate bracketed numerical inverse is 2.96217e-5 stops.
  Source-knot inverse coordinates are exact. Analytic tails, support seams,
  alternate red-reference aims 0.77/0.82/0.87, zero/signed/tiny/extreme inputs,
  malformed samples and invalid controls also pass. These are numerical checks
  against our model, not independently measured physical film accuracy.
- Per-profile inverse table capacity is 110640 bytes for this profile. This excludes
  the copied material/profile and all other process/RAW memory. No full-resolution
  spectral or per-record image planes were added.
- Eight matched NEF previews pass exact PNG read-back: car/lighthouse, diagnostic/
  neutral-reference output, output EV0/+1. Film EV0, coupling0, reference -1.44,
  exponent1.5, authored toe, RAW/proxy sampling and dimensions match.
- Material FNV-1a64 fingerprints match across all four outputs per image:
  car `13731670813434267151`, lighthouse `6426438946411038305`. Density/transmittance/
  separate image-density data and all tail/floor/projection counts therefore have
  matching reproducibility evidence; output does not fit or retune the negative.
- A ninth render with ALL default policies reproduces the legacy PNG SHA-256
  `A631A871C31BB197BDC1D3C7803C7D06FAAE8695ED4F231C81E998DB5363AEB3`.
  Both authored-toe diagnostic EV0 images also hash-identically to SH-01 outputs.

At output EV0, diagnostic -> neutral-reference:

| QA metric | Car | Lighthouse |
| --- | --- | --- |
| -14-stop equal-record relative spread | 0.35403 -> 0 | 0.35403 -> 0 |
| Fully black PNG pixels | 0 -> 0 | 0 -> 0 |
| Gamut-mapped pixels | 1290 -> 454 | 0 -> 0 |
| Mean fixed-mask shadow linear Y | 0.00097892 -> 0.00096323 | 0.00118355 -> 0.00116345 |
| Mean mapped shadow RGB spread | 0.00080238 -> 0.00018518 | 0.00105892 -> 0.00022876 |
| Occupied mean-RGB shadow codes | 1100 -> 1020 | 433 -> 411 |

Neither reduced code occupancy nor reduced spread establishes a gain/loss in real
scene detail or film color accuracy. This output intentionally removes neutral
record tone-scale differences; COL-01 must be assessed through BOTH output views.
The dense neutral wedge still has at most the small interpolation spread above;
zero on the six-level report wedge does not mean every float is exactly neutral.

Visual review confirms nonblank, correctly oriented results, retained shadow
gradation and hard boundaries, and modest tone/color changes (including reduced
warmth in shaded areas/whites). At output EV0 both scenes remain dark overall.
Explicit output EV+1 brightens them without a changed negative; no automatic gain
was selected. RAW reference calibration CAL-02 remains open. These photos are not
calibrated neutral/color targets and cannot settle stock accuracy.

Observed serial pixel-render/QA times were approximately 343..374 ms diagnostic
versus 466..524 ms neutral-reference in the matched runs, excluding RAW decode and
table construction. This is NOT an isolated benchmark, production interaction
budget or performance acceptance. The reference is visibly more expensive and
PERF-01 stays open; do not promote it to desktop defaults based on these results.

Eight invalid CLI cases (unknown/duplicate/missing output mode, unsupported tail,
diagnostic-only balance misuse, out-of-range/nonfinite/duplicate balance) fail
before decode and create no output/report. Existing outputs are rejected before
decode and retain their hash. Native validation covers ambiguous profiles too.

Artifacts: `cpp_engine/out/build/out01-{car,lighthouse}-{diagnostic,neutral_density_reference_v1}-ev{0,1}.png`
and adjacent JSON reports; `out01-default-baseline.png` is the default parity check.
They remain ignored generated files. Original RAWs, desktop defaults and installer
are unchanged. API/run commands and report definitions are in the output contract.

Next action: review COL-01A's benchmark-first scope, then implement evidence
fixtures and reference/identity comparison. See the [color review](2026-11-19-film-record-color-review.md).
The [output contract](density-reference-output-v1-contract.md) retains API/run
commands. Neutral output does not establish calibrated film.
