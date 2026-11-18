# Negative-To-Positive Output Review

Date: 2026-11-18. Branch: `scene-analysis-v2`.
Status: OUT-01A normalization approved; implementation and fixed validation complete.
This review records the decision; the [output contract](density-reference-output-v1-contract.md)
describes implementation and usage.

## Goal And Boundary

Establish ONE explicit, neutral, scanner-like REFERENCE output in sRGB, separate
from material density, Film Exposure and source RAW development. The target is a
repeatable effective-record reference view, not a measured scanner, paper print,
spectral reconstruction or calibrated Portra reproduction.

The user approved the broad four-step output milestone: define the target,
characterize the diagnostic inversion, build an explicit transform, and validate
fixed wedges/NEFs with the current renderer retained for comparison. Before code,
this review resolves a consequential modeling choice: which record differences
belong to neutral output correction versus film color behavior.

Do not reopen SH-01, change stock curves, implement automatic image brightening,
add grain/halation, migrate desktop defaults or rebuild the installer here.

## Current System: Verified Findings

`FilmDensityPrototype::diagnostic_positive` takes three effective Status M
densities, subtracts a declared base and independently maps each record with:

```text
k = ln(10) * authored_exponent
odds_i = (0.18 / 0.82)
         * expm1(k * image_density_i)
         / expm1(k * reference_image_density_i)
         * 2^(view_exposure_ev)
positive_i = odds_i / (1 + odds_i)
```

This is evaluated stably in log space. With the opt-in authored toe, separate
double image density prevents near-base cancellation. The transform balances one
reference point, NOT the whole neutral axis. The three curves have different
shapes, so equal exposures away from the reference produce unequal positives.

The CLI treats the resulting effective positives as ProPhoto/D50, converts them
to linear sRGB, compresses gamut toward bounded luminance, then sRGB-encodes a
16-bit PNG. That RGB interpretation is an unfitted output assumption; Status M
filter records are not automatically ProPhoto primaries or scanner sensitivities.

Existing fixed diagnostics (SH-01 records, not newly fitted targets):

| Equal-record input | Existing toe-mode positive ProPhoto | Relative channel spread |
| --- | --- | --- |
| -14 stops | [0.000007217, 0.000005523, 0.000004662] | 0.354 |
| -6 stops | [0.001676, 0.001274, 0.001100] | 0.344 |
| Reference gray | [0.18, 0.18, 0.18] | 0 |
| +2 stops | [0.422067, 0.423907, 0.460189] | 0.0828 |

These diagnose neutral-axis drift in this authored view, not independently
measured film color error. Drift can reflect material records AND their output
interpretation. Do not solve it by pretending all real film shadows are neutral.

### Brightness Is A Separate Question

Middle gray is already placed at linear 0.18 (approximately 0.461 after the sRGB
transfer function). The authored shoulder deliberately does not map a +2-stop
exposure to 4 times the already rendered gray. A dark arbitrary photograph alone
cannot establish a faulty display transfer or correct RAW exposure placement.

Test gray placement, output contrast and technical RAW placement independently.
No scene-median normalization, automatic EV boost or fit-to-car-photo brightness.
CAL-02 stays open even if the new output looks more usable.

## External Evidence

