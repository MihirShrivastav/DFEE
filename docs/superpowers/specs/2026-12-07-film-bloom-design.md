# Film bloom: exposure-space spill — design

Date: 2026-12-07. Branch: `film-stage-completion`. Status: approved by the user 2026-12-07 (Glow is absolute and stylistic).

## Intent

Film bloom does not look like a Photoshop outer glow. A bright surface's edge spills
smoothly into its dark surroundings. Thin dark objects against bright light get *eaten*
(narrower), not greyed. Darkness a short way from the light stays black. The spill keeps
the colour of the light, and the brighter the light was, the further its edge creeps.
The user wants that behaviour in place of today's glow.

## What exists today (measured 2026-12-07)

Evidence: `test-outputs/bloom-probe-b-20261207/` (synthetic edge chart, Portra 400,
filmic_v5, Auto scan) and `test-outputs/bloom-lomo-20261207/` (552 Lomography frames
with bright sources on dark, 66 crops, median spill profiles).

- **Stock bloom** (`halation.bloom_strength`, default 0.10; `apply_filmic_halation_bloom`,
  `renderer.cpp`): post-tone, additive, three Gaussians (σ = short/95, /42, /18). It
  measures as a faint skirt of about +0.07 L at the edge, gone within about 50 px at
  3000 px. Nearly invisible.
- **Glow slider** (`request.bloom` 0–100, desktop default 0; `apply_post_bloom_filmic`,
  `session.cpp`): applied on the finished display image, three Gaussians up to
  short/5.
  - At 50 it lifts black beside a white panel from L 0.15 to 0.50.
  - It is still visible 400 px away, and greys the gap between two bright panels.
  - It pushes the panel itself to pure white.
  - It is a neutral warm haze, not the light's own colour.
  - It shrinks when the scene is exposed brighter, because Auto scan darkens the
    display. That is backwards.
- **Lomography evidence** (thumbnails, rough):
  - Bright openings and windows eat into silhouettes and window bars (Gold tunnel,
    UltraMax window, Portra 160 dome).
  - The spill carries the source colour (warm shop fronts, blue string lights).
  - Edge brightness falls about halfway within about 1% of the frame width, then a
    faint long tail. The shape is exponential, not a wide Gaussian.

## Research and reuse decision (AGENTS.md)

- **Physics.** Light spread inside an emulsion is described by Frieser's line spread
  function: one exponential for low-scatter emulsions, a weighted pair of exponentials for
  strong scatter. Point spread, line spread and MTF are one function in three forms.
  Sources: Frieser (via dlibra.kdm.wcss.pl, Content/40537); JOSA 1958 "On the Point and
  Line Spread Functions of Photographic Images"; JOSA 1967 "Models of the Point Spread
  Function of Photographic Emulsions Based on a Simplified Diffusion Calculation".
- **Prior art: spektrafilm (agx-emulsion), A. Volpato, GPL-3.0.**
  - Applies emulsion scatter to *linear exposure before the characteristic curve*: a
    Gaussian core (about 2 µm) plus an exponential tail (about 9 µm, weight about 0.7),
    as an energy-conserving convex mix `(1−s)·E + s·K*E`, per channel.
  - Halation is a separate energy-renormalised sum of Gaussians (about 65 µm).
  - Lens diffusion is a separate sum of 2D exponentials, 10–1000 µm.
  - **Decision:** we adopt the *method class*, which is published physics, and write our
    own implementation. No spektrafilm code or parameters are copied (GPL; its README
    claims inspired derivatives, and its priors come from private notes).
- **Scale finding that shapes the design.**
  - Pure emulsion scatter is about 10 µm, under 0.03% of a 36 mm frame: sub-pixel even at
    full resolution.
  - The visible film spill in real photos is mostly halation, lens veiling and scanner
    flare, *rendered through the film's log response*.
  - Kodak and Fuji datasheet MTF curves (for example E-4050 Portra 400) describe only the
    micro-scale, so they inform the core, not the visible tail.
  - The visible tail weight is hand-authored per stock (tag H) from the Lomography
    evidence. It does not claim to be measured.
