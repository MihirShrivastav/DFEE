# Film Rendering Worklog

Branch: `scene-analysis-v2`. Updated: 2026-11-26.

This is the current task/decision register. Read it before starting another film
rendering iteration. Detailed existing behavior is in
[the density contract](density-prototype-v0-contract.md); the broader direction is
in [the RAW-first roadmap](2026-11-18-film-rendering-upgrade-roadmap.md).

## Current Goal: Film Material Research After Qualified Handoff

**Next-batch review (no new implementation):**
[Mapping/readout review 01](../scene-to-film/mapping-readout-review-01.md) audits
the pinned reference's coordinate bounds/intensity floor, 380..780/5 nm grid versus
our 360..830/1 nm targets, minimal dependency gap and spectral-asset notice scope.
Proposes one isolated forward-mapper evaluation, typed support boundary and a
fixed authored effective-record view; physical scanner/dye/print readout remains
unsupported by our present status records. Candidate source/asset/dependency
adoption must be reviewed before implementation. No assets/packages downloaded,
native changes, experiments or renders in this review. Original material controls
and rejected matrix/parked solver decisions are unchanged.

**Implementation 03 / independent candidate A controls delivered:**
[Implementation details and commands](../scene-to-film/implementation-03.md).
New sample-level native effective-record evaluator uses standard PCHIP with strict
support, either direction, one/three records, no RAW mapping/log floor/view curve.
Portra knots reused unchanged; E100 August 2018 E-4000 p3 vectors transcribed and
all 45 samples verified against the pinned-source audit. Source PDF hash:
`d6e6fa1497c4fc16010997b1a8510d9df3b4692e34c48599c8a4338d5768fab6`.
The chart crop was actually inspected for axes/labels/channel ordering.
All 11 rebuilt native CTests and 84 focused Python tests passed, including SciPy
PCHIP agreement, source/rename/output-preservation and existing exposure/storage/
halation/float/baseline regressions. Test discovery uses `unittest discover -s tests`;
dotted tests-module invocation is not supported by this repository layout.
Each stock: 3,977 controls; all-record support Portra 2,229, E100 1,453. These are
curve-support counts, not measured film gamut/latitude. Unknown zero/tails stay
unknown; no perceptual metrics or photographic readout claimed. Scoped ACCEPT
numerical controls, HOLD full renderer/app. Next: reviewed mapping/readout batch.
Authoritative compact session: `test-outputs/material-controls-verified-20261126`;
E100 evidence: `test-outputs/e100-transcription-20261126`. Preliminary small audits
and initial reports retained as historical only. Duplicate initial chart PNG pruned;
final crop retained. No RAW/PDF copies, full-resolution renders or environments.
Final storage status: 349.67 MiB aggregate generated evidence, 20.21 GiB free;
this batch retains about 0.26 MiB across compact reports/guard records and one crop.
No production profile/renderer, saved-edit, halation/grain or installer change.

**F2 draft contracts / profile-independent response space:**
[Material draft](../scene-to-film/material-contract-v1-draft.md) and
[descriptor draft](../scene-to-film/film-response-space-v1-draft.md) record the
user's explicit rule: anchors are test cases, not reference stocks from which other
profiles inherit subjective offsets. Fixed EV windows/record-ratio pointers describe
response; they do not uniquely identify chemistry or reconstruct it. Missing
features stay unknown/inapplicable; no similarity score or nearest-stock filling.
Source audit found the old prototype mixes RGB normalization/log floors/material
evaluation and viewing metadata; retain it as a historical control, not the new
contract. Kodak H-740 and the official ISO 5-3 abstract inform characterization and
measurement conventions; no standards implementation/compliance claim.
Drafts await review before a concrete native implementation batch. No renderer,
profile, CLI, dependencies, app defaults or new render artifacts changed.
Documentation checks: 127 local links resolve, Markdown fences balance and both
new drafts are ASCII. Scoped staged whitespace checks pass. Native/runtime tests
were not rerun because this slice changes design documents only.

**F1B documentation, slice 2:** [behavior specification
01](../scene-to-film/film-behavior-spec-01.md) and [evaluation protocol
01](../scene-to-film/film-behavior-evaluation-01.md) complete the dossier. Seven
behavior families distinguish exposure/hue/compression/cast, cross-record and
spatial interaction, process/time and authored residuals. The proposed atlas has
3,977 unique effective-record controls plus boundary cases; it has NOT been run.
Next: review candidate A types/controls and mapping-domain scope (F2), not custom
solver implementation. Coupling/creative equations need separate approval.
Numerical tolerances are proposed engineering gates, not measured film accuracy.
Only documentation changed; no new runtime/API, renders or bulk evidence.
Documentation validation: all 33 stock IDs occur once in the matrix; 112 local
links resolve across the scene-to-film folder and this worklog; new documents are
ASCII; the deduplicated atlas count is correct; scoped `git diff --check` passes.
No native/Python regression suite was rerun for this documentation-only change;
no numerical or visual candidate passes are implied by these checks.

**F1B documentation, slice 1:** [stock evidence atlas
01](../scene-to-film/stock-evidence-atlas-01.md) records all 33 current IDs, four
anchor studies, source status and generation/process/readout gaps. Canonical K19
fetch timed out; the manufacturer mirror identifies March 2026 anti-halation
undercoat construction. Existing teal-orange assumptions are authored, not measured.
No code/profile edits, new renders, dependencies or research artifacts.

**F1 source review complete; implementation proposal awaits user review.**
[Emulation roadmap 01](../scene-to-film/emulation-roadmap-01.md) recommends separate
exposure mapping, negative/reversal material state and readout, starting with
Portra 400 and E100 controls. Pinned spektrafilm source audit at
`3bb2c2d2801ff68b92019cf1dbcbb133d60832bc`; no package/code/data adoption or install.
Existing density prototype is increasing-only and effective Status M, not a dye
decomposition or ready-made reversal model. Proposed next batch pairs material
contracts/controls with one established forward-mapper evaluation; keep signed
domains, neutral-curve double counting, illumination, rights and cost explicit.
No new renderer implementation, tests or photographic evidence in this review.

**Scoped C2 handoffs accepted; next is F1 material research, not more RAW tuning.**
[Implementation 02](../scene-to-film/implementation-02.md) connects the existing
offline runner to the native contract. Real Sony (oriented 4000x6000), Fuji
(4894x3264), and lighthouse (8256x5504) OFF/ON handoffs pass. Automatic plateau
selection and actual nominal fallback verified; no source/worker hash changes,
zero below-selected-threshold CFA edits. Canon sRAW stays explicitly unsupported.
Fuji's 12,047 negative-Y and 217 zero-Y samples remain distinct, not floored away.
Ten native CTests and 76 focused Python tests pass, including authored mismatched
applied-threshold rejection. Three 16 MiB guarded sessions retain 0.196 MiB of
JSON only; aggregate 349.41 MiB, D: free 20.22 GiB. No new image review, appearance
claim, app/default/preset/installer change, or reconstructed-brightness guarantee.
The runner exposes `--clip-policy auto` and `--reports-only`; original CLI default
remains nominal. Research established film exposure/development methods next,
then review a recommendation before any new material implementation.

### Earlier C2 Foundation

The forward design now lives in [scene-to-film](../scene-to-film/README.md):
audited data inventory, proposed versioned scene/analysis contract, gaps and staged
work plan. [Initial native adapter](../scene-to-film/implementation-01.md) now
implements the ownership/validation boundary, signed-Y statistics, optional EV
summary and isolated highlight selector. Ten native CTests and 64 focused Python
checks pass. Shared float decoder adds observed-maximum counts in its existing
scan without changing pixels. No new film development; actual-photo adapter/runner
qualification is next. C2 remains partial; no app/default/preset changes.
Review recommendations are incorporated: decoder versus film scale, separate
technical/user WB and film illumination, eligible plateau with explicit nominal
fallback, and signed-Y accounting without the legacy helper's clamp. Required
scene input is separate from optional analysis and future mapping. The revised
selector was initially isolated; Implementation 02 above supersedes that runner
limitation. The app remains unchanged.
Keep the Adobe-compatible developed image out of the new scene-to-film boundary.
The user accepts observed-plateau treatment as the intended new RAW default despite
the valid-near-white counterexample. This supersedes the earlier policy HOLD below
as a product decision, not the recorded limitations or the fact that app integration
has not happened. Adapter runner qualification is now recorded above; next gate
is research of the modular material path. No shipping/default/stock/preset changes.

## Previous Milestone: Integrated RAW Result, Then Camera-to-Film

**X-Trans float integration completed; ceiling inference remains experimental:**
[implementation, source hashes, actual review and commands](xtrans-float-integration-20261126.md).
`c19b468` adds pinned three-pass Markesteijn with upstream VNG borders and an
explicit, isolated upstream opposed bounds-only backport. Actual Fuji 4894x3264
now renders without Bayer substitution, input padding/cropping or integer transport.
All 36 supported CFA phases, headroom, black, partial tiles and failure guards pass.
The nominal policy changes zero Fuji sites; an explicit observed-plateau experiment
changes 52,053 sites and removes the purple core. Zero below-declared-ceiling CFA
sites change. Actual lamp/sign/signal/sky crops inspected; sky exactly unchanged,
localized clipped/interpolated sign/signal changes retained, no blanket color-safety
claim. Existing corner substitutions/thin fringes/flat core remain visible.

**Accept restricted offline X-Trans transport; HOLD automatic plateau policy/app.**
An authored valid near-white plateau counterexample demonstrates why matching
observed maxima is not proof of physical clipping. Do not tune around this lamp
or automatically promote its visually improved experiment. Real Sony comparison
PNGs exactly match the prior reviewed Bayer run after the bounds correction.
145 relevant Python checks, nine native CTests pass. Retain 23.35 MiB; peaks
35.97/37.18 within separate 64 MiB sessions; 22 regenerable PFMs (75.02 MiB) pruned.
Shared source addition ~.196 MiB, aggregate 349.21 MiB, D: free 20.24 GiB.

Next major segment: [camera-to-film boundary and material roadmap for review](camera-to-film-boundary-review-20261126.md).
Reuse existing density/scene-analysis work, separate negative/reversal development,
and keep identity records a labeled control. A maintained external reference was
researched, not installed or adopted. No new film mapping, rejected matrix or
parked solver was smuggled into this input milestone. The older X-Trans-unsupported
statements below are historical and superseded by this completed integration.

