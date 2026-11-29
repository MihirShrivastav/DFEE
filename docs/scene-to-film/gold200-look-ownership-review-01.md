# Gold 200: Look Ownership Review

Date: 2026-11-30. Branch: `scene-analysis-v2`.
Status: source audit and proposed roadmap for user review. No rendering changes.
Supersedes the next-step recommendation in the v8-v10 review, not its evidence.

## Objective

Render scene information through a cohesive stock appearance, rather than protect
the identity-view appearance and add a slight variation. Reproduce visible film
effects; do not require a chemical simulation or introduce a custom solver.
The technical input remains immutable. The rendered appearance need not resemble
the no-film view. Numerical safety is necessary, not photographic acceptance.

The user's FilmLab flower image has denser warm petals and cooler/deeper foliage
than experimental v10. The independent reviewer also preferred its print-like
separation, while warning about cyan-green shadows and blocked blacks. V10 was
rendered at +2 EV; FilmLab exposure, print and user controls are unknown. This is
an appearance observation, not a matched causal comparison or film calibration.

## What The Code Actually Does

### Existing FilmLab

The desktop requests `filmic_v4` in `desktop/src/EngineController.cpp`.
`cpp_engine/src/session.cpp` assembles the following relevant stages:

```text
input/pre-film controls -> normalization -> RAW baseline development, if RAW
 -> stock tone -> dye contamination -> color response/coupling
 -> subtractive density -> hue-family gain -> color compression
 -> acutance -> halation/bloom -> grain -> optional print finish
 -> post-film controls/output
```

This is more than a warm preset, and already contains scene-analysis-v2 options.
Do not describe the shipping implementation as lacking all analysis or curves.
The supplied image's exact active settings have not been recovered.

- `raw_development.cpp` supplies a 1.28-power luminance expansion, smooth shoulder
  and maximum-channel scale restriction. Its comment records Lightroom reference
  matching. This contributes contrast before the stock, but is not neutral scene
  transport and must not be copied into the new technical decoder.
- `solver.cpp` wires `characteristic_curve` into `renderer.cpp`: a stock-authored
  log-exposure-to-perceptual-tone curve, then RGB scaling. Gold supplies gamma
  1.22, latitude 9.5, separate toe/shoulder onset and hardness. These are authored
  appearance parameters, not measured negative density. In this branch, legacy
  channel-toe/shoulder multipliers are not evidence of independent layer curves.
- `apply_subtractive_density` darkens Oklab L according to existing chroma, with
  deep-shadow protection, retaining C and hue. Colorfulness can become denser
  rather than simply brighter. It is a perceptual appearance operation, not dye
  absorption physics.
- The color pipeline combines zone biases, family-specific chroma treatment,
  highlight/shadow behavior and hue convergence. Separate compression adds a
  chroma shoulder and bounded neighbor hue lean. This produces a stronger joint
  palette than a hue offset alone, but also risks accumulated compression.
- There are gamut-reentry clamps in color coupling. Legacy working-space,
  display-range constants and clipping are not valid drop-in signed/HDR behavior.

### Experimental Gold V10

`tools/render_raw.py`, `film_character.cpp` and `research_gold200.hpp` implement:

```text
technical signed/HDR ProPhoto/D50 -> explicit early exposure
 -> optional scene spatial transport -> refreshed bound analysis
 -> local tone -> chroma mapping/hue -> hue-weighted lightness -> cast
 -> readout exposure -> pinned ACES view -> optional readout grain
```

There is no Adobe-like baseline development in this path. Nor is there an
explicit blend back to the original image. The problem is not a hidden RAW-look
preservation slider, and the curve is not absent.

Confirmed structural differences and authoring risks:

1. **Tone is shared ownership.** The stock's monotonic EV remap feeds ACES tone
   mapping and chroma processing. It is not a complete output-tone curve by
   itself. Final contrast/rolloff must be designed and reviewed through that
   fixed view. ACES is not proven to be the cause of this photo's shortcomings.
2. **Inherited shadow lift is explicit.** V10 inherits v5's tone knots, including
   -8 -> -6.8 EV and -5 -> -3.95 EV, plus 0 -> +0.65 EV. These lift shadow/middle
   samples before viewing; further hue-specific darkening can fight that choice.
   This is a concrete candidate for washout, not proof from a screenshot.
3. **Density is not chroma-dependent depth.** It scales L by a hue/exposure-selected
   factor, gated by hue reliability. Above the reliability gate, a faint and a
   rich color can receive the same selected lightness shift. This differs from
   FilmLab's continuously chroma-dependent darkening.
4. **Cast protection is strong.** With knee 0.065, source C/L=0.10 retains about
   30% of the cast; C/L=0.20 retains about 10%. It solves indiscriminate tinting,
   but can also suppress intended off-neutral warmth. Keep neutral drift and
   off-neutral palette movement conceptually separate; do not just remove safety.
5. **The profile is accumulated revisions.** V10 inherits v1-v9 choices, including
   older tone, three relative-chroma curves, broad hue kernels and newer density/
   cast changes. The resulting response exists, but no single current appearance
   specification owns all its interactions. Do not create v11 by another blind
   saturation/cast increment.
6. **Selection has limited resolution.** Twelve overlapping periodic hue nodes and
   three smooth fixed-EV zones already provide a useful continuous local response.
   Hue reliability fades between source C/L 0.025 and 0.05 and is zero below
   L=0.01. Weak-color/deep-shadow stability must not be mistaken for capture
   confidence. Denser control grids are not justified until a target is missed.

## Research And Reuse Decision

