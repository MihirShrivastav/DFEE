# Film Response Space v1: Descriptor Draft

2026-11-26. Proposed observational sidecar, not implemented classification or
material calibration. Companion: [material contract](material-contract-v1-draft.md).
This records the user's requirement: characterize each material in independently
defined feature coordinates, rather than as a subjective difference from anchors.

Implementation update: [implementation 03](implementation-03.md) now evaluates the
3,977-point record atlas and reports neutral samples plus seven fixed slope windows.
This is a subset, not a complete descriptor implementation; perceptual appearance
features remain unavailable without a qualified readout. No classification introduced.

## Three Things To Keep Separate

1. **Identity:** stock/product, generation, process, evidence and content revision.
   This identifies the intended material and the actual definition in use.
2. **Response operator:** maps declared effective exposures into typed material
   values. Curves and any later approved interactions govern its response.
3. **Response descriptor:** samples/metrics/landmarks derived under fixed conditions.
   It helps inspect, compare and eventually search materials; it is not sufficient
   to reconstruct the operator or uniquely identify a physical film.

An authored profile can have reproducible derived descriptors without becoming
measurement-backed. Retain both labels: derived-from-authored is not measured.
Comparisons are downstream queries over descriptors, never inputs to the material.

## Coordinate Protocol, Not Anchor-Relative Axes