**Integrated Bayer photo batch completed:**
[implementation, actual review, commands and remaining gaps](float-raw-integrated-20261126.md).
Shared technical CFA capture now stops before integer demosaicing/output; original
observations and cancellation-safe metadata stay separate from float estimates.
Five actual Bayer RAWs ran opposed OFF/ON -> full-size RCD -> technical DCP ->
pinned ACES at fixed -2/0/+2 view EV. All 15 sheets inspected. Sony's pink sky and
Nikon's pink sun core improve; Panasonic practical/reflective highlights improve
locally. Lighthouse is effectively unchanged. Zero below-ceiling CFA sites changed.

**Accept restricted Bayer offline transport; REVISE/HOLD complete RAW/app use.**
Fuji X-Trans is explicitly unsupported, not rendered with Bayer; opposed's 4894-wide
mask geometry also needs a reviewed upstream correction. A later maintained
upstream bounds fix was located, not silently adopted. The Canon portrait is sRAW,
not a CFA skin qualification. Thin reflective fringes, clipped plateaus and global
chroma uncertainty remain; no promise of recovered brightness/color/detail.
136 Python checks, nine native CTests and existing native audit/headroom/bridge
self-tests pass. Retain 31.76 MiB, peak 53.90/64 MiB; thirty regenerable PFMs
(113.79 MiB) pruned with hashes. Aggregate 325.86 MiB, 20.31 GiB free.

Next: bounded upstream/X-Trans follow-up and genuine CFA skin control, while
resuming the camera-to-film effective-record contract on supported inputs. Do not
make all film development wait on perfect recovery of an absent clipped signal.
No app/default/stock/saved-edit/installer promotion. Earlier prerequisite entries
below describe their historical scope; the actual photo batch above supersedes
their statements that no opposed RAW photo had yet run.

**User requested larger batches and a method decision, not more isolated tests.**
[Consolidated direction and execution roadmap](raw-renderer-consolidated-roadmap-20261126.md).
Select inpaint-opposed as the working repair method; use factual clipping evidence,
not universal .987. Use RCD/Markesteijn float routes for Bayer/X-Trans, respectively.
This selects a direction, NOT a production-approved repair. Retain known global-
chroma, border and demosaic edge risks. LibRaw rebuild and integer packing remain
closed/parked; do not restart method surveys or tune the Fuji lamp in isolation.

Next meaningful milestone bundles technical CFA capture, selected full-size float
routes, repair OFF/ON and a fixed real-RAW corpus into one end-to-end offline
comparison/decision. Exact X-Trans/partial-mask geometry and original-vs-estimated
data remain mandatory; no silent kernel patch, padding, cropping or whitening.
After the integrated input decision, resume camera-to-film effective records and
separate negative/reversal development. Do not require missing camera calibration
or perfect recovery of absent RAW information before progressing on supported data.
No experiments were rerun and no rendering behavior changed for this consolidation.

## Completed Float Transport Prerequisites

**FLOAT-01A worker implemented and qualified on authored Bayer data:**
[contract, findings, commands and retention](float-demosaic-worker-20261126.md).
Pinned unmodified darktable RCD/PPG/math run in a standalone C11/C++ research EXE,
with exact source hashes, original-CFA checks, guarded/poisoned buffers and binary
float protocol. No GPL core/app link, reconstruction, RAW photograph or default
change. 124 conditions across four Bayer phases preserve observed sites exactly,
black exactly zero and tested uniform headroom through 16; odd/partial/multiple
tiles, impulse locality and allocation-failure checks pass. Normalization changes
produce small but nonzero differences; no claim of strict scale covariance.

**Accept synthetic worker/headroom contract; HOLD photographic quality/app use.**
Inspected full profiles/error maps retain hard colored-edge excursions (~.263
interior blue, up to ~1.07 at outer borders), not hidden by numerical passes.
Next: capture-only technical RAW input without integer round-trip; qualify larger
geometry/orientation and reconstruction-OFF photo comparisons before any repair.
X-Trans and opposed's arbitrary-size handling remain open. 129 focused Python
checks, nine native CTests pass. Final evidence <.5 MiB under 4 MiB; shared-source
addition ~.15 MiB, no cloned build/environment. Aggregate 293.98 MiB.

**Float implementation review completed (no decoder changes):**
[options and proposed slices](float-demosaic-options-20261126.md).
Source audit distinguishes float storage from actual headroom: librtprocess RCD
clamps normalized input to one; OpenCV 4.12 demosaic accepts integer depths only.
Recommend qualifying the existing pinned darktable CPU RCD/PPG Bayer path, then
its float Markesteijn X-Trans path, within the isolated GPL research executable.
No claim of unbounded/scale-neutral behavior from a float signature alone.
Proposed gates: synthetic worker first (now completed above), capture-only shared technical CFA without
integer round-trip second, exact X-Trans and opposed arbitrary-size audit before
reconstruction-on real-photo comparisons. This paragraph records the preceding review;
no new build/dependency install, render or benchmark performed in this review.

**Full-CFA hook and integer bridge qualification completed:**
[contract, findings, commands and retention](mosaic-bridge-qualification-20261126.md).
The shared decoder now exposes an explicit offline RGGB processor after black and
green preparation but before demosaicing. Original observations remain separate;
levels, geometry, WB, packing error and uncertainty are recorded. Fixed explicit
scaling preserves authored above-one samples; invalid/mutating processors and
integer ceilings fail rather than clamp. No GPL reconstruction linked into core.

Three Bayer RAWs compared with reconstruction OFF at Q4096 vs Q16384, unchanged
DCP and pinned ACES at -2/0/+2 view EV. Nine sheets inspected. Mean camera error
is small (.000169-.000336) but maxima .195-.525 show localized changes. An exact-
packing texture also differs after demosaicing: reversible packing does NOT prove
scale-neutral demosaicing. Pink/violet clipped highlights remain; no repair claimed.
**Retain audit hook, HOLD integer bridge neutrality and app integration.**
No actual full-mosaic opposed RAW run yet. Next: research established float
demosaicing route and upstream arbitrary-dimension/X-Trans handling; do not silently
pad/crop, tune integer scale around the lamp, or write a custom demosaicer.
119 Python checks, nine native CTests and native exposure/headroom/selection
self-tests pass. Retain 19.95 MiB real evidence; 18 PFMs pruned with hashes;
41.39 MiB peak under 64 MiB. Aggregate 292.88 MiB, 20.37 GiB free. App unchanged.

## Previous Gate: Full-Mosaic Adapter Prerequisites

**Inpaint-opposed upstream screen completed:**
[source/license, findings and commands](inpaint-opposed-screen-20261125.md).
Pinned darktable 5.6.0 CPU CFA functions run unmodified in an isolated GPL research
EXE, not linked to the app/core or packaged. 60 authored RGGB conditions cover the
prior controls, edge phases, ramps and mixed lights; no new real-RAW rendering.
At known synthetic ceiling 1.0, all tested valid sites remain untouched; default
.987 alters known-valid .99 equal-code samples. Nominal clipping is NOT calibrated
sensor saturation for real RAWs. Partial neutral recovery improves, but is WB-
dependent; fully clipped brightness remains unknown. Remote colored clipped light
changes another light's estimate, confirming global chroma coupling. Inspected ramp
chart also shows plateaus/outer-border behavior. **Conditional candidate, HOLD
integration**, not another automatic-default promotion.
Next: factual pre-demosaic CFA/level adapter with full-image processing and explicit
float/headroom handling through demosaicing. No crop-only or post-demosaic substitute,
new solver or giant map dump. X-Trans and actual photo inspection remain open.
113 focused Python checks and nine native CTests pass. Final evidence <.4 MiB,
shared verified source/license/include cache <.1 MiB; app/defaults/installer unchanged.

## Closed LibRaw Qualification

**LibRaw qualification closed:** [cause, evidence and commands](highlight-rebuild-qualification-20261125.md).
Actual shared decoder now has explicit offline WB-before-demosaic modes 1/5,
undoing gains before unchanged DCP characterization. Five RAWs plus 22 authored
Bayer cases evaluated. Early WB alone does not solve purple. Crucially, rebuild
changes known valid .99 camera samples: four uniform controls fail across two WBs,
including magenta blue .99 -> 1.19. Pinned implementation starts below nominal
ceiling and falls back to neutral ratios. **REJECT unmasked automatic rebuild**;
this supersedes the preliminary candidate recommendation below. No app promotion,
custom solver or compensating whitening. Retain harness/known-failure tests.
Inspected all fifteen real sheets; colored boundary remnants remain. Canon sRAW
portrait is not Bayer evidence; native selected crops show garment/beads, not skin.
Next: evaluate an existing inpaint-opposed implementation's domain/masks/license
against these controls. Stop mode-5 parameter tuning; camera-to-film remains paused.
104 Python checks, nine native CTests, exposure/kernel/headroom/qualification
self-tests pass. Main evidence 48.35 MiB retained; 60 PFMs pruned with manifests;
77.39 MiB peak under deliberate 96 MiB cap, no build/environment/source clones.

## Completed Preliminary Screen

**Quick method screen completed at user request:**
[findings, decisions and startup commands](highlight-method-screen-20261125.md).
Actual installed LibRaw 0.22.1 blend/rebuild CPU kernels compared to shared,
WB-staged quantized control on Fuji night plus the three new Bayer RAWs. This is
a kernel screen, not end-to-end decoder-mode parity or completion of REL-01A/B.
Both reduce false-purple cores. Reject blend as a general default: it damages
known valid red/blue/magenta controls. Rebuild is the stronger candidate, but
non-ceiling changes and fine colored fringes remain; **HOLD app promotion**.
Expanded clipped-color controls also show rebuild cannot recover missing colored
truth. No custom solver or app changes. Next: qualify WB/ceilings/demosaicing and
valid-color/boundary controls, keeping estimates separate from measured exposure.
Do not restart lamp-only tuning. 64 Python checks, nine native CTests and actual
kernel controls pass. Retained eight sheets/reports (20.53 MiB); 24 PFMs pruned
with manifests. Four-photo peak 37.14 MiB under 64 MiB; no build/environment clones.

## General Reliability Roadmap

**Standing user directive:** research online first for established engineering
problems, then reuse proven capabilities/algorithms. This is now recorded in
root `AGENTS.md`, not restricted to highlights. REL-01C is revised to evaluate
established methods; no custom estimator/solver is authorized. Document concrete
reuse gaps and obtain explicit review before proposing novel solver work.

**Online research completed:** [primary-source notes](highlight-handling-online-research-20261125.md).
darktable explicitly documents scene-referred chroma preservation exposing clipped
false colors that older tone handling hid; LibRaw separately documents maximum-level
errors. RawTherapee, vkdt and published research provide established reconstruction
approaches and limits. Benchmark conservative existing methods before any custom
solver. Our unity-LibRaw/later-DCP-WB order must be qualified before simply changing
LibRaw highlight modes. That literature-only phase made no rendering changes or
new photo runs; the subsequent user-authorized preliminary screen is above.

