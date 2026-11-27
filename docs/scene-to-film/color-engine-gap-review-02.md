# Color Engine Gap Review 02

Date: 2026-11-27. Status: implementation audit and proposed next batch for review.
Trigger: user rejects the muted flower render as unconvincing Portra 800 character.

## Verdict

The new path is a tested local color-control foundation, not a finished film-look
engine or finished Portra profile. Numerical controls working is not photographic
acceptance. The user's target is vivid but dense color, cyanward blues, strong
reds/yellows and deliberate palette compression; current v1 does not deliver it.
Do not treat the label `Portra` on the comparison as an accepted stock match.

## Verified Implementation

Audited current `film_character.cpp`, the native recipe and Python readout runner:

- Local positive-Y exposure selection, periodic hue selection, coordinate-based
  hue reliability, hue/chroma gains and shifts, relative-chroma shoulder and casts
  work in the native path. Signed/HDR coordinates are retained.
- Color is transformed with Oklab L held fixed; no hue-selective lightness/density
  operation exists. Holding perceptual L does not imply physical Y preservation.
- Current compression is a radial C/L shoulder. It can compress chroma differences;
  it does not independently control hue-family convergence or a joint hue/chroma/
  lightness palette response. Hue warping exists but v1 authoring is weak.
- Native tone is identity. The separate offline grade is only OCIO contrast 1.035,
  shadow master 1.04 and highlight master 0.95, followed by the pinned ACES view.
  A complete authored stock tone/readout treatment is not implemented here.
- Three smoothly weighted exposure groups are implemented, not the entire proposed
  joint exposure/hue/chroma response-surface design from the dossier.
- Global tonal/color summaries, spatial estimates and capture-reliability summaries
  are explicitly unconsumed by the current local color consumer. This is not a
  reason to silently make stock character histogram-dependent. Per-pixel capture
  reliability, fresh-path spatial integration and Canon sRAW support remain gaps.
  They are not established causes of muted flower color.
- The optical negative/paper model is a separate comparator; none of its chemistry
  or stock response should be claimed as part of this authored character branch.

## Candidate And Stage Findings

Portra v1 global gains are 1.06/1.16/1.02 for shadow/mid/highlight. The 12-node
hue kernel `exp(4*(cos(delta)-1))` has a 68.475-degree full width at half maximum.
At hue 240 degrees, current coefficients interpolate to approximately -1.349 degrees
of rotation and 1.0205 selective gain, before exposure-group mixing and any hue-
reliability attenuation. These tiny adjustments do not define a distinctive cyan
blue target. Strong smoothing is a tradeoff, not a demonstrated bug by itself.

The flower run uses scene/film EV=0 and readout EV=+2 **after** color selection.
Its analysis-proxy positive-Y median is -0.7009 EV relative to 0.18. Other corpus
images have substantially different placements. The technical scale remains
processing-ceiling-relative, not camera-radiometrically calibrated. A nominal
input-to-film placement must be explicitly distinguished from downstream viewing
brightness. Existing exposure controls can represent placement; no new slider or
automatic median-to-gray rule is required to pretend calibration is solved.

The ACES view is not merely gamma encoding. It also controls tone/chroma/gamut.
Its documentation describes intensity-dependent chroma compression. Thus brightening
before that view can change perceived colorfulness. This establishes a relevant
mechanism, **not** a measured attribution of the flower's muting to ACES alone.
The equally placed identity is muted too; weak profiling cannot explain everything.
Flower overview PNG clamp delta is zero, so final PNG range clipping is not the
explanation for these dull colors. No stage-specific percentage loss has yet been
measured on identical flower samples. Do not fabricate that diagnosis.

## Proposed Next Batch

Update: the user requested shared fundamentals before profile tuning.
[Implementation 14](implementation-14.md) delivers stage tracing, scene tone,
selective lightness and shaped chroma responses on five RAWs. Items 1 and 3 now
have a scoped implementation and findings. Placement/view ownership (item 2) is
still open; Portra v2 and its acceptance batch (items 4-5) have not been performed.
The original audit below remains the rationale, not a claim that those gaps persist
unchanged or that every proposed film mechanism is now implemented.

[Implementation 15](implementation-15.md) subsequently closes the scoped
placement/view-ownership decision with a source/view-bound exposure context and
five-RAW early/late controls. Item 2 no longer requires another general exposure
infrastructure batch; items 4-5 (actual Portra authoring/review) are next.

The subsequent [Portra v2 batch](portra800-profile-v2.md) implements and evaluates
items 4-5 on the supported corpus. Retain the stronger authored candidate for
user review, not shipping promotion. Its [color guide](portra800-color-character-guide.md)
keeps photographic interpretation distinct from implementation coefficients.

1. **Trace color, not just brightness.** On fixed flower/sky/foliage/skin/car/night
   samples, record hue, chroma and lightness before the look, after the look, after
   readout exposure/grade and after viewing. Compare explicit exposure placements
   with identical final viewing settings; retain source coordinates and conditions.
   Do not equate changes measured in different color spaces as one loss metric.
2. **Set ownership from evidence.** Decide which nominal placement and view/readout
   conditions profiles target. Keep pinned ACES as an unchanged control. If a
   different rendering treatment is necessary, evaluate it as a separately versioned
   alternative, not an invisible ACES cancellation or a second complete mapper.
3. **Complete demonstrated color controls.** Evaluate conventional hue-selective
   lightness/density and separately shaped chroma response alongside existing hue
   warping. Reuse established curves/interpolation. Preserve disabled identity,
   black, signed/HDR policy, neutral stability, hue wrap, local response and smooth
   monotonic behavior where applicable. No custom spectral/coupling solver approved.
4. **Author Portra v2 in its own feature space.** Define explicit blue/cyan,
   red/yellow, green, skin and neutral targets across exposure, with color depth
   and saturation treated separately. Mark coefficients authored and references
   observational; do not define the stock relative to another stock. Compression
   should shape rich colors, not serve as a synonym for blanket desaturation.
5. **One batched photographic review.** Compare identity, v1, color-only, density/
   tone-only and combined v2 on the same supported RAW corpus and placements.
   Review actual skin, petals, foliage, sky, chrome and lamps. Pink portrait stays
   a separately acknowledged input-support task, not an excuse to postpone color.

No rendering/profile/default edits or new image artifacts in this review. The next
implementation needs review of this concrete batch, not another unbounded feature
infrastructure rebuild. Missing measurements do not justify a weak authored look.

## Sources Checked

- [ACES chroma compression](https://docs.acescentral.com/system-components/output-transforms/technical-details/chroma-compression/):
  display rendering includes intensity-dependent chroma behavior, separate from
  gamut mapping. Does not diagnose our particular sample losses without tracing.
- [ACES rendering structure](https://docs.acescentral.com/system-components/output-transforms/technical-details/rendering-overview/):
  distinguishes rendering from output encoding.
- [darktable color dimensions](https://docs.darktable.org/usermanual/development/en/special-topics/color-pipeline/color-dimensions/):
  lightness/chroma/saturation/brilliance are distinct controls and perceptions.
  This motivates evaluating color depth, not copying a GPL implementation or
  assuming a drop-in color-space change solves the problem.
