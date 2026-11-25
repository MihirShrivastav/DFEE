# REL-01: General RAW Highlight Reliability And Handling

Date: 2026-11-25. Branch: `scene-analysis-v2`.
Status: **design for review; implementation not started**.

User directive: research online first for this and analogous engineering problems.
Use established highlight-handling methods rather than invent a custom solver.
The online findings and integration caveats are recorded in
[the primary-source research note](highlight-handling-online-research-20261125.md).

## Objective And Boundaries

Develop a general input-reliability process, not a purple-lamp correction. The
lamp diagnosis is closed and remains one regression case. It does not establish
a universally appropriate highlight appearance or camera calibration.

Keep separate: original RAW evidence, decoder processing limits, estimated missing
samples, film-effective exposure and display appearance. No filenames, object
labels, purple detection or hand-picked photograph thresholds enter the model.
Camera-specific metadata/profile handling is legitimate; photograph-specific
exceptions are not. No whole-frame WB change to repair local clipped highlights.

This design does not promote the held headroom candidate, reopen spectral work,
change stock defaults or add a shipping dependency. Camera-to-film implementation
remains paused. Missing brightness, spectrum and detail remain unknown.

## Current System: Reuse And Gaps

- Reuse `dcp::decode_raw`, its read-only normalization observation, the selected
  technical camera characterization and the pinned ACES viewing reference.
- Current `RawInput` exposes decoded RGB, neutral, profile and factual decode
  context, but no qualified per-pixel source-reliability/dependency contract.
- Existing `decode_bayer_reference` exercises actual LibRaw using authored RGGB
  codes. Existing headroom tests already cover black, known patches, scaling,
  edges and overshoot: extend those capabilities rather than build another decoder.
- The lamp trace verifies geometry and local codes for unrotated integer X-Trans
  only. It uses named photo regions and must remain a diagnostic consumer, not the
  implementation of a general classifier. Other orientations/layouts need their
  own proven mappings; unsupported paths report unknown, not reliable.
- Scalar pre-interpolation maxima cannot identify affected pixels or prove that
  a decoded channel is reliable. Values above one are not inherently clipped.

Two risks change the implementation order:

1. LibRaw adjusts its scaling maximum before demosaicing. Modifying RAW values can
   alter global normalization, unintentionally changing otherwise untouched areas.
   A reconstruction comparison must hold original normalization/WB/profile fixed
   and explicitly verify that contract. No silent switch to the held RAW mode.
2. X-Trans interpolation chooses among neighborhood estimates using homogeneity.
   A copied binary mask, nearest-neighbor resize or arbitrary fixed-radius dilation
   does not prove source dependencies. We must either qualify a conservative support
   bound including selection/border behavior or mark decoded support unknown.

Also distinguish preservation domains: leaving a reliable camera channel unchanged
does not mean every working-space channel stays unchanged when another camera
channel is estimated; the color matrix mixes channels. A pre-demosaic correction
can affect nearby decoded pixels even if their own CFA site was not changed.

## Approaches And Decision

| Approach | Useful Role | Constraint / Decision |
| --- | --- | --- |
| Existing camera-white cap | Diagnostic negative control | Reject as general correction: known-unclipped colored samples can exceed camera_white. |
| Channel-relation estimation | First partial-clipping candidate | Requires trustworthy surviving channels, consistent local support and an explicit refusal path. |
| Region/gradient propagation | Possible later fully clipped-area experiment | Can borrow unrelated colors or invent plausible structure; not the first implementation. |
| Heavy multiscale reconstruction | Later comparison if simpler evidence supports it | Cost and layout assumptions must be qualified; do not directly transplant a Bayer-only implementation to X-Trans. |
| Highlight rendering fallback | Separate eventual appearance policy | Cannot manufacture measured scene exposure; not a RAW reliability classifier. |

Recommended order: evidence qualification, known-truth evaluation, then evaluate
established highlight-handling implementations and select one compatible method.
Do not invent a custom estimator or tune a full-core whitening/glow policy in
parallel. Fully clipped fallback requires a separate design review.