**New user-supplied RAW test completed:** [three-camera findings and commands](new-clipped-highlights-20261125-findings.md).
Nikon Z 9, Sony ILCE-7M3 and Panasonic DC-S5M2X are all Bayer, not X-Trans.
All reproduce non-neutral clipped cores before viewing/film: respectively pink,
pink/mauve and blue/violet. Full-resolution all-channel output-ceiling counts are
47,207 / 997 / 66,844. Processing ceilings are not physical saturation evidence.
An excluded offline comparison tool reuses unchanged full-size developers and
the pinned view, with no correction or app API changes. Reviewed actual overviews
and native crops, verified independent matrix expectations and source/PNG hashes.
97 Python tests, comparison selection checks and nine native CTests pass.
Retained 12 comparison sheets and reports; 24 owned floats (82,207,062 bytes)
pruned with manifests. Session peak 61.14 MiB under 64 MiB. This closes the
"is it X-Trans-specific?" question for the observed failure: it is not. Do not
restart lamp-only tuning or claim that every RAW camera is now qualified.

The user requires a general input-handling process, not a renderer designed around
one RAW. The [REL-01 design](raw-highlight-reliability-v1-plan.md) is now written
for review after auditing the existing decoder/test contracts and primary sources.
Proposed first implementation: observation-only evidence plus known-truth/corpus
qualification (REL-01A/B). No REL implementation or new command exists yet.
Evaluation of established methods (C) follows only after A/B findings are reviewed;
fully clipped appearance and film-energy treatment remain separate decisions.

Important gates: modifying samples can alter global auto-normalization; X-Trans
support is data-dependent, so an arbitrary mask radius cannot prove preservation.
Missing CFA/threshold/support evidence means unknown, not "reliable". Preserve
measured camera samples separately from estimated values and displayed appearance.
The 22 available RAWs span seven extensions, not seven verified sensor layouts;
scene/layout coverage and a prospective frozen validation split remain open work.
No photo-name/object/hue special cases, valid-color bleaching, inferred radiance
passed as measured halation energy, or silent promotion of the held headroom mode.
Current application/default behavior remains unchanged. Diagnosis below is closed,
not a request for another lamp-only parameter sweep.

## Lamp Diagnosis Complete; Correction Requires Review

Accepted the [diagnosis](clipped-highlight-diagnosis-v1-findings.md), not the
photographic baseline or a correction. [Contract/startup](clipped-highlight-diagnosis-v1.md)
and [separate manual decision](clipped-highlight-diagnosis-v1-review.json).
The opt-in exposure trace verifies all 15,974,016 cropped CFA sites and every
decoded camera channel exactly, with no phase/replay mismatches. All 22 historical
audit stage statistics match exactly. At the core, original CFA 4094 becomes 3839
after black correction, then camera [1,1,1]; the WB-containing matrix maps this to
ProPhoto [1.6056,.7289,1.8797] BEFORE viewing. Known authored clipping reproduces
the purple without demosaicing. Neither the source plateau nor processing ceilings
prove physical sensor saturation; original lamp radiance/spectrum remain unknown.
Manual review of all seven comparisons confirms the technical flat-purple failure.
The old camera-white cap neutralizes it but also damages a known-unclipped authored
colored exposure and changes non-ceiling signal pixels. Do not adopt that blanket cap.
92 Python checks, all nine Release native CTests and the extended native audit
self-test pass. Final run peak 49.40 MiB under 64 MiB; aggregate 162.22 MiB,
D: free 20.62 GiB. Retained compact reports/seven PNGs; owned PFMs and duplicate
earlier PNGs pruned with retention records. A failed report-sharing attempt is
documented; bounded atomic-replacement retries added to the offline audit only.
No whitening, reconstruction, application defaults, source photos or visual
references changed. Camera-to-film remains paused. NEXT: review a scoped
unreliable-highlight handling design before correction implementation; do not
reopen the diagnosis as an unbounded strength/white-balance/halation sweep.

## Headroom Experiment Complete; General Promotion Held

The headroom design was approved and is now implemented offline through the same
decoder, with unchanged existing callers. [Contract and startup commands](raw-headroom-reference-v1-contract.md).
Completed: synthetic actual-LibRaw Bayer checks, numerical four-RAW evaluation,
read-only pre-interpolation attribution, actual overviews/native crops, 84 Python
tests and all nine rebuilt Release native CTests (38.54 seconds).
Completed: [written findings and retention](raw-headroom-reference-v1-findings.md)
and [separate manual decision](raw-headroom-reference-v1-review.json).
Result: 62 portrait sRAW green values genuinely retain decoded headroom to 1.0378,
but night/car above-white outputs include interpolation overshoots, not recovered
source exposure. A read-only pre-interpolation probe confirms night source max
3839 versus output red equivalent 5463, with an unchanged candidate fingerprint.
The flat purple lamp remains unresolved. No general RAW/app promotion.
Keep the implementation and narrow benefit; stop this candidate without a sweep.
Next major segment: review controlled camera-to-film effective records and
separate negative/reversal readouts, carrying the established input reliability
limits. A demosaic-aware headroom contract remains open, not silently solved.
Reports/16 PNGs retained; generated PFM evidence pruned with manifests. Main peak
90.09 MiB under 192 MiB; aggregate approximately 150.43 MiB and D: free 20.66 GiB.
Do not promote based on fewer ceiling codes: real portrait headroom and mosaic
interpolation overshoot must be distinguished. App behavior remains unchanged.

## Exposure Audit And Pre-Implementation Review (Historical)

The [one-candidate experiment design](raw-headroom-candidate-v1-plan.md) was written
for review before the user approved implementation, now completed above. It compares
existing and fixed/scaled controls against deferred normalization. Its key gates:
verify the output LUT, isolate demosaic precision/range changes, and distinguish
above-reference-white values from actual integer clipping. This follows the
project requirement to review a concrete upgrade roadmap before changing behavior.

The [exposure placement/reliability audit](raw-exposure-reference-v1.md) is complete.
Read-only, opt-in LibRaw stage observation and a reports-only paired runner reuse
the active decoder; no automatic brightness correction or production behavior changed.
Four full-size RAW pairs have matching camera fingerprints, geometry, technical
statistics and existing context. Full means/extrema also match earlier BASE-01A.

The portrait sRAW reports pre-scale data maximum 17002 against scale maximum
16383, with 62 green output-ceiling samples: a processing-headroom warning, not
proof of sensor saturation or the cause of global darkness. Night plateau and
magenta-core uncertainty remain unresolved; retained lamp/forehead crops were
reopened and inspected, not rebaselined or cosmetically whitened.

11 new audit tests, 21 baseline tests, 44 related Python regressions and all nine
rebuilt Release CTests pass (44.75s final native run). Accepted corpus report:
`test-outputs/base01-exposure-final/report.json`; failed initial validator report
is explicitly excluded. Only compact JSON/logs were produced: 74755-byte final
session peak under a 16 MiB guard; aggregate 123.75 MiB and D: free 20.69 GiB.

Decision at that gate: accept the observer and explicitly recorded relative units;
HOLD calibrated camera placement, photographic defaults and film integration. The
next review was ONE separately versioned fixed-normalization/headroom candidate, with
demosaic/precision, linearity, clipping, geometry and real-image gates. Do not fit
frame brightness to Lightroom, infer absolute exposure from EXIF, or silently
disable scaling in the app. Known-light calibration remains unavailable; do not
repeat uncontrolled calibration fits. Grain and spectral recovery stay parked.

## BASE-01A Completed Viewing Reference (Historical Gate)

The approved offline baseline is implemented and evaluated.
[Contract and commands](raw-baseline-reference-v1-contract.md);
[findings and explicit decision](raw-baseline-reference-v1-findings.md).
Accept the controlled offline reference, HOLD a finished photographic default and
app/film integration. The exact pinned ACES view is not camera exposure calibration.

21 new baseline tests, 44 related Python regressions and all nine Release CTests
pass. Four full-decode RAW cases plus night 2048px convergence complete; scene
buffers remain unchanged by viewing. Actual overviews/crops were opened and
inspected. Zero-EV views still look dark; the clipped lamp remains magenta before
and after ACES. Neither is repaired with a compensating film curve or whitening.

Next bounded work is camera exposure placement and clipping reliability, using
the existing RAW/DNG metadata and normalization evidence, BEFORE film-record
conversion. Do not restart spectral recovery, tune stock curves against an
uncalibrated placement, or mistake an attractive view for calibrated material.
Grain stays parked; the app renderer, defaults, saved edits and installer are unchanged.

Eight reviewed PNGs are retained under `test-outputs/_retained/base01-reviewed`.
Reports, metadata, commands and retention manifests remain. Generated proxies
and redundant PNGs were pruned after validation/review; historical report paths
must not be mistaken for currently available maps. Research storage: 123.66 MiB;
shared offline OCIO install: 12.73 MiB inside the active build, no global Python changes.

## BASE-01 Foundation Review (Approved For BASE-01A; Historical)

User direction: a controlled baseline beyond Lightroom-parity development, useful
for negative / slide film and correctly staged spatial effects. The
[current-system and industry review](2026-11-25-scene-referred-baseline-review.md)
compares approaches, preserves earlier failures and proposes BASE-01A (zero-film
baseline/reference view) before film-record/readout qualification and integration.
That review approved BASE-01A, now implemented above, not an all-stock rewrite.
Reuse the technical decoder and existing density/benchmark infrastructure;
do not restart the rejected matrix or parked spectral solver. Grain stays parked.
The review itself generated no app behavior or research render artifacts.

## HAL-03 Offline Exposure-First Reference (Implemented; Integration Held)

Approved contract: [exposure-first reference v1](halation-reference-v1-contract.md).
The isolated native RAW adapter and Python reference implement bounded direct /
transmitted / returned exposure, normalized physical-scale scattering, and joint
development through independent authored layer curves. No production renderer,
stock defaults, saved edits, goldens, grain or bloom are changed.

Completed: analytical tests, full-decode RAW evaluations for night / portrait /
reflective highlights, fixed-EV visual inspection and a 1536-versus-2048 night
proxy convergence check. [Findings and integration decision](halation-reference-v1-findings.md)
are the acceptance record; numerical success is NOT visual/physical calibration.

Next work is NOT another radius/gain sweep. The remaining gate is a defensible
camera-band -> effective-film-layer / dye-readout model with explicit RAW ceiling
uncertainty. The technical night baseline itself has a flat magenta lamp core;
the synthetic curves also produce purple casts before halation. These are not
fixed by transport and must not be hidden by automatic whitening. No claim of
recovering saturated radiance or exact CineStill calibration is supported.

