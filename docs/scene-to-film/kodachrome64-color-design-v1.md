# Kodachrome 64: First Color-Authoring Design

Date: 2026-11-28. Branch: `scene-analysis-v2`.
Status: **authored design for the next bounded implementation; not coefficients,
an accepted profile or measured film color**.
Companions: [character guide](kodachrome64-color-character-guide.md),
[tone foundation](implementation-24.md), [roadmap](kodachrome64-review-01.md).

Implementation follow-up: [25](implementation-25.md) records the actual native
candidate, independent atlas checks and six-photo/exposure review. The original
authored target windows below are retained, not retrospectively relaxed.

## Goal And Reuse Decision

Translate dense, lucid, differentiated color into separately testable axes.
Use the existing circular hue interpolation, exposure-group controls, monotone
chroma curves and selective lightness. No new solver, LUT fitter, dependency or
change to the immutable scene-input contract. The full native response, not the
raw twelve node coefficients, must meet the targets below.

The design follows an independent K64 appearance contract. It does not copy
Portra's node values, blue rotation, cast or effective gain windows. Existing
metrology, synthetic swatch generation and continuity tests may be reused.
No claim is made that these authored windows can be uniquely derived from Kodak's
density or dye plots.

## Locked First-Pass Conditions

| Owner | First-pass condition |
| --- | --- |
| Candidate identity | Proposed `authored:kodachrome64-character.v1`; preserve `authored:kodachrome64-tone.v1` as the control |
| Camera input | Qualified technical decode, plateau/opposed policy, inverse ColorMatrix/Bradford route; unchanged |
| Input placement | Explicit existing corpus values, identical across arms; never ISO64-derived |
| Creative film EV | Zero nominal; deliberate -1/0/+1 brackets later |
| Tone | Exact accepted K64 tone knots, no copying from another material |
| Readout / viewing | Zero extra grade and EV, sole pinned ACES view |
| Cast | Zero in all three exposure groups initially |
| Global chroma gain | One initially; selective behavior comes from explicit hue/chroma response |
| Compression | Monotone C/L curve; additional rational shoulder strength zero to avoid double-counting |
| Grain / spatial | Off throughout local color qualification |
| Image summaries | Diagnostics, not automatic coefficient retuning |

Zero cast means no authored departure from the current neutral reference, not a
claim that a camera neutral becomes an exact mathematical D65 neutral through
every rounded transform. Compare incremental drift against the tone-only control.

## Coordinates And Full-Operator Targets

Input features come from the placed, exposed input before tone/color. EV means
local Y relative to .18, not the photograph's global exposure percentile. Hue h
is D65 Oklab degrees; r is C/L. Named color families are approximate: confirm the
actual swatches visually and with independent metrology. Display RGB primary
names and engine hue-node indices are not interchangeable.

Test EV -4,-2,0,+2,+4 and all h=0,15,...345. Initial r values are
0,.03,.08,.16,.30,.60. For small-r safeguards use additional r=.01/.02.
Construct swatches at the requested **Y-EV**, not just fixed Oklab L. Retain signed
working coordinates rather than clipping the synthetic colors before evaluation.

At nominal EV=0, proposed output/input C/L gain and output hue-shift windows:

| Feature pointer | Full-operator gain | Hue change | Purpose |
| --- | --- | --- | --- |
| Warm low chroma h=30/45/60/75, r=.03/.08 | .90-1.12 | Within +/-3 degrees where hue is reliable | Warm-color restraint without a semantic skin mask |
| Red h=15/30, r=.16/.30 | 1.08-1.40 | Within +/-5 degrees | Strong red body without orange/magenta conversion |
| Orange h=45/60, r=.16/.30 | 1.02-1.28 | Within +/-4 degrees | Distinct warm material rather than universal suppression |
| Yellow h=90/105, r=.16/.30 | 1.05-1.35 | Within +/-5 degrees | Clear yellow/gold rather than cream or ochre everywhere |
| Green h=120/135/150, r=.16/.30 | 1.00-1.30 | -6 to +3 degrees | Foliage variation with bounded yellow-side organization |
| Cyan h=180/195/210, r=.16/.30 | 1.02-1.35 | Within +/-6 degrees | Preserve independent cool accents |
| Blue h=240/255/270, r=.16/.30 | 1.05-1.40 | -8 to +3 degrees | Dense recognizable blue, not mandatory aqua |
| Violet h=285/300, r=.16/.30 | .95-1.25 | Within +/-5 degrees | Taper blue influence before violet is damaged |
| Magenta/pink h=315/330/345, r=.16/.30 | 1.00-1.30 | Within +/-5 degrees | Richer fabric without red/pink collapse |

These windows specify the **combined local operator**, including selective-L
effects on C/L. They are not direct hue gain settings. A gain increase caused
only by reducing L is not evidence of increased chroma. Therefore record:

- C/L gain, hue delta, and L and C ratios independently at every pointer.
- Neutral-equivalent selective-lightness EV **after chroma mapping and before
  casts**, relative to that same traced sample, so tone is not counted as depth.
- Authored depth goals for reliable r>=.16 samples at EV0: red -0.30 to 0 EV,
  green -0.25 to 0 EV, cyan/blue -0.35 to 0 EV; warm low-chroma controls within
  +/-0.08 EV. Other hues initially within +/-0.15 EV.
- Native intermediate traces plus independently measured material/display values.

Use only enough selective depth to give colored materials body. It is acceptable
for the first candidate to land near zero depth where stronger changes harm skin
or nearby colors. The goal is not to hit the darkest allowed value.

## Compression, Exposure And Continuity Gates

For each fixed input hue and EV:

1. Output chroma should progress monotonically through the sampled r ramp where
   the input color is supported and hue reliable. Compare actual C as well as C/L;
   a selective-L change must not conceal a chroma reversal.
2. At EV0, h=15/135/195/255/315, require the average output-C/L slope over
   r=.30-.60 to be positive and below the slope over .08-.30. This defines
   high-chroma growth compression without forcing the high-chroma color gray.
3. At r=.60, keep full-operator C/L gain below 1.15, while meeting the moderate
   pointer goals above. If these authored goals conflict under the existing broad
   hue kernel, record that conflict before changing either targets or engine.
4. Sweep hue every five degrees at r=.08/.16/.30/.60 and EV -4/-2/0/+2/+4.
   Require continuous hue wrap and positive neighboring output-hue progression
   where hue is reliable. Record the smallest circular separation, not just pass.
5. Sweep exposure in .25 EV steps across [-4,+4]. At r>=.08, limit adjacent
   output hue changes to two degrees unless the color becomes unreliable;
   record that case separately, not as a passing hue result. No hidden gray snap.
6. At EV +/-4, r=.30, require finite C/L gain in .70-1.50. This is an authored
   safety window, not a physical film latitude or compulsory highlight bleaching.
7. Test identical local input embedded in different unrelated frames. The local
   material output must not change with their histogram or scene semantics.

At neutral RGB Y=.001/.18/4, require incremental opponent drift versus tone-only
control below 1e-6 in independent Oklab a/b norm, and record absolute residual
color separately. Exact black must remain exact. Include signed nonpositive-Y
bypass, above-one colors, finite-control rejection and immutable input checks.

All numeric windows are authored first-pass goals, not verified results. Never
loosen a failed window silently, describe a bypass as a successful color sample,
or rebaseline references to accept a first attempt.

## Bounded Implementation And Review Sequence

1. Add a fresh color builder preserving the exact K64 tone; retain the tone-only
   recipe. Provide tone, hue/chroma-only, depth-only and full controls for attribution.
2. Evaluate the own-space atlas and invariants in one guarded compact session.
   Fix operator/coefficient mistakes before rendering a large photographic batch.
3. Render flower, portrait, daylight foliage/sky, reflective chrome and night with
   fixed input placement. Add one supported unseen case; inspect skin/material
   differentiation and final-view compression, not only side-by-side vividness.
4. Review fixed -1/0/+1 early-exposure brackets separately from readout adjustment.
   Report brighten-after-development as a different control, not a push process.
5. Decide accept/revise/hold for the local candidate. Only then choose K64 grain,
   bloom/halation or scoped acutance work; no automatic desktop promotion.

The first implementation should not change the shared interpolation bandwidth,
add semantic masks, narrow the color kernel to rescue one photo, or introduce
another learned/custom solver. A concrete limitation may justify a separately
reviewed engine change, not an undocumented stock-specific exception.

## Open Issues And Delivery Constraints

The reference JPEG is not broad photographic qualification. Diverse skin, green/
blue materials, colored highlights and generation/readout variation remain open.
Explicit film-balance behavior, acutance and preview/export parity are not delivered
by local color authoring. The pink-clothes Canon sRAW and missing-DCP Olympus
cases remain unsupported by this input adapter; do not silently substitute a TIFF.

Storage is already close to the aggregate ceiling. Use the active build/shared
environment and guarded sequential producers; compact metrics, no full-resolution
exports or duplicate atlas dumps. Plan each run against current headroom and prune
validated regenerable proxies before publishing PNGs. Do not raise the 1 GiB cap,
delete user photos or spill to C:. No new artifacts were generated for this design.

Implementation evidence and reuse boundaries come from the [source audit](kodachrome64-review-01.md),
[character guide](kodachrome64-color-character-guide.md), `film_character.cpp`,
`film_character.hpp` and existing atlas/metrology runners. This document adds no
runtime profile loader, endpoint or CLI. Reproduction commands for the unchanged
tone control are in [Implementation 24](implementation-24.md).