## REL-01A: Observation-Only Evidence Contract

Proposed report schema: `dfee.raw-highlight-reliability.v1` (not yet implemented).
The first implementation has no corrected-image output and no app API changes.

Record source/profile fingerprints, decoder/version/settings, RAW representation,
channel descriptor, original CFA phase, actual crop/orientation mapping, black
correction, declared white/linear_max, applied scale denominators and actual stage
extrema. Preserve original measurements separately from derived interpretations.

Keep independent, combinable reason flags with provenance:

- Reached a declared per-channel code limit; identify which metadata declared it.
- Observed an upper-tail plateau; a histogram fact, not physical saturation proof.
- Reached an actual processing/storage ceiling at a named stage.
- Exceeded nominal reference white without reaching an observed storage ceiling.
- Interpolation overshoot demonstrated by known truth or a sufficient stage bound;
  otherwise record its origin as unknown, not automatically overshoot or headroom.
- Missing threshold, unavailable CFA provenance or unqualified geometry/support.

Do not turn "no warning observed" into "physically reliable" or assign invented
confidence percentages. Use explicit evidence/support states. A calibrated physical
sensor limit is a separate field and can remain unavailable.

Classify representation from actual decoder metadata, not filename extension:
Bayer (including separate green sites), X-Trans, already processed sRAW/nonmosaic,
and unsupported input. Do not fabricate CFA evidence for sRAW or developed TIFF.
Existing TIFF/JPEG behavior must remain untouched. DNG coverage is a declared gap
until an appropriate fixture is identified; the current RAW inventory has no DNG.

Output compact counters and selected evidence crops, not full-frame float maps.
The observer must leave full decoded samples, normalization and transforms exact.
Failure or unsupported metadata must be visible in the report, not silently skipped.

## REL-01B: Known Truth And Corpus Qualification

Build the truth tests before accepting a repair heuristic:

- Neutral and saturated colored exposure ramps with no clipping, each single
  clipped channel, each two-channel combination and all-channel clipping.
- Different channel ceilings, global/per-channel/spatial black conventions,
  unequal WB gains and more than one camera characterization.
- Valid bright red, blue and magenta that exceed camera_white but not known code
  limits; these are explicit false-positive controls.
- Smooth gradients, sharp different-color boundaries, thin lines, isolated and
  extended sources, uniform fields, noise, crop offsets, phase and orientation.
- Vary scene color independently of clipping. The same damage must not receive a
  different classification merely because its eventual display hue is purple.
- Separate analytical camera-RGB truth tests from actual decoder tests. RGGB
  fixtures cannot qualify X-Trans. Design an in-memory X-Trans fixture path through
  the actual decoder before claiming layout-general support; never rewrite a RAW.

Use the four established RAWs as development regressions: night X-Pro1, portrait
sRAW, reflective car and daylight lighthouse. Freeze additional validation cases
and parameters before candidate evaluation. An inventory check found 22 RAW files
under `E:/new_raws` across seven extensions; extensions do not verify sensor layout
or scene diversity. Reserve cases only after metadata and scene-coverage review.

Coverage targets: skin, foliage, sky/clouds, chrome/speculars, ordinary highlights,
colored illumination and dark surroundings, across qualified representations.
Do not claim an unseen holdout from historical project files without checking
their usage. Prefer a prospective frozen evaluation split; disclose prior use.
Missing camera/scene coverage is an open gate, not a reason to tune on the lamp.
Existing Lightroom TIFFs are appearance comparisons, never unclipped scene truth.

## REL-01C: Evaluate Established Methods, After A/B Review

Evaluate existing library capabilities and maintained RAW-processor methods
identified by the online research. Check input domain, white-balance order, CFA
layout, license and CPU/memory requirements before choosing a reusable implementation
or faithful adaptation. Do not assume changing LibRaw's highlight flag is sufficient.
No custom channel-relation estimator or new reconstruction solver is authorized.

Test compatible established methods against authored truth and an uncorrected
control. Select one using frozen criteria and the multi-camera corpus, not the
lamp's appearance. If the existing options fail, document the specific gap and
request review before proposing any custom work; do not silently start a solver.

