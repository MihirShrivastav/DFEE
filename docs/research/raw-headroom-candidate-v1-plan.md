# RAW Headroom Candidate V1: Review Plan

Date: 2026-11-25. Branch: `scene-analysis-v2`.
Status: **approved; implemented offline, qualification/review recorded separately**.
See the [implemented contract and commands](raw-headroom-reference-v1-contract.md).

## Goal

Test whether deferring normalization preserves useful decoded camera values above
nominal white without damaging ordinary pixels. Keep the approved technical
camera-to-ProPhoto characterization and pinned ACES view unchanged. This is an
offline decoder experiment, not film calibration or an app migration.

The exposure audit identified a portrait data maximum of 17002 against a scale
maximum of 16383. That is the first target, not a promise of visible recovery.
The night RAW's near-ceiling plateau is a different limit; it must not acquire
invented lamp color, brightness or texture.

## Source Review

Checked the installed LibRaw 0.22.1 headers and its version-tagged implementation:

- [Processing order](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/postprocessing/dcraw_process.cpp):
  disabling scale_colors leaves earlier black handling in the pipeline but changes
  the range presented to demosaicing.
- [Scaling](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/postprocessing/postprocessing_utils_dcrdefs.cpp):
  this stage also manages multipliers. Bypassing it is not merely removing a clamp.
- [Black correction](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/preprocessing/subtract_black.cpp):
  integer black subtraction itself clips. The candidate will not restore discarded
  negative noise samples or claim an untouched sensor signal.
- [Memory-image conversion](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/postprocessing/mem_image.cpp):
  output goes through a lookup table and orientation handling. Verify that the
  requested linear lookup is actually identity; do not assume returned integers
  are unmodified codes merely because gamma was requested as one.

## Alternatives And Choice

| Approach | Benefit | Limit / decision |
| --- | --- | --- |
| Increase the clipping/white value ad hoc | Small change | Changes exposure units and may conceal loss. Reject. |
| Disable automatic maximum adjustment only | Stabilizes one convention | Still scales into bounded integer storage before demosaicing. Use as a control, not the solution. |
| Defer normalization until after existing integer demosaicing | Can retain codes above nominal white in float output | Different demosaic numerical range and precision. Chosen offline candidate, subject to tests. |
| New floating-point demosaicer or spectral reconstruction | Broader architectural possibilities | Out of scope; not necessary to answer this experiment. |

Do not assume fewer clipped samples means better photographs. The candidate may
fail because interpolation precision or edge/color behavior deteriorates.

## One Candidate, Two Controls

Reuse the existing decode implementation through an explicitly named research
mode, not a second decoder or a boolean exposed to shipping requests.

1. **Existing control:** unchanged no-auto-bright, unity multipliers, linear camera
   RGB, automatic maximum adjustment 0.75, scaling enabled.
2. **Fixed/scaled control:** identical except automatic maximum adjustment is zero.
   This isolates the normalization convention while retaining pre-demosaic scaling.
3. **Candidate `deferred_normalization_v1`:** automatic maximum adjustment zero,
   scale_colors disabled, existing full-size demosaicing and orientation retained.
   Convert resulting integer codes to float using the verified black-corrected
   nominal white denominator, not the observed frame maximum or a histogram.

All branches keep source white-balance context and the same technical matrix.
Keep explicit scene and view exposure at zero for numerical comparison; use the
same -2/0/+2 view settings for side-by-side inspection. No exposure matching.

Before deriving a denominator, record the nominal maximum before processing,
black metadata, post-black levels and output levels. Reject unresolved residual
black, invalid denominators, unsupported processing or previously applied WB that
would require unqualified inverse scaling. A missing scale-stage callback under
no_auto_scale is expected, not permission to fabricate its measurements.

Where fixed/scaled and candidate denominators differ, stop: attribution is not yet
controlled. Decode/source metadata remain relative software conventions, not an
absolute sensor calibration. The LUT must be checked across all 65536 entries;
an unexpected mapping is a failed gate, not an invitation to fit a correction.

## Reliability Contract

Keep distinct counts/masks for:

- Reaching the actual integer-storage ceiling before float normalization.
- Exceeding the nominal reference white after normalization: permitted data above
  one, **not automatically clipping**.
- Existing RAW near-ceiling evidence and already-lost channels.

The old proxy test `camera >= .999` cannot silently mean storage saturation in
this mode. Use a separately versioned experimental input schema and validate it
explicitly; do not feed it to existing HAL consumers as though semantics match.
Retain source identity, decoder settings/version, levels, LUT verification,
geometry/orientation, channel statistics and technical transform provenance.

## Qualification Gates

### Synthetic And Logic Checks

Use LibRaw's existing in-memory Bayer input API for compact synthetic fixtures;
do not add a decoder, fixture collection or dependency environment. The installed
header exposes open_bayer. Its packing and level behavior must be verified first.

- Black, flat colored patches, neutral/channel ramps and controlled above-nominal
  values must pass through actual processing, not only a Python division helper.
- Separate exposure scaling after decode (linear by construction) from scaling
  synthetic incident codes through demosaicing (to be measured, not presumed).
- For flat interiors without clipping, compare normalized results against known
  codes with tolerances derived from code quantization and float rounding.
  Do not apply that flat-patch bound indiscriminately to edges or shadows.
- Impulses, hard edges and fine color patterns expose zippering, false color,
  flattening or new contours. Report edge/interior errors separately.
- Verify exact zero preservation, finite values, signed technical coordinates,
  above-one retention, matrix/exposure scaling and source-buffer immutability.
- Original control fingerprints/context must remain unchanged. No baseline updates.

### Real Images

Evaluate night, portrait, reflective car and lighthouse sequentially. Produce full
resolution camera statistics/differences and compact 1536px comparisons; inspect
selected 1:1 decoded crops before reduction so 62 green ceiling samples cannot be
mistaken for a large visual improvement or averaged away without acknowledgement.

Compare candidate primarily with fixed/scaled control; compare the existing
control separately. Report mean/percentile/max error, affected pixel counts,
reference-white overruns, real storage ceilings and locations of changes. Native
crop evidence must be bounded; do not dump full-resolution maps by default.

Manually inspect skin, lamps, signs, chrome, sky, foliage and dark edges at fixed
view exposure. Check that retained headroom is located where the data supports
it, not merely a global brightness shift. Treat night plateau failures separately
from avoidable processing loss. Do not whiten a magenta core to make this pass.

## Delivery And Stop Rules

Three reviewable slices: explicit research mode and synthetic tests; controlled
evaluation/reporting; then actual-image findings and accept/revise/hold decision.
Use the active build/shared OCIO install and guarded runner. Session budget at
most 192 MiB, aggregate 1 GiB, free reserve 5 GiB. Keep reports, fixed comparisons
and selected native crops; prune known regenerable proxies with retention records.
No RAW copies, cloned builds or C: bulk outputs.

If headroom is absent, locations do not support the hypothesis, or demosaic damage
outweighs the benefit, record the failure and stop this candidate. Do not expand
into a parameter sweep or compensate with tone curves/halation. Lack of absolute
calibration remains a declared limit; do not repeat uncontrolled fitting exercises.

App behavior, saved edits, defaults, grain, bloom and halation stay unchanged.
Implementation/startup commands are in the separately versioned contract linked
above. This plan preserves the approved experiment and its stop rules.