Storage: old duplicate build trees and full-resolution research dumps were pruned
under the guarded cleanup. Historical reports may reference unavailable maps;
the cleanup manifest is under `test-outputs/_retained/cleanup-20261125-021927-949`.
New runs use the existing active build and read-only original RAWs.

## User Observation And Next Review: Camera Input Versus Film Response

2026-11-25: user found the experimental RAW views visually similar to flat/log
profiles and sees value in using the less-rendered input for controlled film
emulation. They also found them too dark / contrasty for that appearance. Preserve
this direction for a future controlled RAW foundation / diagnostic viewing mode;
it is an observation and product opportunity, NOT acceptance of the current color
rendering, proof of log encoding, or permission to conceal clipping with a look.

Verified distinction: HAL-03 identity views transform decoded camera RGB through
the technical camera matrix and apply fixed-EV clipped sRGB display encoding.
They are NOT log encoded. The alternate synthetic-layer views apply authored
nonlinear curves and are not an unrendered/log input either. Flat-looking output
alone does not establish retained dynamic range or correct exposure placement.
Changing only a diagnostic view must not change the underlying film exposure.

The next task crosses two boundaries, not one: RAW preparation / technical color
characterization, then effective film-layer exposure and film development. A
camera-to-common-space transform does not identify film sensitivities. Retain
the existing scene-linear decoder, density material/output separation and
COL-01A benchmark. The rejected constrained matrix remains rejected; the
spectral recovery route remains parked. Do not start another equivalent fit or
solver cycle under the new halation task name.

Proposed bounded sequence, for review before model implementation:

1. Audit and specify the zero-return camera input / exposure placement / diagnostic
   view using the existing technical RAW path. Test neutral and colored exposure
   ramps, signed coordinates, WB conventions and clipping uncertainty. Explain
   darkness / contrast by stage, not by an arbitrary global contrast correction.
2. Review viable effective film-record mappings against the existing benchmark
   and prior failures. Declare illumination assumptions, nonnegative transport
   representation and film-layer / dye-readout limits before choosing a candidate.
   Preserve measured density curves separately from an authored positive view;
   do not use the rejected HAL-03 synthetic curves as photographic ground truth.
3. Only a reviewed candidate earns an offline implementation and fixed-scale RAW
   comparisons with halation off first, then the unchanged HAL-03 transport.
   Keep camera-specific preparation separate from stock-specific behavior and
   display rendering. No app integration or new spectral-recovery work is approved
   merely by recording this roadmap.