- Chris Tuijn, Agfa-Gevaert, [Scanning Color Negatives, CIC 1996](https://library.imaging.org/admin/apis/public/api/ist/website/downloadArticle/cic/4/1/art00010):
  treats negative film, processing and scanner characterization as an integrated
  reproduction problem. Neutral exposure responses are useful characterization
  evidence, but scanner and development differences matter. We are not importing
  its adaptive scene-analysis method or claiming a calibrated scanner from our
  current neutral datasheet traces.
- [Kodak's essential reference guide](https://www.kodak.com/content/products-brochures/Film/kodak-essential-reference-guide-for-filmmakers.pdf):
  describes scanning as measuring transmitted light. A density-derived RGB
  positive should not be labeled a physical scanner measurement without a defined
  illuminant, sensitivities and output characterization.
- [ACES rendering-transform documentation](https://docs.acescentral.com/background/about-rendering/):
  explicitly treats display rendering, tone behavior, hue stability and gamut
  handling as an output problem. This supports a separate output boundary. ACES
  is not a negative inversion, and applying it directly to Status M records would
  not establish scanner colorimetry. Do not add an ACES dependency to this slice.

These are architectural/calibration references, not measured coefficients for our
stock. No external emulation code, profiles or LUTs are proposed for import.

## Approaches And Tradeoffs

| Approach | Benefit | Risk / decision |
| --- | --- | --- |
| Keep diagnostic mapping; add per-channel gains | Small, explicit controls | Gains can balance one point, not differing curve shapes; insufficient for the neutral target |
| Fully invert each film record back to exposure | Neutral exposure round-trip | With identity records and coupling off, can undo the very film curves being emulated; use only as a diagnostic control, not the recommended look |
| Map record neutral responses onto one common density curve | Neutral axis while retaining one aggregate film tone response | Deliberately normalizes record-specific neutral-curve differences; must be labeled an output choice, not recovered scanner physics |
| Fit an actual scanner/print model from measured targets | Strongest identified reproduction | Correct long-term route, but current evidence cannot identify it; do not fabricate a fit |
| Fit a color 3D LUT to arbitrary NEFs/web scans | Can quickly produce attractive samples | No controlled target; entangles chemistry, output and grading; reject for this milestone |

## Recommended First Candidate: OUT-01A

Add a versioned opt-in `neutral_density_reference_v1` view alongside the unchanged
`diagnostic` view. Require the SH-01 authored toe initially; reject unsupported
policy combinations rather than silently replacing the material policy.

Define the common neutral image-density curve as the arithmetic mean of the three
current neutral-record image-density curves at the SAME declared log exposure.
Do not derive it from a scene histogram. For each nonzero material image density:

1. Find its equivalent exposure on that record's monotone neutral curve, using
   the explicit authored low tail and existing high tail outside published support.
2. Evaluate the COMMON density curve at that exposure. This equalizes record
   tone scales before producing an effective RGB positive.
3. Apply one shared authored inversion/shoulder to the common density coordinate,
   balanced to 0.18 at the reference. Keep the existing exponent as an explicit
   authored control for comparison, not a measured scanner gamma.
4. Apply explicit output exposure and optional per-channel output-balance gains
   BEFORE that shoulder. They must never alter material density or Film Exposure.
5. Convert the declared effective ProPhoto/D50 positive to sRGB using the existing
   output boundary. Keep gamut counts and encoding verification.

Zero image density remains zero output. Preserve separate excess precision. Do
not invert rounded total-minus-base density, or floor zero into a positive signal.
The first implementation must reject ambiguous/non-invertible record sections.

This retains the mean neutral film-density tone response, rather than returning
original scene RGB as the final image. Nevertheless, it intentionally removes
record-specific neutral tone-scale differences. It is NOT proof of correct hues:
with identity input records and no coupling it reduces colored-channel behavior
to a shared nonlinear response. COL-01 is therefore still necessary and must be
evaluated through BOTH output modes so this normalization cannot hide its effects.

Implementation should live in a separate output module accepting immutable
material samples. Explicit working/output-space metadata remains mandatory. Avoid
global caches, profile migration and new desktop controls in this slice.

## Planned Work And Acceptance

| Step | Status | Gate |
| --- | --- | --- |
| OUT-01.1 Review system/evidence/target | Complete; approved | This document and updated worklog |
| OUT-01.2 Characterization harness | Complete; Debug/Release passed | Dense neutral/exposure wedges, colored ramps and diagnostic exposure-round-trip control; no scene fitting |
| OUT-01.3 One output implementation | Complete | Separate immutable output module; versioned CLI/report option; explicit output exposure/balance |
| OUT-01.4 Tests and fixed RAW comparison | Complete | Gates below; identical material outputs under both views |
| OUT-01.5 Decision/handoff | Accepted as authored reference only | Limits/results in worklog; next is COL-01/CAL-02, not further output tuning |

Agree the following engineering targets BEFORE fitting or visual tuning:

- Default diagnostic PNG remains byte-identical; preserve existing golden images.
- Equal-record inputs -14..+6 stops produce ordered neutral outputs. Relative
  channel spread <=1e-4 at zero output balance; reference gray within 1e-5 of 0.18.
  These define this reference output, not expected physical Portra shadow colors.
- Exact zero remains black; signed/projected records, extreme controls and very
  small positive samples remain finite. Retain explicit numerical-floor counts.
- Material densities, transmittances, image densities and extrapolation counts
  remain identical when changing output exposure, balance or output mode.
- Validate any bounded inverse lookup against a high-accuracy reference over a
  dense exposure grid. Proposed maximum exposure discrepancy: 1e-4 stops over
  -14..+6; exact source-knot handling and explicit extrapolation provenance.
- Colored exposure ramps are continuous and finite, with no unintended channel
  permutation. Record hue/chroma trajectories in a declared space. Do not infer
  stock color accuracy or invent a target Delta E without controlled references.
- Compare both NEFs at matched RAW/film/reference settings, including output EV0
  and an explicit +1 output-EV comparison; never choose different automatic gains.
- Inspect shadows, whites, bright colored paint and hard edges; quantify neutral
  drift, encoded black/gamut counts and fixed-mask tone/color changes. Report
  timing/memory observations without an interactive-speed claim.
- New checks must remain active in Debug and Release. Keep TEST-01 visible; do
  not alter the legacy toe assertion to make the output milestone pass.

## Stop And Handoff Rules

One candidate and at most one correction for an identified numerical/seam defect.
Do not keep tuning exposure or contrast against the car photograph. If neutral
gates pass but arbitrary photographs remain dark, investigate CAL-02 using the
explicit reference and output controls; do not reopen SH-01. If colored behavior
is poor, preserve that evidence for COL-01 instead of stacking hidden grades.

Exit means a reproducible, explicitly authored neutral reference output, not a
calibrated scanner or finished stock. Actual scanner/film color measurements,
spectral absorption, print behavior and production rollout remain open.

Next action: COL-01/CAL-02 review using both diagnostic and neutral outputs.
Do not reinterpret acceptance as measured scanner or film calibration.