- [ACES Look Transforms](https://docs.acescentral.com/system-components/look-transforms/):
  a systematic creative transform precedes the output transform. This supports
  the existing separation, not a requirement to keep the input appearance.
- [ACES chroma compression](https://docs.acescentral.com/system-components/output-transforms/technical-details/chroma-compression/):
  tone and chroma processing jointly establish the viewing appearance. Do not
  treat this stage as a neutral encoder or counteract it with unexplained boosts.
- [darktable sigmoid](https://docs.darktable.org/usermanual/development/en/module-reference/processing-modules/sigmoid/):
  per-channel and RGB-ratio mapping have different hue/chroma behavior. Curve
  design and color preservation are appearance decisions; neither mode proves
  a film match. This is guidance, not a proposal to import sigmoid as Gold.
- [Kodak Gold E7022](https://www.kodakprofessional.com/sites/default/files/wysiwyg/pro/resources/E7022%20Gold%20tech%20sheet.pdf):
  manufacturer support for saturated color and colorful prints, not an exact
  digital palette, mandatory teal shadows or universal amber overlay.

Reuse our monotonic interpolation, periodic hue controls, existing native local
signals and fixed OCIO view first. Learn the chroma-dependent density principle
from FilmLab, not its sRGB clamps or output-range constants. No new dependency,
solver or build tree is needed for the first experiment. Any source port requires
license review; no external implementation is copied in this proposal.

## Where Rich Analysis Helps

| Available signal | Actual/current use | Appropriate next use |
| --- | --- | --- |
| Local signed Y/positive-Y EV, fixed weights | Already consumed by local tone and zone response | Predictable toe/mid/shoulder and exposure-dependent palette; no percentile recentering |
| Local hue, C/L, hue reliability | Already consumed by palette, compression and protected cast | Hue/chroma-dependent depth and differentiated pale/rich color response |
| Global EV distribution and exposure-hue-chroma occupancy | Attached/descriptive, unconsumed by local character | Show which stock-response regions the photo exercises; identify missing review coverage |
| Global tonal/color summaries | Not silently driving fixed stock | Optional, explicit exposure/readout recommendations, with limits and provenance |
| Spatial texture/noise/bright-region estimates | Unconsumed by local character; qualification varies | Later scale-qualified grain/acutance assistance, not a fix for weak color |
| Capture reliability summary | Not a registered pixel confidence map | Warnings only; do not invent local highlight repair or emitters from it |

The analysis advantage is more precise, explainable response and better coverage
diagnostics, not a mandate to make every statistic change pixels. Identical local
scene samples retain identical fixed-stock behavior when unrelated content changes.
Any future adaptive mode must be explicit and bounded. WB metadata cannot identify
an illuminant spectrum. Semantics must not decide which orange objects glow.

## Proposed Work Sequence

1. **Own the finished response.** Write one Gold appearance target covering neutral
   contrast, black/toe separation, bright-petal warmth, red/orange density, green
   hue/depth and blue/cyan behavior across exposure. Use the existing character
   guide and references, not FilmLab alone. Keep exposure/readout settings explicit.
   Construct one complete candidate profile rather than another inheritance chain;
   preserve every old version. Freeze the ACES view for this first decision.
2. **Small tone/depth experiment first.** Reuse current curves and controls to
   compare v10 against that cohesive candidate on the flower, camper and portrait,
   once per RAW with shared decoding. Include neutral/colored ramps and a few
   traces, finish off. Establish final-view toe/mid/shoulder targets rather than
   maximizing contrast. Do not run the entire suite before a visible improvement.
3. **Add only a demonstrated missing control.** If existing hue-lightness controls
   cannot deliver rich colors without darkening pale colors, propose one opt-in,
   chroma-dependent density control based on the existing FilmLab operation.
   Define units, exposure/hue selection, shadow limit, signed/HDR handling and
   exact-off behavior before implementation. This is not an approved custom
   response surface or chemistry solver. Reuse compiled local evaluation; no
   persistent feature maps or second decoder.
4. **Coordinate palette and casts.** On the accepted tone/depth foundation, review
   exposure-dependent neutral drift separately from warm-petal/red/green/blue
   trajectories. Treat compression as selective convergence, not a universal
   muting step. Check the stage traces for opposing/double-counted operations.
5. **Generalization gate, then finish.** One daylight/boat holdout and the night
   case, plus -1/0/+1 film EV on the control photos. Independent visual critique
   and user review decide appearance; numerical checks guard continuity, black,
   hue wrap, locality, signed/HDR safety and exact-off behavior. Only then check
   the frozen grain/bloom/halation finish and relevant regressions. No default or
   app promotion without that gate.

Do not change the view to rescue one photo. If fixed-view targets prove mutually
incompatible, stop and document a separate viewing/readout comparison for review,
not a silent ACES bypass or a second unaccounted display curve. Microcontrast is
a spatial/acutance question, separate from global tone/color depth; do not forget
it, but do not add sharpening to disguise an unconvincing palette.

## Decision And Open Issues

**Revise the authoring approach; retain the technical foundation.** The current
engine has meaningful tone/color machinery, not merely a missing saturation
slider. The missing ownership is a cohesive finished stock response, with one
specific density-control gap worth testing. Rich analysis is useful but cannot
provide missing film calibration or select aesthetically correct coefficients.

Open: matched FilmLab settings; reference scan/print assumptions; weak-color
versus saturated-color depth; output-view interaction; diverse skin and mixed
lighting. No measured Gold calibration, new solver, rendering fix or promotion
is claimed. Next gate is user review of this sequence, then the small visual
tone/depth experiment. No new renders, bulk artifacts or test batches were made.