Reject inconsistent support, crossing-color neighborhoods, near-zero/noisy donor
channels and fully unsupported cores. Report every refusal. Require explicit
finite/nonnegative bounds and consistency with qualified clipping constraints.
All thresholds must have a stated numerical/noise purpose, be logged and remain
fixed during validation. They are not measured chemistry or scene radiometry.

Only after the synthetic review, qualify a separate native experimental path with
control normalization frozen and layout-specific interpolation influence audited.
Preserve measured CFA samples outside repair targets exactly. Require decoded
output to be bit-exact outside a qualified affected-support region, and bit-exact
everywhere for a no-op. Unknown support blocks that claim and app promotion.
If confidence/support is absent, retain uncertainty rather than force completion.

## Acceptance And Stop Gates

- A: observation-only replay exactness, malformed/unsupported input handling and
  correct geometry/level semantics. No renderer promotion based on a clean mask.
- B: known-truth classification, distinct false-positive/false-negative counts,
  declared support boundaries and documented corpus gaps. Numerical tolerances
  must follow quantization/noise bounds, not be loosened after inspecting failures.
- C: candidate error against known missing samples, reliable-sample preservation,
  no-op exactness, boundary continuity, normalization stability and scale behavior.
  Do not claim nonlinear viewing or demosaicing commutes with reduction.
- Real-image review: fixed view EV -2/0/+2, native-scale crops and equally scaled
  overviews. Inspect every case for hue bleaching, colored leakage, flat fills,
  dark rims, detached outlines and altered unrelated colors. No exposure matching
  or reference rebaselining to conceal failure.
- Evaluate each scene/layout independently; a better lamp cannot compensate for
  damaged skin, signage or sky. Label unqualified representations explicitly.
- If support, normalization or real-image behavior fails, record the failure and
  stop that candidate. No compensating desaturation/glow or unbounded parameter sweep.

Re-run existing native, baseline, exposure, storage, halation and relevant new
tests after code changes. Report numerical and visual decisions separately.

## Execution, Storage And Delivery

Reuse the active native build and shared research dependencies. No additional
decoder, copied source collection, cloned build tree or new environment.
Run cases sequentially. Observation/truth sessions default to 64 MiB artifacts,
within the existing 1 GiB aggregate budget and 5 GiB free-space reserve; any later
large-evidence need requires a deliberate reviewed budget, not C: spillover.
Keep compact reports and selected comparisons; prune regenerable owned buffers.
Storage limits are not arbitrary runtime limits. Do not repeat already accepted
lamp/headroom collections merely to populate a new directory.

Current runnable tools remain documented in
[the diagnosis contract](clipped-highlight-diagnosis-v1.md). No new REL command
exists yet. Each implemented slice must add its actual startup command and schema
contract, tests, findings, retention and a descriptive commit on `scene-analysis-v2`.

Review requested: approve REL-01A/B as the first implementation slice. REL-01C
and any fully clipped rendering policy remain gated by their findings. No app,
saved edit, stock, installer, grain, bloom or halation behavior changes in A/B.

## External Technical Checks

- [LibRaw 0.22.1 processing order](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/postprocessing/dcraw_process.cpp): black handling, maximum adjustment, scaling and interpolation order.
- [LibRaw X-Trans implementation](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/demosaic/xtrans_demosaic.cpp): directional reconstruction, homogeneity selection and border behavior. A conservative support-bound requirement is our inference from this code, not an existing exposed mask API.
- [LibRaw data structures](https://www.libraw.org/docs/API-datastruct-eng.html): metadata and processing-parameter domains; verify implementation against our pinned version.
- [darktable 5.6 highlight methods](https://docs.darktable.org/usermanual/5.6/en/module-reference/processing-modules/highlight-reconstruction/): evidence-based neighboring/channel estimates, possible unrelated-color borrowing and Bayer-only guided Laplacians. These motivate comparisons, not a claim that their methods are already integrated or qualified here.