Use the [evaluation atlas](film-behavior-evaluation-01.md#effective-record-atlas-no-camera-mapping-required)
as the initial effective-record sampling protocol. Its fixed relative exposures,
ratio directions and amplitudes do not depend on any stock's name or histogram.
The 24 angles are record-ratio directions, not perceptual hue; c is a ratio
amplitude, not measured saturation. Preserve those labels in reports and figures.

Every pointer identifies protocol revision, coordinate basis, exposure value/index,
direction/amplitude or neutral case, and support status. It must not mean "the
point where this resembles Portra". Store actual values/units, not just a nickname
such as punchy, cinematic or pastel.

Two descriptor spaces are necessary:

| Space | Coordinate / response meaning | Comparison constraint |
| --- | --- | --- |
| Material response | h/e relative to explicitly declared H_ref; density by record and measurement convention | Same protocol does not make different record bases or reference calibrations physically equivalent. Compare only compatible quantities. |
| Color appearance | Qualified scene/color controls through named mapper, material and readout/view; declared perceptual coordinates | Mapper, illumination, readout, white/adaptation and gamut treatment must be compatible. Not an intrinsic stock-only descriptor. |

Film-relative coordinates permit controlled within-definition characterization,
not a claim of equal photons or ISO sensitivity across products. Do not erase
sensitivity differences by normalizing each material to the image median. Future
absolute-exposure comparisons need separately supported calibration and units.

## Zones And Pointers

Initial zones are **authored diagnostic windows**, not physical emulsion layers or
hard rendering masks. Their EV edges are fixed by protocol:

```text
[-10,-6), [-6,-3), [-3,-1), [-1,+1), [+1,+3), [+3,+6), [+6,+10]
```

The final window includes +10; no overlap/double counting at boundaries. They
cover the existing atlas's sampled range, not a promised film latitude. Exact zero
exposure, lower/upper unsupported tails and nonpositive scene-domain cases are
separate categories. Do not fold them into the first/last valid window.

Retain the sampled response and support fraction within each window. Summary
metrics include min/max/mean over valid sampled values and the explicit sample
count; these are protocol-weighted, not weighted by the current photograph. An
empty window is unavailable. Partial windows remain partial, not fully supported.

Per-record curve landmarks are different from fixed windows. Measured knots,
supported endpoints, reference exposure and qualified extrema can be pointers.
Toe/shoulder onset needs a separately declared detector/criterion; until reviewed,
it is unknown rather than a guessed fixed EV. A record may have several slope
changes or no observed asymptote. Never force all records into one shared S-curve
or infer D-max from the last available point.

## Feature Families

| Family | Concrete descriptor | Conditions / evidence required |
| --- | --- | --- |
| Exposure reference and support | H_ref units/rule; sampled/support intervals; absolute versus relative calibration | Required for interpretation; unknown absolute calibration remains explicit |
| Neutral density locus | Per-record density samples versus e, source knots/support and monotonic direction | Meaningful for typed effective records; not equal-channel neutrality |
| Response sensitivity | Local dD/de in density units per EV, sign and variation by window | Analytic/interpolated derivative method declared; do not mix with gamma per log10 exposure |
| Record imbalance | Differences between each record's change from its own reference density, versus e | Describes effective-record drift, not automatically a perceptual color cast |
| Off-neutral response | Material samples/finite differences for fixed ratio directions/amplitudes | Basis/normalization-qualified; not automatically colorimetric hue shifts |
| Cross-record influence | Off-diagonal derivatives under fixed controls | Exactly zero for an independent control by construction; not evidence that real chemistry has no coupling |
| Apparent neutral drift | Readout neutral-trajectory lightness/chroma and opponent components versus e | Qualified readout/white required; unavailable from density alone |
| Hue displacement | Continuous colored trajectories and signed wrapped hue difference from a declared reference | Qualified color coordinates and hue-validity rule; no hue statistic near neutral/black |
| Color separation/compression | Pairwise distances and finite-difference gains, material and appearance reported separately | Absolute distance plus ratio; tiny denominators unavailable; no universal desired compression |
| Tone/readout response | Output lightness versus e, slope and clipping/gamut changes | Readout/view-dependent; do not label it intrinsic negative contrast |
| Transport / texture | Future physical spread/return and grain-response descriptors | Separate module/version and evidence; not inferred from color metrics or ISO name |

For gamma conversion, `dD/de = log10(2) * dD/dlog10(H)` under the declared reference
axis. Units are part of the value. A descriptor cannot call both quantities gamma
without distinguishing them. A flat endpoint/tail is not proof of a measured
capacity or onset.

## Availability, Evidence And Similarity

Every feature carries scope/conditions, method/version, unit, evidence lineage,
source-domain interval and availability: available, partial, unknown or inapplicable.
Store uncertainty only when supported; unknown error is not zero error. An output
from an authored diagnostic must keep that lineage even if numerically precise.

Examples of legitimate unavailable features:

- An effective-density-only control has no qualified perceptual hue trajectory.
- An independent control has no modeled adjacency or grain; do not infer them.
- A B&W material has no color-record hue/crossover features; mark inapplicable,
  not a measured zero color cast. A toned readout is a separate appearance case.
- A truncated source curve has no measured D-max or full latitude descriptor.
- Unknown product generation has no generation-specific anti-halation tag.

Do not fill missing features by copying a nearest stock or use zero imputation to
compute similarity. No aggregate similarity score, clusters or unique stock tags
are introduced in v1. Later search/comparison must declare compatible dimensions,
weights and missingness; normalized feature distance is not physical equivalence.

A future authored target at an atlas coordinate is a separate creative-design
artifact, not an observed descriptor. Turning such targets into a response model
would require a reviewed fitting method, constraints and held-out tests. This
draft does not introduce a new inverse solver via the descriptor sidecar.

## Example Pointers Without Invented Film Numbers

| Pointer | What it answers | What it does not answer |
| --- | --- | --- |
| neutral, e=0, material record 0 | Density at this material's declared reference | Whether it is more cinematic than another stock |
| neutral, window [+3,+6), dD/de | Supported local response sensitivity in this window | Whether all highlights must desaturate |
| ratio direction 120 deg, c=0.5, e=+2 | Developed response for a reproducible synthetic exposure vector | Behavior of a real green object without mapping/illumination evidence |
| named color-control pair, fixed readout, e=-2 | Readout-conditioned separation at lower exposure | Unique chemistry, original spectrum or absolute film speed |

No numerical values are supplied for CineStill, VISION3, Portra or E100 here.
Unavailable data cannot be replaced by plausible descriptors to make every film
look fully characterized. Anchors may be added/removed without redefining axes.

## Validation And Cost

- Freeze protocol coordinates before examining stock outcomes. Descriptor values
  are stable under anchor removal, profile renaming, corpus changes and different
  unrelated image content. A material evaluates identically with descriptors off.
- Check known authored linear/curved increasing and decreasing fixtures, density
  derivative units, partial windows, boundary ownership and empty support.
- Check near-neutral hue missingness, hue wrapping, incompatible bases/units,
  unknown references, changed readout revisions and disabled extensions.
- Verify a readout change invalidates appearance descriptors only. Changing the
  curve/process/mapping reference invalidates the appropriate dependent records;
  changing only review prose must not change numeric response.
- Cache compact stock/protocol reports, not per-image descriptor tensors. The
  existing 3,977-control atlas is a bounded offline workload; no image histogram
  must be recomputed to evaluate a fixed material. Reuse the guarded storage budget.

Next gate: review this descriptor/material split, then select the independent
evaluator/interpolation and report implementation scope. No descriptor generator,
new native API, profile tags, rendering changes or numerical qualification is
delivered by this documentation draft.