The input-versus-view distinction is consistent with the separation of camera
input characterization and output rendering in the
[ACES input-transform documentation](https://docs.acescentral.com/system-components/input-transforms/).
This is architectural guidance, not a decision to migrate this project to ACES.

## HAL-02D Diagnose Rejected Halation (Historical; Superseded By HAL-03)

HAL-02C is user-rejected, NOT visually accepted. The actual night RAW proves
the local-contrast gate discards 98.16% of the lamp-core source at extreme controls
while retaining 97.06% of the no-entry-sign region. Red-channel promotion also
selects a sign with luminance below onset. Lowering the threshold worsens lamp
rejection. [Diagnostic evidence and proposed next work](2026-11-25-halation-source-diagnosis.md).

Opt-in native intermediate maps and an offline inspector are implemented. An
outward-spill candidate passes source-size/threshold tests and reduces the sign
wash, but remains visually insufficient; a stronger/wider candidate adds purple
spill. Neither candidate is promoted. Code/tests are preserved in a research patch;
actual images/reports remain under `test-outputs/hal02d-*`. Production rendering,
stock defaults, grain, app executable, goldens and installer remain unchanged.
Final checkpoint: nine Release CTests and eight inspector tests pass; all nine
fresh diagnostic PNGs match the prior production captures exactly. Explicitly
build the audit target after core changes; it is excluded from the default build.

The user's follow-up rejects the color-heuristic premise. The
[transport review](2026-11-25-halation-transport-review.md) supersedes the immediate
next step below: audit RAW decode headroom first. The legacy path uses clipped
16-bit linear sRGB output; the DEFAULT Adobe path is already developed/display
rendered. Neither pre-film capture is unbounded scene exposure.
Proposed model is bounded band-selective return exposure developed with direct
exposure, not semantic emitter classification. The offline HAL-03 reference now
implements this proposal; the app still uses the rejected HAL-02C behavior.

Earlier proposed work, retained for context: compare exposure-stage scattering against the
late screen composite with identical source fields, inspect RAW/TIFF lamp-edge
cross-sections and portrait/reflective controls, then integrate only a visually
successful, bounded-memory candidate. No more blind gain/radius tuning. Existing
small-emitter preview loss and post-film Bloom knee remain separate open issues.

## HAL-02C Stronger CineStill Emitter Response (User Rejected)

User rejected the remaining pale/weak result at maximum controls and approved
the emitter-response work. [Implementation and bounded scope](2026-11-25-halation-emitter-response.md):
800T-only opt-in reads pre-normalization/pre-baseline exposure, uses a red-sensitive energy
approximation and bounded growing deposit, independent developed-source bloom,
and a compact-source contrast gate. Ungated/weakly gated skin/paint responses
were rejected and retained as evidence. Diffuse global suppression is NOT active
in the night RAW and was left unchanged. No new full-resolution blur or persistent
field; source/background proxy work is bounded. Grain remains untouched/parked.
The final normalization-clamp finding required two-phase source capture: an extra
source-reading pass, not a third full-resolution RGB working image. Nine Release
CTests pass (36.01s), Film Exposure red spill grows at 0/+1/+2 EV, and all non-800T
reference output is unchanged from HAL-02B. Full default/extreme-red night exports
complete at 4894x3264 RGB16 without guard overrides. Final RAW and TIFF app
control/persistence/reset smoke checks pass with zero failures. Implementation
complete at that checkpoint; subsequent user visual review rejected it. Separate v3 references leave
all historical goldens and tolerances intact.
Stop after final regression/export/app validation and user visual review; do not
keep increasing gains. Existing pale flare, upstream small-emitter preview loss,
extended-source/reflective-surface classification and post-film Bloom knee remain
explicit open issues. Installer unchanged.

## HAL-02B Halation Color And 800T Defaults (Completed)

User approved halation Saturation and red/amber Color controls and a bounded
800T-only default change. [Implementation, API and evidence](2026-11-25-halation-color-controls.md):
controls affect only deposited halation, with two RGB transforms per frame and
no extra image passes. 800T redistributes core to red fringe and reduces material
bloom; strength/onset unchanged. Grain remains parked. Native session tests pass
for preview/proxy/export control propagation; actual night RAW full exports pass.
Other-stock regression output unchanged from HAL-02A. Separate 800T references
preserve old goldens and unchanged tolerances. Next: user visual review, then
small-emitter preview preservation and the separate post-film Bloom knee issue.
All nine Release CTests pass; final spatial fallback/clamp checks pass. Desktop
RAW UI row/control/persistence/reset checks pass with zero failures and both new
slider rows visually inspected. Full default/red night TIFF exports complete.
No physical calibration claim, HTTP exposure, installer update or further grain work.

## HAL-02A Halation Locality And Bloom Memory (Completed)

HAL-02A and BLOOM-01 implementation approved and completed, including the full
24MP RAW export check. [Result and limits](2026-11-24-halation-locality-bloom-memory-result.md):
material no-emitter/distant-pixel/vanishing-spill regressions pass; inactive blur
families skipped. Post-film Bloom streams its intermediate images with exact
captured RGB8/RGB16 output parity; measured assay process peak 527.64 -> 385.35 MiB.
All nine CTests pass, old preview refs unchanged (21 exact, 3 tiny intentional
Velvia corrections within unchanged tolerances), desktop rebuilt and real-NEF UI
smoke passes. CineStill 800T / strong halation / Bloom 100 full 6048x4032 RGB16
export succeeds without memory overrides. New frozen post-bloom parity refs are separate. Do not claim small
emitters fixed, post-film knee locality fixed, merged bloom, or physical calibration.
Those are explicit next work; grain remains parked.

User accepted grain provisionally and explicitly parked further grain work.
The [halation/bloom audit and proposed roadmap](2026-11-24-halation-bloom-audit.md)
reproduces loss of a small light before preview thresholding and a no-emitter
color change from global shoulder compression. It also identifies separate
material/post-film bloom stages and a code-derived ~1.82 GiB post-bloom buffer
estimate at 6048x4032 (not a measured peak). Diagnostic target and evidence only;
production behavior unchanged. Proposed next: HAL-02A effect-locality fix, then
BLOOM-01 bounded memory/unused-work changes. The user approved that implementation;
see result above. Do not reopen grain tuning or the parked spectral recovery solver.

## TEX-01F Grain Control Response (Parked By User)

User approved the control-response work after maximum-settings inspection.
[Implementation and evidence](2026-11-24-grain-control-response-results.md) records
the exactly flat baseline upper-strength response, anchored upper-range strength
and size expansion, and energy-normalized roughness distribution shaping. First
size expansion was visually rejected as too broad and reduced before integration.
All nine native tests, 38 Python tests and 24 unchanged preview goldens pass.
Desktop rebuilt; independent-control RAW UI captures pass and show useful response.
Full portrait AND original outdoor defaults remain byte-identical to TEX-01D.
Default/middle/maximum full exports complete for the portrait and original outdoor
RAW, plus a second portrait. Outdoor multi-case run safely hit the memory guard;
fresh-process middle/maximum retries succeeded without bypassing it. The offline
assay supports isolated settings and scopes sessions per case; production export
memory logic is unchanged. No timing veto, preview-only boost, new persistent field
planes or pipeline-ID migration. Saved manual extremes intentionally change.
Implementation committed as `498cbac`; next is user visual review, not further
automatic range expansion. Maximum settings are intentionally aggressive; neither
response tests nor visible grain establish physical realism or visual acceptance.

## TEX-01E Preview Grain Inspection Fix

Follow-up user inspection rejects the weak response at maximum strength/size/
roughness. The [control-response review and proposed work](2026-11-24-grain-control-response-plan.md)
identifies strength compression/capping, narrow size mapping and weak roughness
mixture range. TEX-01E is a bounded display fix, NOT acceptance of control range.
The user subsequently approved implementation; see TEX-01F above. The proposal
remains a historical review, not a reason to repeat the investigation.

User reports invisible grain even at maximum settings. The previous Fit smoke
proved nonzero differences, not usable zoomed grain inspection. The
[regression/fix record](2026-11-24-preview-grain-detail-fix.md) traces fixed 1024px
preview enlargement after grain averaging and JPEG loss. Implemented debounced
higher-resolution cached-draft previews with stable analysis and lossless RGB8
delivery. No grain kernel/profile/export retuning, arbitrary strength boost, timing
qualification loop or abandonment of the improved structure. Native and desktop
Release builds succeed; all nine CTests and 38 Python grain tests pass, with all
24 ordinary preview goldens bit-exact. Real portrait CR2 and TIFF UI checks at
400% zoom show visible extreme grain, actual 2048px detail and return to 1024px
Fit, with zero script failures. This addresses zoom inspection within the 2048px
draft ceiling, not native 1:1. Installer unchanged. Next: user verification on the
reported photo; native-resolution ROI and before/detail parity remain open.

## TEX-01D Enabled Integration

User clarified that TEX-01C's visual improvement must be preserved and its preview
and performance blockers addressed, then explicitly requested integration. This
supersedes the earlier PARKED development status. Their later explicit acceptance
of laptop timing as non-blocking also supersedes the default-OFF release decision,
without rewriting the historical failed cost verdict. The
[integration review/contract](2026-11-24-grain-integration.md) tracks the bounded
source-coordinate area-sampling implementation, extra cache/memory costs and open
nonlinear/output differences. Source-field box projection, reuse and seam/fractional
scale checks are implemented; legacy and candidate spatial tests pass. Candidate
session preview/proxy is connected. Portrait RAW integration completes four exports
and four previews: all exported TIFFs are exact to TEX-01C, while default preview
background residual deviation improves from 4.965 to 0.819 versus fitted export
0.556. All 24 fixed cost-corpus float fixtures also remain exact after the loop
hoist; the complete 344-row run still fails two cold and three warm limits against
the historical legacy reference. No overall speedup is claimed. Integration remains
complete through default enablement and rebuilt-app smoke. User
subsequently explicitly accepts timing as NON-BLOCKING because the laptop is in
active use. No further fixed timing qualification. Outdoor exports are also exact
to TEX-01C, previews improve, repeated warm JPEGs match, projection cache is reused,
and the single-caller storage/replacement audit completes. Enabling structure by
default is complete; nine enabled Release CTests and 38 Python grain tests pass.
Source extents match full CR2 (adobe/legacy), NEF (adobe) and rendered TIFF decodes.
Final nine Release CTests pass (15.95 seconds); desktop Release rebuild and real-NEF
Portra 800 grain 0/2 smoke finish with zero script failures. Final cache weakly
identifies its source rather than pinning an obsolete full-size field; the second
memory audit confirms low steady usage even between source and view replacement.
New model references are separate; old golden files remain untouched. Installer
unchanged. Evidence and commands are in the integration document.
No stock/kernel retuning, discarded visual improvement or weakened timing gates.
Next: user visual review of default and larger grain settings. Remaining work:
smaller preview/filter/nonlinear discrepancies, true zoom/crop sampling and special
camera crop/aspect coverage. Timing observations are explicitly NOT a blocker;
do not resume repeated benchmark qualification or discard the new model.

## Historical TEX-01C Qualification

TEX-01C approved by "right, lets go" after the diagnostic proposal. The
[frozen candidate contract](grain-structure-candidate-v1-contract.md) defines one
fine/coarse kernel and continuous roughness mapping behind a default-OFF build
flag. Preserve current shipping appearance; qualify fixed-seed visuals and complete
cost/memory evidence before any enablement. No density adapter or stock retuning.
Implementation `362e04a`: native Release build, direct throwing spatial checks and
assay self-test pass. All 36 runner tests pass. Fresh legacy cost reference is
COMPLETE in 257.235 seconds with all 24 floats exactly matching the older baseline.
[Candidate result](2026-11-24-grain-structure-candidate-result.md): complete cost
run FAILED three warm gates (largest 200.339 ms over its limit). All cold and
matched memory gates pass, as do eight scoped Release CTests. Candidate remains
PARKED / UNQUALIFIED / default OFF; no retuning or rerun. Visual evaluation is
complete: less cloudy mottling in full portrait/outdoor exports, but an inherited
native-preview vs fitted-export visibility gap is accentuated by the finer model.
This is a scale/sampling blocker, not a claim of calibrated film realism.
Candidate scoped Debug spatial passes (48.11 seconds); all nine RESTORED default
Release tests including legacy goldens pass (25.38 seconds), and 36 runner tests
pass. Twelve fresh full RAW exports and their previews were produced across the
portrait candidate / outdoor candidate / outdoor legacy runs. Native cache is
field ON / structure OFF, desktop/installer unchanged. Evidence complete; do not enable.
Next: review full-frame grain coordinates and pixel-footprint/preview sampling in
the EXISTING legacy and candidate paths before proposing a bounded fix. Do not
restart texture tuning or repeat cost runs. Density adaptation, HAL-02, profile
PGI calibration and PARKED spectral recovery remain separate open work.

The user supplied grain-off/default/custom portrait renders and approved fixed-seed
diagnosis, including running exports ourselves. The
[diagnostic contract](grain-structure-assay-v1-contract.md) separates four real RAW
exports from 24 isolated fixed-seed structural probes. No shipping grain-model
change is authorized by this diagnostic alone. The first run stopped before any
export because the assay wrongly assumed scene-linear input; default CR2 handling
is `developed_raw`. That boundary is corrected and the failed run preserved.
[The corrected result and TEX-01C proposal](2026-11-24-grain-structure-result.md)
are complete: four lossless full RAW exports, 24 fixed-seed probes, all 39 image
hashes/precision/dimensions independently checked, 108.098 seconds total. Increasing
size broadens correlated patches at nearly constant flat-patch variation; current
roughness scarcely alters broadness. Source also exposes a zero/epsilon roughness
mapping discontinuity to test before migration. All nine Release CTests and 32
runner tests pass. No renderer, saved-look, app or installer change.
Next: review ONE bounded fine/coarse structural candidate with continuous roughness,
legacy fallback and fixed performance/memory qualification; no repeated diagnosis.

The final independent spectral-recovery test is finished and
[the route is PARKED / UNQUALIFIED](2026-11-24-spectral-recovery-parked.md).
Do not begin another solver, scaling, precision or acceptance-gate revision.
Preserve valid B1/B2 deliverables; N2/full B3/native recovery integration is blocked.

The [spatial film review](2026-11-24-spatial-film-review.md) is complete. Approved
TEX-01A: extract/reuse the bounded native grain field, explicit core-only material
identity/1:1 coordinates, exact legacy output parity and fixed cost gates.
TEX-01A's pre-edit baseline reached its external 120-second deadline before the
full corpus completed. The user explicitly approved raising the benchmark deadline
without skipping important checks. A new, independently validated 900-second run
is tracked in [the extended baseline contract/result](2026-11-24-grain-baseline-extended.md).
The original partial floats/timings remain preserved, not overwritten. All corpus,
sample counts, single-thread setup and candidate parity/cost gates remain fixed.
The extraction and material identity/ROI API are implemented and now enabled by
default after explicit user acceptance. [The qualification result](2026-11-24-grain-field-result.md)
records exact parity for all 24 fixtures and successful ROI/cache/storage tests,
but one of sixteen timing gates failed: warm 512-square mono p95 23.8977 ms vs
23.7993 ms allowed. The user accepted this 0.0984 ms miss and requested enabling
the candidate. This is an explicit release decision, not a benchmark pass; the
original report and thresholds remain unchanged. No retry/tuning to rescue it.
See also [the original spatial result](2026-11-24-spatial-controls-result.md).
The app already has log-RGB grain, bounded noise/caching and halation; this is NOT
a request to recreate them. Focus on material-versus-output behavior, deterministic
coordinates/scale, preview/export consistency and CPU/memory.
Material identity remains an explicit core-only API; the shipping wrapper retains
legacy seeds and appearance. The halation bug fix
corrects the reversed UI threshold and mismatched renderer ceiling; stock strengths
and grain appearance are untouched. HAL-01 passes native/session checks and all
nine Release CTests; desktop Release rebuilt, real-NEF offscreen smoke completed
with zero script failures. Three Velvia goldens were updated only after exact
old-onset reproduction and 21 unaffected exact references were audited. Detailed
evidence and limitations are in the result. Installer not rebuilt.
The extended baseline is now COMPLETE in 186.49 seconds total: all eight cases,
24 fixtures, 80 cold / 240 warm samples, every previous 21-fixture overlap exactly
matched. The original baseline had twelve runner contract tests; current candidate
and memory tooling has 23 passing contract tests. See the linked result for timing,
hashes and memory limitations. No renderer/app behavior changed by the extended run.
Matched old/candidate memory audits also pass for one/two calling threads through
cache replacement, frame release and thread exit, with all private/resident/peak
growth under 2 MiB. Candidate functional Release CTests (all nine) and scoped
Debug spatial checks pass. The original timing verdict remains FAILED; the
specific miss is accepted by the user, without changing general gates.
Implementation `e11ecc5`; enablement validation is recorded in the linked result.
Both native/desktop caches confirmed ON and Release builds succeed. All nine
enabled Release CTests pass (23.46 seconds); all 23 runner tests pass. A real-NEF
desktop smoke with CineStill 800T and grain strength 0/2 finishes with zero script
failures; inspected photo-only captures differ. No new full RAW export assay.
Installer unchanged. No shipping grain appearance change or speedup is claimed.
After structural work, review density-conditioned grain and remaining preview
scale limitations before their implementation. No material-density adapter or
grain-law retuning yet. [Core API/build contract](grain-field-v1-contract.md).
Open HAL-02: a user's original problematic RAW/stock/control combination and visual
acceptance are still needed; these control fixes do not prove every faint-halo
report has the same cause. Tiny-emitter loss before the already-reduced preview
source, material exposure units and stock-specific physical behavior remain separate.

## Parked Segment: COL-01B Recovery

2026-11-24: NUM-02 efficiency/backend [review and proposed N1/N2 roadmap](2026-11-24-spectral-solver-efficiency-review.md)
completed; N1 implementation approved in the next user turn. Isolated backend,
fixed pilot, hash-locked dependencies and [run/report contract](spectral-qp-pilot-v1-contract.md)
implemented in `5afb221`. N1 STOPPED on its fifth primary solve: bright D50
neutral passed XYZ/bounds but exceeded independent stationarity 1e-10. Four
completed cases are not a full speed/accuracy qualification. N2 is blocked;
see [the result and bounded next review](2026-11-24-spectral-qp-pilot-result.md).
The follow-up [refinement review](2026-11-24-spectral-qp-refinement-review.md) is
complete: recommend one N1b revision with six rather than three polishing
corrections, same gates/model/caps. N1b approved by "please run", implemented in
`765db16`, and [qualification STOPPED](2026-11-24-spectral-qp-refinement-result.md)
after 41 validated candidate cases on tungsten near-black's 20000-iteration limit.
Previous bright-neutral precision failure is cleared; this new case never reached
polishing. N2 is still blocked. The [final backend/formulation review](2026-11-24-spectral-recovery-final-decision.md)
recommends ONE Clarabel N1c attempt rather than another OSQP transformation.
N1c approved and implemented in `90e9f33` with an isolated hash-locked environment.
Its one qualification run stopped on the second analytical case: zero-input
spectrum error 1.706e-7 exceeds the fixed 1e-8 gate despite Solved status.
The declared stop rule is now exercised: recovery PARKED; TEX-01 review next,
preserving B1/B2 and all failed evidence. No further tuning loop or fallback.
A read-only enumeration finds 459 exact unique recovery inputs
among 1104 logical patch evaluations and three reusable XYZ operators. This is a
work-reuse opportunity, NOT a measured speedup. Preserve the old timeout and model.
The original review installed nothing; the approved follow-on uses a separate
hash-locked research venv. The approved N1b changed only the correction count;
no settings were changed after seeing its failure. No app dependency or film-model
change was made. App responsiveness remains a separate gate.

Representation/uncertainty [roadmap](2026-11-19-film-record-representation-review.md)
approved for B1..B3 implementation. B1 context tracing is implemented and validated;
B2's complete envelope is valid. B3 is implemented but qualification STOPPED on a
per-solve wall deadline after six successful cases; no complete accuracy verdict.
B4 native delivery is not started or authorized. [B1 API/run contract](raw-context-v1-contract.md)
and [B2/B3 contract](film-record-uncertainty-v1-contract.md).

Key clarification: relative WB plus the retained nonsingular applied matrix does
not inherently destroy DECODED camera RGB. Earlier 16-bit decoder loss, missing
propagated illumination/profile context and fundamental spectral ambiguity are
different issues. `SceneLinearRaw` already retains the applied matrix; its file
wrapper discards other useful context. Camera matrices/WB are not spectral data.

Proposed bounded commits: B1 RAW-context/decode audit without pixel changes;
B2 known-illuminant metameric-envelope benchmark; B3 one explicitly bounded smooth
recovery comparison. Keep COL-01A frozen, require independent numerical checks,
and stop after one candidate. No per-pixel spectral editing engine or automatic
scene-wide chemistry remapping. See review for gates, timing caps and exclusions.

## Completed Goal: COL-01A

Build an evidence-backed film-record benchmark before replacing the identity
record matrix or inventing development coupling. The [color-record review](2026-11-19-film-record-color-review.md)
compares approaches, defines the proposed fixtures/held-out tests and separates
RAW exposure calibration from output brightness.

Status: approved benchmark implemented and validated. One constrained candidate
fails the predeclared gates and is rejected; no corrective fitting iterations.
User confirmed no chart RAW captures are available. Measured camera/film
calibration cannot be claimed. No renderer/profile changes in this step.
SH-01/OUT-01 are closed scoped
experiments, not candidates for another appearance-tuning cycle.

Next goal: COL-01B representation/uncertainty study, now reviewed above. Compare
illumination retention and metameric limits against offline spectral recovery
or a positivity-safe compact approximation; use COL-01A as the unchanged baseline.
First propose corpus/evidence, runtime cost and acceptance gates. No new runtime
implementation, matrix fitting or scene-wide chemistry adaptation is authorized
by this handoff alone. [Commands and contract](film-record-benchmark-v1-contract.md).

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
| CAL-02 | RAW gray/exposure-to-log-H calibration unknown | Metadata audit complete; no chart captures; keep absolute calibration open and digital-parity offsets separate |
| COL-01 | Identity effective-record basis and unmeasured coupling | B1/B2 valid; recovery PARKED after final independent check; no full color-accuracy verdict; coupling unfitted/OFF |
| RAW-CTX-01 | Research output drops neutral/derived white/profile context | B1 complete: metadata and inverse audit validated, no pixel changes |
| RAW-DECODE-01 | 16-bit processed camera decode does not establish sensor headroom | B1 documents scaling/maximum adjustment and integer loss; sensor audit/replacement remains separate scope |
| OUT-01 | Authored positive view is not scanner/print characterization | Neutral reference milestone complete; measured scanner/print characterization remains open |
| NUM-01 | Signed/zero records, exposure floor and near-base precision | Near-base loss/zero glow prevented in authored view; positive sub-floor separation remains unsupported |
| NUM-02 | Recovery backend not numerically qualified | PARKED: final N1c failed zero analytical coordinate accuracy; retain all evidence, no further solver/gate revisions |
| TEX-01 | Grain integration and usable control ranges | TEX-01F implemented and provisionally accepted; user parked further grain work |
| HAL-02 | Preview small-emitter loss and nonlocal shoulder changes | Material locality fixed/tested; HAL-02B small-emitter preservation remains next |
| BLOOM-01 | Duplicate bloom stages and large post-bloom storage | Streaming/unused-work optimization complete with exact captured output parity; separate stages and post-bloom locality remain open |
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

Handoff at OUT-01 completion: COL-01A benchmark-first scope, then evidence
fixtures and reference/identity comparison. Now completed below; see the [color review](2026-11-19-film-record-color-review.md).
The [output contract](density-reference-output-v1-contract.md) retains API/run
commands. Neutral output does not establish calibrated film.

## COL-01A Validation And Decision

One constrained candidate, zero corrective fitting iterations. Decision:
**reject candidate for renderer integration**. Keep the original identity profile,
experimental coupling OFF and all rendering defaults unchanged. This closes the
approved benchmark, not film-color calibration or the broader COL-01 problem.

The fixture transcribes three cubic sensitivity paths from E-4050 page 4, with
reviewed hash/axes/record mapping and per-record support. Graph and original page
were visually compared. CIE tables are checksum-pinned in an ignored research
cache. An initial Illuminant A checksum discrepancy was investigated, not ignored:
the current CSV matches official revision-2 metadata while the landing page lists
the older checksum. See [source/API contract](film-record-benchmark-v1-contract.md).

92 deterministic synthetic reflectances: 39 training, 48 held out, 5 neutral
validation. D50 reference gains stay fixed for all six illumination/tail scenarios;
no patchwise or per-illumination film-target rebalancing. Known spectra are projected
forward; no RGB-to-spectrum recovery or measured chart dataset is used.

Candidate, rows red/green/blue (tiny optimizer residual rounded here only):

```text
[1.000000, 0.000000, 0.000000]
[0.000000, 0.885494, 0.114506]
[0.000000, 0.000000, 1.000000]
```

Held-out absolute record-exposure errors (EV); targets above 1e-6 only:

| Tail / illuminant | Identity median | Candidate median | Identity p95 | Candidate p95 |
| --- | --- | --- | --- | --- |
| Nominal / D50 | 0.276677 | 0.228292 | 1.757428 | 1.712016 |
| Nominal / D65 | 0.382958 | 0.319440 | 2.067071 | 1.924538 |
| Nominal / A | 0.810704 | 0.841140 | 1.789416 | 1.787704 |
| Decay stress / D50 | 0.276550 | 0.227062 | 1.751099 | 1.663435 |
| Decay stress / D65 | 0.404889 | 0.315367 | 2.029086 | 1.874135 |
| Decay stress / A | 0.795815 | 0.809751 | 1.775609 | 1.764854 |

Nominal median improvement is about 17.5%, below the predeclared 20%; tail stress
is about 17.9%, also insufficient. Both p95s improve, but cannot override the
failed median gate. A illumination worsens the median. No excluded targets or
nonpositive constrained predictions in any held-out scenario. Detailed per-record,
family and maximum errors remain in the report. Red nominal median stays 0.733605
EV and maximum 2.339145 EV: the constrained fit did not solve red-record mismatch.

The signed diagnostic's nominal median is 0.188245 EV but p95 is 14.414316 EV,
with NINE nonpositive record predictions (penalized, not excluded). Its apparent
aggregate median benefit is not a usable positivity-safe solution. This does not
prove all signed/nonlinear models fail or justify bypassing the native floor.

Native assay applies identity and candidate to all 92 patches through material,
diagnostic output and neutral-reference output, using identical controls. Held-out
per-channel MSE against the synthetic spectral-model target:

| Stage | Identity | Candidate |
| --- | --- | --- |
| Effective density | 0.0168613372 | 0.0132504983 |
| Diagnostic positive ProPhoto | 0.0025813527 | 0.0023710820 |
| Neutral-reference positive ProPhoto | 0.0026609996 | 0.0024497864 |

These improvements do not change the gate decision; neither output may conceal
remaining material error. They are model-reference MSE, not measured film or
perceptual color accuracy. No full-image renders of the rejected matrix are needed
for this decision, and no candidate was deployed to the RAW renderer.

Validation: 14 Python/source/native contract tests pass with ZERO skips against
Release, and the same 14 against Debug. They exercise fixture reproduction,
coarser extraction, support/tails, gray/zero/gain equivalence, illuminant separation,
matrix constraints, deterministic repeat, negative prediction penalties, malformed
native contracts, output preservation and write/close failure cleanup. PyMuPDF
emits five third-party SWIG deprecation warnings. All SEVEN Release CTests pass
(17.05 seconds); both scoped Debug density/output tests pass (0.45 seconds).
The previously known broader Debug TEST-01 remains OPEN; no assertion was changed.

Original and repeated benchmark report SHA-256 match:
`721aa93c2bb483857b2ed48e2c55e61dc81c604207d9a18df3a2f86e51743033`.
The native test also verifies byte-identical repeat reports. Existing runtime
sources, identity profile and SH-01/OUT-01 fixtures were not edited; Release
legacy golden tests pass. The old default preview was not freshly rerendered in
this offline milestone. No performance or stock-accuracy claim follows.

CAL-02.1 audit: the car NEF is Nikon Z5_2, ISO100, 1/400s, f/6.3; lighthouse NEF
is Nikon Z 9, ISO64, 1/3200s, f/2.8. Both paired 16-bit TIFFs declare Adobe Standard,
As Shot WB, Exposure2012=0, HasSettings=True and AlreadyApplied=True, with the same
ICC hash and full crop metadata. NEF XMP camera-raw-defaults instead declares
Camera Standard; namespaces are retained to avoid equating defaults with applied
development. Capture settings agree, but these are NOT linear radiometric or
measured-gray references. No baseline-exposure offset was inferred or applied.

Ignored artifacts: `cpp_engine/out/build/col01a-benchmark{,-repeat}.json`,
`col01a-native-assay.json`, `col01a-raw-metadata.json`, `col01a-sensitivity.png`
and `cie-spectral-cache/`. Installer, app and original photographs unchanged.

Stop/handoff: COL-01B must review how much film-record response is identifiable
from white-balanced RAW RGB, what illuminant metadata is retained, whether a
permitted measured reflectance corpus changes these findings, and whether an
offline reconstruction/positivity-safe model offers a justified compact runtime.
Set independent gates and cost limits before implementing it. Do not cycle back
to hand-tuning this matrix, the authored toe, neutral output or arbitrary NEF
brightness. CAL-01/CAL-02, spectral output identification and PERF-01 remain open.

## COL-01B B1 Context Validation

Implemented the approved versioned RAW-context metadata without changing technical
pixel arithmetic. Both research tools embed it. Decoder settings and output-code
counts distinguish integer processing from sensor clipping; source-WB-already-
applied and inferred-white flags prevent stronger spectral claims. The applied
matrix and explicit exposure remain available, with independent inversion checks.
[API, decoder source audit and commands](raw-context-v1-contract.md).

Half-size car/lighthouse RAW results:

| Metric | Nikon Z5_2 car | Nikon Z 9 lighthouse |
| --- | --- | --- |
| Matrix condition number (2-norm) | 2.10498887 | 2.13430899 |
| Maximum decoded-camera inverse error | 9.53711e-8 | 7.26727e-8 |
| Maximum decoder codes R/G/B | 972 / 1258 / 1412 | 0 / 8 / 0 |

Both real RAWs pass synthetic/context tests plus exact +1 EV equivalence in Release
AND Debug (maximum gain discrepancy zero). Seven offline auditor tests pass,
including changed-source rejection and independent SVD/shape/error validation.
Final fresh-core Release CTest run passes all seven targets (15.13 seconds),
including legacy goldens. No assertion or golden was weakened/re-recorded.
Scoped Debug scene-linear/density/output CTests pass; broader legacy TEST-01 remains
open. OpenCV Debug emits optional parallel-backend plugin lookup messages and uses
its available fallback; tests pass. Existing getenv deprecation warnings remain.

Both installed DCPs are identified by exact parsed-byte fingerprints; the offline
auditor validates them before recording SHA-256. Numeric profile SHA also binds
matrices/illuminants/flags. Car DCP SHA-256 is
`4bc39d91a20af9af573a5e75e4f3e71af898bf188908311a2cd91f50874c8380`;
lighthouse DCP is `97385c4b7232bcfdb9f4acfce7af2c9b4dfd1d20e7084561bf31bf3a5aa01dd8`.
RAW SHA is taken at audit time, not misrepresented as a native decode-time digest.

Fresh default density PNG preserves SHA-256
`A631A871C31BB197BDC1D3C7803C7D06FAAE8695ED4F231C81E998DB5363AEB3`.
No film profile, toe, coupling, display output or installer was changed. Reports
include NEW metadata, so JSON byte parity is not expected. No spectral image
planes were added. Extra research audit arithmetic is not a performance claim.

Decoder audit confirms auto-brightness disablement does not disable maximum
adjustment/scaling: actual requested values are `no_auto_scale=0` and
`adjust_maximum_thr=0.75`. Camera output passes through LibRaw's processed integer
representation. Do not invert a ProPhoto matrix and claim original-CFA recovery.
RAW-DECODE-01 remains open for a separately approved sensor-domain audit; B1 does
not change the decoder or promise recoverable sensor highlights.

Ignored outputs: `col01b-context-final-{car,lighthouse}.pfm` and JSON sidecars,
`col01b-context-verified.json`, `col01b-default-baseline.png` and JSON sidecar,
under `cpp_engine/out/build/`. Previous preliminary context artifacts also remain;
only final reports include the source-WB-already-applied flag. Next: B2 envelope
and B3 one-candidate comparison; no runtime deployment is authorized by B1.

## COL-01B B2 Envelope Validation

Implemented an offline conditional metameric-envelope benchmark using established
SciPy HiGHS linear programming. The frozen COL-01A source, target gains, synthetic
corpus, all baseline held-out/family scores and observer/illumination data are
verified before solving. No original benchmark/profile was edited. Numerical
operators independently reproduce the frozen trapezoidal integration.

All 3312 LP solves completed, with 1656 differing-film min/max record pairs.
All source records lie inside their intervals and all witnesses satisfy the
declared reflectance/XYZ constraints. Maximum absolute XYZ residual is
1.77636e-15. Observed elapsed time is 31.05 seconds on this host, NOT an interactive
runtime benchmark. Each of the six light/tail scenarios contains all 92 sources.

Example: for nominal D50 XYZ matching a flat 0.18 gray, the conditional record
intervals are red [0.02038877,0.63100040], green [0.10701202,0.27344326], blue
[0.08311973,0.41209578]. Flat gray itself has [0.18,0.18,0.18] reference records.
These are componentwise ranges over DIFFERENT spectra, not three extrema that
can necessarily coexist. Witnesses have many bound-valued samples and abrupt
wavelength steps. Do not market these broad mathematical envelopes as likely
natural-material errors or real-camera confidence intervals.

All 3312 witness spectra, solver messages/times and validation diagnostics are
preserved. B3 independently revalidated their cases hash, coverage, source
inclusion and XYZ reprojection before starting. B2 valid status does not qualify
a recovery model or calibrate camera/film chemistry. Sensitivity tails, known
illumination and bounded reflectance remain assumptions from the approved study.

Ignored B2 directory: `cpp_engine/out/build/col01b-b2-20261119-worker/`.
Its cases SHA-256 is `9071ccc358c75d9dbf6485ce210e7eca5c8149f44ec67b3c520dea6e83fdbdf7`.
The implementation SHA at execution is
`1045d903bb515957f23e53716492fbb2dc068410be697cb56772dc92c7a98340`.
The [contract](film-record-uncertainty-v1-contract.md) documents schema, commands,
source/solver versions, conditional limits and exclusive output/failure handling.

## COL-01B B3 Qualification Stop

B3's bounded smooth-recovery comparator and comparison/score paths are implemented
in the research tool. The ONE qualification attempt used the same implementation
SHA as B2. Its source attribution, explicit `[0,1]` bounds, analytic derivatives,
units and independent reintegration/interval checks are documented in the
[contract](film-record-uncertainty-v1-contract.md). No Colour runtime was added.

Execution stopped on the SEVENTH case, nominal D50 / known-light /
`bump_390_30` (source index 6), at the hard 10-second solve wall deadline. Six
previous cases completed successfully: five neutrals plus `bump_390_12`.
Those successful solves took approximately 0.016..5.866 seconds, with the
nontrivial cases taking 34..37 iterations. Total observed run time before stop
was 33.78 seconds. These are offline observations, not an isolated CPU benchmark.

Root-cause boundary: the numerical backend did not return within the declared
budget. The failing source is feasible under the SAME equality/bound constraints:
B2 independently validated its source and all min/max witnesses, with reference
records approximately [0.02000408,0.04196057,0.27768228]. Thus we must NOT report
this as a proof of spectral infeasibility, an input-unit failure, or an accuracy
failure. The timed-out solve's unfinished iteration/convergence state is unknown;
there is no evidence to attribute it solely to conditioning, a SciPy defect or
model inadequacy. High-dimensional constrained optimization cost is a concern,
not a settled causal diagnosis beyond the observed wall-time exhaustion.

The parent process preserved the failed solver response and partial witnesses,
terminated/joined its worker and returned exit 1. No full scenario score, held-out
accuracy gate, assumed-D50 comparison or post-sweep zero/near-black/gain/repeat
qualification completed. The default `accuracy_gate_pass=false` means NOT QUALIFIED,
not a completed accuracy rejection. This distinction is part of the report API.
No native two-view candidate assay was triggered, because its prerequisite did
not pass. Small-solver unit tests passing does not override this full-study stop.

No tolerances, resolution, solver, initialization, reflectance bounds or caps were
changed after the result; no recovery re-fit or rescue run was attempted. Numerical
qualification NUM-02 is now an explicit open issue. Next review should compare
established QP backends/cost on this SAME objective/constraints with separately
declared gates, before resuming the unfinished accuracy study. That is not approval
for a new film model, relaxed accuracy target, decoder replacement or runtime LUT.

Final research tests: all 32 pass, ZERO skips (13.00 seconds), covering the existing
14 COL-01A tests, seven RAW-context auditor tests and 11 uncertainty/comparator
contract tests. New coverage includes pinned baseline verification, exact operator
projection, bounded LP/QP smoke cases, independent witness validation, output
preservation, partial-failure logging, deadline handling and gate semantics.
There are nine third-party warnings: five PyMuPDF SWIG deprecations and four SciPy
`np.nextafter(where=...)` warnings under the pinned NumPy version. All bounds in
the current QP are finite, so the mask is true everywhere; no warning was hidden
and returned witnesses are independently checked. No library upgrade was performed.
Full B3 numerical qualification still failed as stated above. Legacy Debug TEST-01
remains open; scoped Debug and all seven Release targets pass as recorded in B1.

Commits: B1 `a429edb`; envelope/comparator implementation `c2b72c4`; this entry is
the separate B3 validation/handoff record. Ignored B3 artifacts are
`cpp_engine/out/build/col01b-b3-20261119-main/{report.json,cases.jsonl,events.jsonl}`.
They remain failed evidence, not replaceable success artifacts. No source RAW,
film profile, renderer default or installer was changed by the study.
Failed B3 report SHA-256:
`77e023bef3b8b86bd16dc9b55115428d57eade9f7187ee23cc45ad54314e9ff5`.
Final post-implementation default render `col01b-default-final.png` also matches
the original PNG hash recorded above; its JSON includes the final nested context.

## 2026-11-26: Forward Mapper JIT Environment And Assay

Resolved the global NumPy/Numba incompatibility using one hash-pinned, isolated
research venv under the active build on D:. No global packages changed and no
fallback/JIT bypass remains in the mapper. The original upstream compiled
interpolation passes both fixed COL nominal/tail benchmark gates. Worst error
still exceeds 2 EV; this is permission for offline photographic evaluation,
not proof of calibrated film response or app promotion.

Five new Python regression tests and all 11 tests in the active Release native
build pass. Compared with the preliminary interpreted assay, maximum held-out
prediction difference is 6.66134e-16 across six scenarios. Exposure scaling
probe error is zero. See [Implementation 04A](../scene-to-film/implementation-04a.md)
for findings, exact commands, dependencies, limitations and report paths.

Research artifacts total 350.29 MiB of the 1 GiB budget; D: has 19.74 GiB free.
The shared venv occupies 436.68 MiB within its explicit 768 MiB dependency budget;
download scratch was removed. No new renders were produced for this repair.
Next: complete independent material/readout diagnostics and actual RAW review.
Their ongoing source changes are not represented as completed by this entry.

## 2026-11-26: Independent Readout And Real RAW Gate

Completed the approved second implementation slice: generic checked mapping
results, full-definition material/readout compatibility, explicit authored
positive-record readout and an isolated RAW diagnostic runner. E100 uses its own
audited sensitivity fixture, not Portra's. No shipping render/default changes.

Ran a reports-only corpus pass followed by fixed -2/0/+2 Film EV comparisons for
night, reflective car and lighthouse. Portrait float-CFA capture is unsupported.
Inspected actual overviews and lamp/chrome detail. Numerical agreement passes,
but photographic output is held: curve-support holes, flat negative diagnostics,
overly steep/saturated reversal output and unresolved individual highlight/fringe
attribution. Neutral drift and reference contrast have explicit numerical causes;
no whitening, stronger glow or per-image fit was introduced to conceal them.

[Implementation 04B](../scene-to-film/implementation-04b.md) is the manual findings,
retention and reproduction record. 130 Python reference tests, seven storage
tests and 11 active native test targets pass. Retained artifacts total 372.66 MiB;
D: has 19.72 GiB free. Regenerable PFM proxies were pruned and their hashes/sizes
retained; original photos and active builds remain untouched.

Next reviewed segment: positive readout and curve-support policy, using established
implementations and declared source-data requirements. No coupling, custom solver,
photo-specific tuning, halation/grain work or automatic app promotion approved.

## 2026-11-26: Positive Readout And Support Source Review

Reviewed the pinned external print/scan/development/interpolation implementation,
profile metadata, Kodak E-4000/E-4050 and darktable negadoctor. No code, asset or
rendering-default adoption. [Readout/support review 01](../scene-to-film/readout-support-review-01.md)
records concrete options and a bounded implementation proposal for user review.

Key gap: effective Status M/A records are not isolated dye amounts. E100 publishes
separate normalized dye shapes, whereas the present Portra sheet gives minimum
and midscale-neutral spectra. Upstream processed E100 metadata also differs in
sensitivity criterion/reference conventions and lacks an exact source-hash match;
blindly combining it with our fixtures would be unqualified. First audit complete
plotted support; retain strict missingness. Endpoint hold is at most a separately
declared preview candidate, never automatic measured D-min/D-max.

Recommendation: E100-first optical reference, then one complete negative/paper
reference, with compatibility gates before connecting our material. No inverse
neutral flattening, new spectral solver or stronger color/glow compensation.
This is a documentation/research milestone: no new renders or runtime test claims.

## 2026-11-26: Optical Reference And Full Source Audit Implemented

Implemented the approved batch in [Implementation 05](../scene-to-film/implementation-05.md).
Full characteristic vectors add very little source range; E100 gains 0.11685 stop
low / 0.04621 high. Retained real-image probes gain three night and one car E100
sample, none for Portra; these are not full-pixel coverage statistics.

Pinned six selective source/profile assets (634,989 bytes) in the shared vendor
directory. Verified intact upstream optical functions and original JIT with known
inputs, typed profile-bound amounts and chunked computation. No Status-record
relabeling, new inverse solver, hidden tail fill or default change. E100's control
ramp is visually near-neutral; an explicitly unfiltered D55 negative/paper test
remains warm. Passive missing-spectrum bounds show why small luminance loss does
not necessarily bound paper exposure tightly. Paper full-output uncertainty and
proper print conditions remain open, not hidden with balancing.

140 Python reference, seven storage and 11 native target tests pass. Reviewed
source chart and neutral/color controls; no photographic/app acceptance claimed.
Retained compact evidence, pruned two duplicate dense reports with a retention
record, and kept research artifacts to 373.40 MiB (19.69 GiB free on D:).
Next gate: optical-material basis/provenance and printer illumination/spectral
support. Do not repeat the completed interpolation/coverage exercises or compensate
for missing representation with contrast, casts, halation or automatic whitening.

## 2026-11-26: Separate Optical Exposure Handoff And Printer Controls

[Implementation 06](../scene-to-film/implementation-06.md) connects actual scene
input to the pinned processed E100 optical basis, without relabeling Status
records or applying the earlier independent-material white gains. The profile's
own sensitivity maps 18.4% neutral to approximately unit exposure. Relative
scaling/locality and passive TH-KG3/CMY filtration pass independent controls.

Night, car and lighthouse comparisons were rendered at -2/0/+2 film EV with fixed
zero view EV. The lamp is near-neutral; dark 0-EV output, unsupported lookup
samples and negative display-gamut coordinates remain explicit. Portrait sRAW is
still unsupported; no skin acceptance. The negative filtered ramp looks nearer
neutral but missing-bin paper exposure bounds remain large, so no complete print
claim or automatic balancing/default change.

146 Python reference, seven storage and 11 active native tests pass. Eleven PFM
proxies were pruned with hashes retained, keeping total artifacts to 384.00 MiB
(19.68 GiB D: free). Next: general exposure placement/output-gamut policy and
spectral provenance, not repeated ramp tuning. App and user edits untouched.

## 2026-11-26: Offline Scene-To-Film Pipeline Assembled

[Implementation 07](../scene-to-film/implementation-07.md) completes three sequential
tasks: explicit scene/film/readout exposure ledger, independent pinned upstream
input/display gamut policies, and an end-to-end E100 runner with per-stage hashes.
No auto exposure, new film solver, creative curve fit or app change. The strict
path remains a comparator; xy input and OkLch output policies are explicitly
authored technical transforms, not measured chemistry or recovered spectra.

Four actual RAW scenes pass the assembled batch; portrait sRAW is explicitly
unsupported. Night's 4,500 overview lookup failures are remapped into supported
coordinates, with original statuses retained. The lamp remains near-neutral in
inspected views. All four candidate 0-EV overviews and their supported -2/0/+2
bracket samples require zero final channel clamp. At -2 EV, 37 night and 2,273
car samples remain below curve support. Dark 0-EV exposure is not hidden.

163 reference Python, seven storage and 11 active Release native targets pass.
The separate review record lists ten individually inspected comparisons and does
not approve all retained images automatically. Original Numba JIT remains active.
One new 53,504-byte upstream source reuses the shared environment/vendor.

The sequential five-case batch took 284.49 seconds; no timing gate. Fourteen
regenerable PFM files (48.89 MiB) were pruned with sizes/hashes retained. Sixteen
comparison PNGs plus compact reports retain about 26.54 MiB; aggregate artifacts
410.55 MiB, D: 19.65 GiB free. Source RAWs, old evidence and builds untouched.
Next: qualify material exposure/color trajectories using this assembled runner,
not another pipeline rebuild. Calibration, skin and negative spectral support
remain open; app/spatial/grain integration are separate milestones.

## 2026-11-26: Optical Material Exposure/Color Atlas

[Implementation 08](../scene-to-film/implementation-08.md) implements the next
qualification gate without rebuilding the renderer. Evaluated the dossier's
3,977 authored positive-record controls through the processed E100 optical basis:
3,676 supported, 301 below characteristic support, no invented tails. Pre-display
Lab/CIE76 neighbor metrics distinguish material convergence from display mapping.
The c=.75 ring's median neighbor separation relative to zero EV is about .251
at -3 EV and .522 at +3 EV before output mapping, with stronger collapse farther
into either extreme. These are record controls, not measured hue/saturation targets.

Unit equal-record exposure produces Y=.183648 at fixed readout, near the declared
18.4% convention. This argues against a missing universal +2-EV view gain, not
for calibrated camera brightness. Existing photographic E100 renders remain
available now; the atlas does not replace them with synthetic-only acceptance.

Diagnosed 180 positive increments in the inherited processed curves. Original
JIT interpolation matches independent linear expectations to 4.44e-16. A 1/32-EV
neutral sweep has 86 Y-decrease steps above 1e-5; maximum drop from a previous
peak is .003633. The published Status A vector directions remain monotonic, but
their basis/scale cannot be substituted into processed optical amounts. Profile-
generation provenance remains unresolved; no unverified spline cause or physical
film reversal is asserted. Retain useful renders and review a targeted plateau
construction correction before adding chemical coupling or promoting the stock.

Eight new tests; all 171 reference Python, seven storage and 11 active Release
native test targets pass. Numerical passes detect, not approve, the material
quality issue. Reviewed the fixed-scale atlas. Final authoritative evidence is
`test-outputs/material-response-reviewed-20261126`; the first atlas is historical
without the added direction audit. Final run ~5.37 seconds; both guarded at 8 MiB.
No duplicate RAW exports, solver or dependency environment. Aggregate artifacts
413.38 MiB / 1 GiB, D: 19.62 GiB free. App/profile defaults and source photos unchanged.

## 2026-11-26: Bounded E100 Candidate And Actual Portra 800 Renders

[Implementation 09](../scene-to-film/implementation-09.md) implements standard
SciPy decreasing PAVA on each side of E100's fixed logH0 anchor. Original optical
minimum, sensitivity, basis/base and domain are retained; derived curves receive
a distinct versioned identity. Maximum curve change .001554, under the declared
.02 bound. Increasing steps drop from 180 to zero and dense neutral Y reversals
from 86 to zero. Reference amount change zero. Matched actual night original/
candidate differences are visually negligible; encoded delta <=8e-6 in reviewed
overview/recorded native comparisons. Original remains the default comparator.

Pinned Portra 800's own processed profile and per-stock printer reference in the
shared vendor, preserving notices. Added a conditional negative/TH-KG3/Endura path
with fixed CMY [0,65.88803,66.08336] and scalar gain1.1764084. No image/EV balancing
or Portra400-relative stock definition. Missing spectral bounds remain large
(reference unknown-to-known upper ratios about8.75/.235/.832), so photographic
output is explicitly restricted-band, not full-spectrum stock calibration.

Rendered daylight lighthouse, night lamp/signs, Canon car interior and a genuine
full-CFA Nikon studio portrait at -2/0/+2 film EV. The Canon file was initially
misnamed portrait_full; visual review corrected the subject and current CLI calls
it interior_canon. Nikon DAO_5332 provides actual skin coverage; old Canon sRAW
still unsupported. Zero-EV portrait is coherent; +2 becomes bright/soft. An
underexposed chrome/pink cast remains open for stage tracing. No new grain/glow.

183 reference Python, seven storage and 11 active Release CTest targets pass.
Fourteen Portra proxies (48.84MiB) and five E100 proxies (14.75MiB) removed with
hashes/sizes retained. Portra evidence12.89MiB/12PNGs plus reports; total research
~435.02MiB, D:19.60GiB free. Runs guarded at64MiB, controls8MiB; no timing gate,
duplicate builds/environments, user-source deletion or app/default change.
Next: qualify negative readout and trace chrome behavior before stock promotion,
keeping actual useful renders and the tested E100 candidate rather than rebuilding.
