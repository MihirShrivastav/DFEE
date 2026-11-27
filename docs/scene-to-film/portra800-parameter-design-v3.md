# Portra 800: Parameter Design V3

Date: 2026-11-27. Branch: `scene-analysis-v2`.
Status: **proposed parameter design for review; no renderer or stock changed**.

Implementation follow-up: [v3 results](portra800-profile-v3.md). The historical
proposal and parameter pack below remain unchanged; the follow-up records actual
execution and the narrow violet target miss, not retrospective design acceptance.

Companions: [character guide](portra800-color-character-guide.md),
[v2 implementation/results](portra800-profile-v2.md),
[complete proposed parameter pack](portra800-parameters-v3.proposed.json).

## Goal And Evidence

Translate the guide into explicit, bounded controls and response targets. A
description such as rich blues or creamy skin is not a sufficient parameter
contract. Define what should change, where it applies, what must remain stable,
and how we will reject an attractive but misleading result.

The design targets a scan-like Portra 800 interpretation under declared technical
WB, normal C-41 assumptions and the existing fixed ACES view. All coefficients
are authored. Kodak's description supports balanced color and natural skin, not
these hue rotations or chroma curves. The cyan-blue direction is our stated
creative preference, not a measured manufacturer property.

Research rechecked for this design:

- [Kodak E-4040](https://www.kodakprofessional.com/sites/default/files/2025-07/e4040.pdf):
  product/process constraints and representative sensitometry, not a per-hue
  numerical map or a universal scan appearance.
- [darktable color equalizer](https://docs.darktable.org/usermanual/5.8/en/module-reference/processing-modules/color-equalizer/):
  established separate hue/saturation/brightness controls. Reuse our existing
  circular interpolation and response curves; no external code, custom solver,
  automatic fit or new dependency is proposed.

## Audit: Where V2 Does Not Yet Match The Guide

Derived directly from retained `portra800-color-v2-20261127/color-atlas.json`.
These are full-operator measurements in independent D65 Oklab, after material
tone/color/cast and before readout/view. Y-EV is zero. Gain is output/input C/L;
hue delta uses the shortest signed circular difference.

| Pointer | V2 C/L gain | V2 hue delta | Meaning |
| --- | ---: | ---: | --- |
| h=45, r=.10 | .994 | +.03 deg | Warm low-chroma restraint works at this pointer |
| h=45, r=.25 | 1.056 | -.24 deg | Stronger warm orange gets little extra presence |
| h=135, r=.10 | 1.485 | -6.39 deg | Green amplification is already substantial |
| h=225, r=.10 | 1.759 | -22.13 deg | Strong cyanward blue, worth retaining within bounds |
| h=285, r=.25 | 1.536 | -12.87 deg | Blue warp reaches too far into violet for the guide's goal |
| h=315, r=.10 | 1.548 | -4.68 deg | Purple/pink amplification deserves a tighter guard |
| h=240, r=.25, EV=-4 | 1.499 | -18.50 deg | Dark exposure still receives a large color gain |
| h=240, r=.25, EV=+4 | 1.371 | -17.59 deg | Bright response is restrained relative to nominal, not whitened |

These are design tensions, not proof that a particular real photograph is wrong.
The gap is concrete: v2 uses the same broad hue gains at all chroma levels, then a
shared per-exposure chroma curve. Protecting warm weak color can also restrain
orange materials. Likewise, adjacent blue/violet nodes share broad kernel support.
Node names alone do not predict the effective pixel response.

## Fixed Ownership And Locked Parameters

Keep these fixed in the first v3 comparison so color changes remain attributable:

| Component | Decision | Reason |
| --- | --- | --- |
| Technical decode/WB/highlight policy | Unchanged | Palette work must not conceal input failures |
| Input placement | Explicit outside the stock, same corpus values | No image histogram or camera-name compensation |
| Creative film EV | Zero nominal; deliberate compensated brackets | Exposure response is not development pushing |
| Readout/view | Zero nominal output EV; identity extra grade; pinned ACES | No inverse-view correction or display-transform swap |
| Global zone chroma gain | 1/1/1 | Avoid an additional broad saturation multiplier |
| Material tone curve | Retain v2 exactly | No new brightness claim during palette refinement |
| Selective lightness | Retain v2 exactly | Keep existing color-depth component as a control |
| Neutral casts | Retain small v2 values | Do not compensate hue/chroma problems with a global cast |
| Rational shoulder | Strength zero | The shaped chroma curve already provides compression |
| Spatial effects/grain | Excluded from this local comparison | No glow, blur or grain to disguise color errors |

This does not declare those locked settings perfect. It prevents an uninterpretable
simultaneous retune. Revisit tone or depth only after the first palette comparison
shows a specific unresolved failure across images.

## Effective Response Targets

Use input hue h, input relative chroma r=C/L and input Y-EV after explicit placement
and creative film EV. Evaluate the full native operator, not raw node values.
All numeric ranges below are **proposed authored acceptance windows**, not measured
film behavior or verified v3 results.

At nominal Y-EV=0:

| Feature pointer | Desired full-operator result |
| --- | --- |
| Warm core h=45/60, r=.10 | C/L gain .90-1.12; hue delta within +/-3 deg |
| Warm material h=45, r=.25 | C/L gain 1.08-1.30; hue delta within +/-4 deg |
| Red h=15/30, r=.25 | C/L gain 1.10-1.40; hue delta within +/-5 deg |
| Yellow h=90/105, r=.10/.25 | C/L gain 1.15-1.50; modest yellowward movement, not orange/brown collapse |
| Green h=135/150, r=.10/.25 | C/L gain 1.15-1.50; hue delta -9 to +2 deg |
| Cyan h=195/210, r=.10/.25 | C/L gain 1.25-1.80; hue delta -20 to +3 deg |
| Blue h=225/240, r=.10/.25 | C/L gain 1.30-1.90; hue delta -25 to -14 deg |
| Blue-violet h=255, r=.10/.25 | C/L gain 1.20-1.85; hue delta -22 to -10 deg |
| Violet h=285, r=.10/.25 | C/L gain .95-1.45; hue delta within +/-7 deg |
| Purple/pink h=315/345, r=.10/.25 | C/L gain 1.00-1.45; hue delta within +/-6 deg |
| Extreme blue h=240, r=1 | C/L gain below 1 while moderate blue still expands |
| Neutral RGB at Y=.001/.18/4 | Output C/L below .003; no arbitrary whitening |
| Exact black | Exact black |

These pointers do not cover all skin colors or identify objects. Orange clothing
and skin with identical local coordinates receive identical treatment. If those
goals conflict, record that limitation rather than invent a semantic exception.
The hue labels are approximate names for Oklab coordinates, not RGB primary bins.

### Exposure And Continuity Guards

- Check the nominal targets at fixed Y, then inspect EV -4,-2,+2,+4. Do not assume
  fixed L and fixed luminance EV are interchangeable experimental protocols.
- At EV +/-4 and r=.25, require finite continuous response, retained color
  separation and no growth beyond gain 1.8. Bright response should be restrained,
  not universally neutralized. Do not impose this ratio on near-neutrals.
- Limit hue changes between adjacent one-stop samples to 5 degrees when the
  samples retain C/L>=.05. Use circular differences, never raw 359-to-0 subtraction.
- Require positive progression through the 5-degree hue sweep for r=.10/.25/.60
  at all tested EVs. Retain nonzero neighboring-color separation; do not claim
  global invertibility from this sampled test.
- Require monotone chroma response over each fixed hue/EV slice where hue is
  reliable. Keep tiny-near-neutral/cast behavior as its own case; do not divide by
  zero or reject a small intentional neutral cast as infinite saturation gain.
- Measure scene output and final display separately. Their relative chroma need
  not be identical. A pleasing display result does not excuse a broken local map.

If the proposed values miss a window, inspect curve/kernel interaction first.
Do not loosen the gate just to bless the first coefficients, nor claim the guide
requires a scientifically exact threshold. Review conflicting authored targets.

## Proposed Coefficient Set

The JSON contains complete expanded controls in shadow/mid/highlight order, with
the same field meanings as the current native profile. It is documentation data,
**not a new loader, engine contract or app preset**. Nothing consumes it at runtime.

### Circular Hue Controls

Mid-group values at 0,30,...330 degrees:

| h | Chroma gain | Hue shift deg | Selective L EV |
| ---: | ---: | ---: | ---: |
| 0 | 1.35 | 0 | -.12 |
| 30 | .60 | 0 | 0 |
| 60 | .65 | 0 | 0 |
| 90 | 1.25 | -2 | -.10 |
| 120 | 1.10 | -5 | -.18 |
| 150 | 1.05 | -8 | -.22 |
| 180 | 1.10 | -6 | -.15 |
| 210 | 1.35 | -24 | -.30 |
| 240 | 1.45 | -30 | -.42 |
| 270 | 1.12 | -14 | -.28 |
| 300 | .90 | +10 | -.16 |
| 330 | 1.10 | +4 | -.12 |

Hue-shift multipliers remain .8/1/.75 across groups; selective-L multipliers remain
.75/1/.5. Hue chroma gains remain shared. Existing reliability weighting and
normalized periodic interpolation are unchanged. A +10 node at h=300 does not
promise that purple pixels rotate +10 degrees: it counterbalances neighboring
negative blue nodes. The effective purple/violet result must be tested.

Proposed changes are limited to tapering blue/violet hue spillover and moderating
green/purple/pink gains. Blue/cyan gain nodes remain strong, not discarded to make
other colors easier. Fixed kernel bandwidth is a constraint; no new custom fit
or narrower kernel is approved in this design.

### Chroma Curves

Each curve maps gain-adjusted C/L, not the original pixel's raw C/L:

| Input | Shadow output | Mid output | Highlight output |
| ---: | ---: | ---: | ---: |
| 0 | 0 | 0 | 0 |
| .03 | .03 | .03 | .03 |
| .08 | .088 | .095 | .085 |
| .16 | .18 | .220 | .18 |
| .30 | .33 | .380 | .31 |
| .60 | .50 | .560 | .47 |
| 1 | .70 | .780 | .68 |
| 2 | 1.20 | 1.320 | 1.20 |

Only the mid curve's .16/.30 output knots change from v2. The intent is more room
for stronger warm color while keeping the .03/.08 supports stable for low chroma.
PCHIP has adjacent support, so this is not a guarantee that skin will be unchanged.
Audit the effective warm samples and actual portrait after the change.

### Tone, Depth And Neutral Axis

Retained tone knots:
`(-12,-12),(-8,-7.75),(-4,-3.65),(0,.10),(2,1.96),(4,3.76),(8,7.76),(12,12)`.
These remain scene Y-EV coordinates, not display-gamma values or measured negative
densities. Exact black bypass and unit-slope tails remain required.

Retained casts (a/L,b/L): shadow `(-.0006,-.001)`, mid `(.0004,.0015)`, highlight
`(.0002,.0018)`. Selective lightness still changes L at held a,b. Neither control
is a substitute for real illuminant modeling or capture-highlight reliability.

## Fine-Tuning Sequence For Review

1. Instantiate the proposed v3 with the existing native types; keep v2 available.
   Validate the JSON-to-native transcription against the full serialized values.
   No new parser, native dependency or solver is needed for one authored candidate.
2. Run native tone, chroma, circular hue, neutral, signed/HDR, exact-black, locality
   and trace/image checks plus the effective response windows above. Add pink/
   purple and strong-orange controls, not only blue/skin points.
3. One sequential five-RAW batch: identity, v2, v3 hue-only change, v3 chroma-only
   change and full v3. Hold baseline, input placements, tone, casts and ACES fixed.
   Review sky/sea, petals, skin, hair/lips, foliage, chrome and lamps.
4. Check compensated +/-1 film exposure with the same candidate after the first
   palette review; retain source/context provenance. This is not push processing.
5. Retain or revise once based on both response gates and photographs. Document
   tradeoffs if warm-material richness costs skin fidelity or violet taper costs
   too much cyan-blue character. Do not tune the five scenes independently.

Use the active build and existing guarded producer infrastructure; start with a
128 MiB artifact budget, sequential cases and no full-resolution dumps. Retain
compact metrics/comparisons and prune regenerable PFM proxies. Existing aggregate
1 GiB/free-space policies still apply. No new renders or bulk evidence were
generated for this design; it reuses retained v2 measurements.

The implementation batch is the next review gate, not already completed tuning.
Shipping defaults, saved edits, sRAW support, clipped-highlight treatment, grain,
bloom and halation remain untouched. Broader skin/lighting/pink-fabric coverage
is still needed before calling this a general validated stock reproduction.

## Design Validation Record

The proposal JSON was parsed and checked for three zones, twelve entries per hue
control, native hue/gain/lightness limits, increasing chroma/tone knot coordinates,
curve origin/count and tone displacement bounds. Its status explicitly says
unvalidated and its runtime consumer is null. Local documentation links were
checked. These structural checks are not native PCHIP/full-operator execution or
photographic qualification. No engine code, test baseline or rendering default
changed in this design slice.