- **No new solver.** The work is a convolution with a fixed, normalised kernel.

## Goals

1. Spill happens on linear exposure, before `apply_film_tone_response`, under `filmic_v5`
   only. filmic_v4 output is byte-identical.
2. **Energy-conserving:** `E' = (1−w)·E + w·(K * E)` per channel, with K normalised to 1.
   The frame's mean linear exposure is unchanged.
3. **Kernel:** a two-exponential radial profile (Frieser's form). It has a short component
   and a long faint component, in frame-relative units (fraction of the short edge), so
   preview and export match. Implemented as a small Gaussian mixture fitted to each
   exponential (a standard approximation), with the long component computed on a proxy.
4. **Behaviour that falls out and is tested:**
   - Spill distance grows with source exposure.
   - Far darkness stays black.
   - The spill keeps the source hue.
   - A thin dark bar between bright areas narrows.
5. **A stylistic control, not stock data (user decision, 2026-12-07).**
   - There is no measured per-stock spill data. Datasheet MTF is sub-pixel, and the
     Lomography profiles are confounded by lens, scan and subject (Ektar measures wider
     than CineStill).
   - So the spill is the **same for every stock**, with no per-stock profile fields.
   - The Halation Off/Low/High control no longer affects it under filmic_v5.
6. **It replaces two effects under filmic_v5:** the stock post-tone bloom
   (`bloom_strength`, which becomes 0 under v5) and the display-space Glow. Both stay
   untouched under filmic_v4.
7. **Glow slider** (absolute, 0–100) under filmic_v5:
   - 0 means no spill.
   - The weight rises with the amount, up to the 0.45 cap at 100.
   - The long component's spread grows from 1× to 2.5× its base scale, ending at about a
     diffusion-filter look.
   - Same slider, range and default (0), so no migration. Old saved Glow values keep
     their meaning of "how much glow".
   - The tooltip becomes: "Spreads light from bright areas into their surroundings, as
     film does."
   - Default renders under v5 therefore have no spill. The old stock bloom it replaces
     measured as nearly invisible.

## Non-goals

- Lens veiling glare or diffusion-filter families as separate controls. A later option,
  approach C.
- Changing halation. It stays its own stage; the red ring is not bloom.
- Per-stock spill values. There is no data for them (goal 5).

## Anti-goals (failure even if it technically works)

- Any lift of true black away from highlights (no milky veil). Far-field ΔL ≤ 0.01.
- A visible ring, halo band or Gaussian "aura" shape.
- Spill that turns warm or grey regardless of the light's colour.
- Preview and export disagreeing on spill size.

## Constraints

- Preview latency: the new stage must cost ≤ 30 ms on the about 1024 px preview, and
  ≤ 10% of export time.
- TIFF and other display-referred inputs arrive with clipped highlights. Spill from them
  is bounded by the clip. Accept and document this; no highlight reconstruction in this
  work.
- **Insertion point (review finding, verified in code).** The buffer just before
  `apply_film_tone_response` is not linear exposure:
  - `apply_raw_baseline_develop` (`raw_development.cpp:76-79`) caps every pixel's largest
    channel at 1.0 and applies a midtone power;
  - `apply_pre_film_normalization` (`renderer.cpp:1429`) pushes highlights above
    luminance 0.85 toward grey.

  So the stage runs on the buffer right after `apply_pre_film_preview_sliders` (about line
  2997 of `session.cpp` for the preview, and the matching export site). That is the
  unclipped scene buffer the V2 halation scene emitter already reads, so there is a
  precedent. The spill spreads energy before the clip and the greying, and the neighbours
  it lands on stay below the clip and keep the colour. The halation scene emitter and the
  Auto scan grey balance read the spilled buffer, because scatter happens in the emulsion
  before light reaches the base (spektrafilm uses the same order). The zone masks come from
  the earlier, unspilled scene analysis. That's harmless, because the spill conserves each
  channel's total. (Corrected after the final review.) A linear, scale-invariant
  operation is unaffected by the exposure shift and the scan re-centring.
- **Spill and halation stay separate.** Spill acts on all channels, keeping the light's
  own colour. Halation is the red-weighted reflection off the film base, at its own radius.
- **Weight bounds (review finding).** The effective weight at maximum Glow is capped at
  0.45. A small specular source can lose up to that
  fraction of its core exposure. That is physical, since the energy goes into the spill,
  and the film's log shoulder hides most of it. Acceptance 12 checks it.
- Tests: engine tests use a throwing `check()`, not `assert`. Goldens are never
  rebaselined; any drift is reported.
- Desktop tests and UI script follow the grain-controls pattern.

## Approaches considered

- **A. Exposure-space energy-conserving spill before the tone curve. CHOSEN by the user.**
  It is the only option where spill grows with exposure and keeps black and colour.
- **B. Reshape the display-space glow.** Cheaper, but it cannot know exposure, so a
  brighter scene still gets less glow. Rejected.
- **C. A plus a separate lens-haze control.** Deferred until A has landed.

## Acceptance (`filmic_v5`, Auto scan)

There are two levels.
- **Stage tests** (1–5 and 10–12) run the spill function on synthetic float linear
  `Image`s. No file input is involved, so nothing clips them.
- **Pipeline checks** (6–9) use real RAWs through the render harness, plus a float linear
  chart injected at the stage's insertion point by an engine test.

1. **Mean exposure:** mean linear exposure before and after the stage differs by ≤ 0.5%.
2. **Spill grows with exposure:** panels at +1, +3 and +5 EV over mid-grey (0.18), on a
   background of 0.02. After the film tone curve, the distance at which L exceeds
   background + 0.03 increases strictly with exposure.
3. **Far darkness:** a +5 EV source 2% of the short edge wide, on a background of 0.02.
   At 5% of the short edge from it, ΔL ≤ 0.01 at Glow 50 and ≤ 0.03 at Glow 100.
4. **Colour:** for saturated red and blue sources at +3 EV, the OKLab hue of the spill at
   1% distance is within 15° of the source hue.
5. **Thin bar:** a dark bar 0.5% wide between two +4 EV panels narrows, measured as
   width below mid-grey. Its centre at Glow 50 stays darker than L 0.35.
6. **Preview/export:** the long component's spill distance, in frame-relative units,
   agrees within 10%. The short component is sub-pixel at preview size and is not
   compared.
7. **Glow:** spill distance and weight increase monotonically across the control's range.
8. **Regression:** filmic_v4 renders are byte-identical.
9. **User review** of RAW night and backlit frames: before/after against Lomography
   crops.
10. **The shape is exponential, not Gaussian.** This is a review finding: tests 2, 3 and 5
    alone would also pass an additive glow.
    - On an edge, the log of the spill excess in linear exposure, plotted against
      distance over the long component's range, fits a two-segment line (R² ≥ 0.98) with
      no shoulder.
    - A large uniform panel's interior (more than 5% from its edge) changes by ≤ 0.5%.
11. **The suite rejects what it replaces.** An equal-energy display-space Gaussian glow
    (today's Glow at 50) fails at least tests 1 and 10.
12. **Core-loss bound:** a 3 px specular at +6 EV keeps ≥ 55% of its exposure at maximum
    Glow.

## Left to the builder

- Gaussian-mixture fit counts and proxy scale, within the latency budget.
- The exact Glow-to-weight and Glow-to-spread curves, within the caps, tuned by eye on
  RAWs.
- Where the stage lives (a renderer method next to the tone stage), and its plan fields.

## Result (2026-12-07)

Implemented on `film-stage-completion`:
- `a5cdd47`: the stage;
- `9535d73`: wiring;
- `563105f`: tooltip.

Plan: `docs/superpowers/plans/2026-12-07-film-bloom.md`.

**Final constants** (`cpp_engine/src/film_spill.cpp`):
- weight = 0.45·(81^g − 1)/80, with g = Glow/100. That is 0.015 at Glow 30, 0.045 at 50,
  0.08 at 60, and the 0.45 cap at 100.
- short scale = 0.15% of the short edge.
- long scale = 0.8% of the short edge × (1 + 1.5g).
- long share = 0.15.
- Each exponential is a 3-Gaussian mixture, σ = λ·{0.5, 1.2, 2.5}, with weights
  {0.068, 0.621, 0.311}. That fit is within ±13% over 0.5–8λ.
- Components wider than σ 1.5 px run on a cascade of area-downsampled levels, accumulated
  coarse to fine.
- Each channel's total is renormalised, so the stage only moves light.

**Measured:**
- **Stage tests** (`test_film_spill_*`, 11 tests): all of acceptance 1–5 and 10–12 pass,
  plus a scale-invariance test. The spill in frame units at ⅓ size is within 10% at Glow
  25, 50 and 100.
- **v4 regression:** filmic_v4 export is byte-identical, old harness against new (night
  RAW, Glow 50).
- **Speed:**
  - Preview stage: about 31 ms median, 29–33 ms (about 1.3% of a 2.3 s preview), against
    the 30 ms target.
  - 20 MP export: no measurable cost (41.3 s at Glow 0, 42.6–43.6 s with spill).
- **Preview against export, on the chart** (spill area beyond 0.3% of the width): 0.90 at
  Glow 100. At Glow 25–50 the excess sits on a deep-shadow background (sRGB code about 11),
  below what the 8-bit preview JPEG resolves, so the scale-invariance stage test covers
  those levels.
- **Tests overall:** ctest has only the 4 known pre-existing failures. Desktop ctest 8/8.
- **User review** of 8 RAW frames at Glow 0/30/60/100 (preview JPEGs): accepted, including
  the soft-focus character at 100.
  - Night lights and backlit suns show film-like edge creep that keeps the source's colour.
  - Ordinary daylight frames barely change below about 60, as the exposure-driven model
    predicts.
  - At 100 the mid-tones soften too, like a strong diffusion filter.

**Rulings** (full text in the execution ledger):
- The hue test compares against the background plus a scaled source, which excludes
  OKLab's own hue bend.
- Glow→weight is a perceptual curve. The linear one ate thin bars.
- The short scale went from 0.2% to 0.15%.
- Bar narrowing is measured as the dark core shrinking.
- The discriminator Gaussian uses the long scale.
- Proxies are cascaded, for export cost.
- 31 ms preview is accepted against the 30 ms target.
- Preview/export parity at low Glow is covered at stage level.

**Evidence** (`test-outputs/`):
- `bloom-probe-b-20261207`: the old bloom measured.
- `bloom-lomo-20261207`: Lomography sheets and profiles.
- `bloom-wired4-20261207`: v4 identity, timings, chart.
- `bloom-match2-20261207`: preview/export area.
- `bloom-frames2-20261207`: RAW candidates.
- `bloom-review5-20261207`, `bloom-review-sun-20261207`, `bloom-review-more-20261207`: the
  review sheets.
- Superseded wiring runs (`bloom-wired`, `-wired2`, `-wired3`, `bloom-match`) were deleted.

**Final review fixes (2026-12-07):**
- **Export memory.** The export spill now runs after the full decode is freed. The stage
  works in place: it takes the image by value, uses it as the light source when it holds
  no negative or NaN pixels, and reuses the blur buffer for the final upsample. Its peak is
  3 full images, which the preflight already allows for. Measured on the 45 MP NEF, JPEG
  export: peak working set 2275 MB at Glow 0 and 2395 MB at Glow 100.
- **Acceptance 11 is now a real check.** It rebuilds today's additive display Glow on the
  energy canvas and asserts that the energy metric flags it. A mutation check (glow gain 0)
  makes it fail.
- **Proxy upsampling.**
  - The new test `test_film_spill_no_proxy_rings` (24 MP lamp on black, Glow 100) asserts
    the falloff never rises. Bicubic upsampling fails it (0.001 rise), so upsampling stays
    bilinear.
  - Bilinear slope kinks were checked visually on full-resolution JPEG exports (neon,
    lanterns) with shadows boosted 4×. Only smooth, round 8-bit quantisation contours show.
    Evidence: `test-outputs/bloom-crease3-20261207`.
- **Harness.** `DFEE_EXPORT_FORMAT` (for example `jpeg`) avoids full-resolution TIFFs in
  validation exports.
