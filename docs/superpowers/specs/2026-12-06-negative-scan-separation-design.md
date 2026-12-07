# Negative and scan as separate stages: latitude, density-driven grain, honest Auto scan

Status: **design for review**. Nothing here is implemented. It changes how every film
stock behaves, so it needs explicit approval (AGENTS.md: engine-model change).

## Intent

The Portra 400 review (2026-12-06) brought out three problems. None of them is a
setting of that stock. Each comes from how the engine models film, and each hits
every stock:

1. **There is no real exposure latitude.**
   - The pipeline applies one characteristic curve (filmic_v4) that stands for the
     negative, the development and the scan together.
   - Film exposure is a gain into that single curve. +2 EV is simply a brighter,
     washed picture, and −2 EV a darker, crushed one.
   - On a real negative, +2 EV lands higher on a long, straight curve. The lab then
     prints or scans it back to normal brightness. The result is dense, rich, and
     holds its highlights. Below about −1 EV the shadows fall onto the toe: muddy,
     low contrast and grainy.
   - Reference: Dehancer's fixed-scan Portra 400 test.
     - −1 EV is fine.
     - Past −1 EV the shadow detail goes.
     - +1 to +3 EV is fine, with yellow-green highlights and cyan shadows.
     - Detail still holds at +6 EV.
2. **Grain has the wrong tonal shape.**
   - Grain is added after the film curve, in output density.
   - Its amplitude follows display brightness. It peaks near +1 EV and vanishes in
     the shadows.
   - Size is constant, and `underexposure_coarsening` only adds 20% amplitude.
   - Real negative grain lives in the negative's density. It is coarsest and most
     visible in thin areas that the lab lifts: an underexposed negative's shadows. It
     is smooth in well-exposed, dense areas.
3. **Auto scan's grey-world balance fights the light.**
   - `estimate_scan_baseline` (develop_scan.cpp:112) treats every pixel with L
     0.35–0.75 and chroma < 0.03 as neutral, and shifts the frame by up to ±0.02 OKLab.
   - A pale-sky frame gets warmed and pushed magenta. In the kayak frame the shift is
     about a +0.014, b +0.009, and the sky turns cream.
   - A golden-hour frame gets cooled. Portrait skin loses b 0.052 → 0.043, and
     highlights 0.027 → 0.018.
   - Every Portra shows the same shift.

A fourth effect comes from the same single-curve design. Bright scenes render darker on
the film path than on the no-film path. The Corvette frame is darker by −0.04 in the
neutral mids and −0.08 in the highlights. Portra 160, 400 and 800 and Gold are all within
0.01 of each other there.

The goal is the product goal from memory: model light, exposure, development and scan
around the stock. One signature look is not the goal.

## Goals

- Film exposure follows the reference behaviour:
  - Overexposure up to about +3 EV renders as a normal-brightness, denser, richer
    frame with held highlights.
  - Underexposure renders as lifted, low-contrast, grainier shadows with a colour drift.
  - The stock's latitude field decides where each one starts.
- Grain is strongest where the negative is thinnest, and it grows when the scan lifts a
  thin negative.
- Auto scan stops neutralising skies and warm light. It still removes a wrong camera
  white balance on grey-dominated frames.
- At normal exposure (EV 0), with Auto scan on, the calibrated V2 look of every stock
  stays where it is: within one JND on the stock-character probe.

## Non-goals

- A spectral model: dye spectra, spectral enlarger or per-layer sensitivity curves.
- Measured H&D curves for every stock. Profiles remain hand-authored.
- Changing the 2383 print stage or the Develop & Scan controls' meaning.

## Anti-goals (a failure even if it works)

- **A milky shadow lift.** Underexposed blacks must stay black: they get a toe, not fog.
- **Changing the EV 0 look of the V2 stocks enough to need re-tuning.**
- **Grain that turns to coloured mush in the deep shadows** at the default strength.
- **Auto scan that leaves a wrong camera white balance in place** on ordinary
  grey-dominated scenes.

## Prior art and reuse decision

- **spektrafilm / agx-emulsion** (Andrea Volpato,
  https://github.com/andreavolpato/spektrafilm). Read 2026-12-06: `model/grain.py`,
  `runtime/stages/filming.py` and `printing.py`.
  - **Negative stage.** Scene light goes to log exposure, then through per-layer
    density curves (`develop(log_raw, …, density_curves)`), to get CMY negative
    density.
  - **Grain.** It is applied to that negative density with a Poisson-binomial particle
    model (`layer_particle_model`). Each pixel has
    `n_particles_per_pixel = pixel_area / particle_area` grains; the fraction
    `p = density / density_max` develops. The variance is binomial, so the noise is
    largest at mid density and small at Dmin and Dmax.
  - **Spatial structure.** A lognormal "clumping" field plus dye-cloud blur.
  - **Print stage.** A separate stage that reads the negative density. Print exposure
    is normalised from the frame's mid-grey density: "use the geometric mean to
    normalize the exposure" in `_exposure_factor`.
  - **Licence.** GPLv3 code; CC BY-SA profiles; custom LUT licence. **No code is
    copied.** The structure and the binomial-variance idea are general and published,
    and are reimplemented.
- **Newson, Faraj, Delon and Galerne, *Realistic Film Grain Rendering*,** IPOL 2017
  (https://www.ipol.im/pub/art/2017/192). A Boolean model: grain coverage follows the
  developed fraction, which supports the binomial envelope above. A per-grain Monte Carlo
  render is too slow for interactive preview. Only the envelope is used. The spatial
  field stays the engine's existing correlated grain field.
- **Scanner and printer balance.**
  - Kodak Photo CD's Scene Balance Algorithm adjusts the overall RGB exposure.
  - Film-scan patents estimate neutral density from the film base or from
    exposure-dependent grey values (US 6204940, US 6882451).
  - Camera AWB patents pass grey regions and reject non-grey ones and statistical
    outliers (US 7728880).
  - No Frontier or Noritsu algorithm is public. The decision is to use outlier
    rejection and a hue exclusion (below), not a new estimator.
- **Reuse inside DFEE.**
  - `curve_eval` and the profile's `characteristic_curve` fields stay as the
    **display (print or scan) curve**.
  - The correlated grain field stays as the spatial generator.
  - `light_cast_ab` already exists to protect intended light casts from the balance.

## Approaches considered

1. **Two curves in the existing engine (recommended).**
   - Add a negative stage before the current curve: scene log exposure goes to negative
     density through a long, low-gamma curve with a toe.
   - Then the scan re-centres the frame's density.
   - The current per-stock curve then renders that re-centred density.
   - Grain moves to the negative-density domain.
   - *Trade-off:* new profile fields (with defaults derived from `latitude_stops`) and
     a new pipeline version. EV 0 output needs a calibration pass, so it matches
     today's.
2. **Port the spectral model.**
   - Most physical.
   - GPLv3 is incompatible with a closed desktop app.
   - It is many times the CPU cost.
   - It would discard every calibrated V2 profile.
   - Rejected.
3. **Exposure-dependent patches on the single curve.**
   - The grain envelope would be inverted, and the curve shifted to fake latitude.
   - Cheap.
   - It cannot express "held highlights at +3 EV, at normal brightness". That needs
     density in front of a re-centring scan, so the problem returns with every new
     stock.
   - Rejected.

## Design (approach 1)

### Pipeline (new pipeline version `filmic_v5`; `filmic_v4` is left untouched)

```
scene linear ─► log2 exposure (+ Film exposure EV)
             ─► NEGATIVE: per-channel density D = neg_curve(logE)   [long toe, ~straight, soft shoulder]
             ─► GRAIN on D (binomial envelope, correlated field)
             ─► SCAN/PRINT: re-centre  D' = D − D_ref + D_mid        [Auto: frame mid-grey; Fixed: 0 EV mid-grey]
             ─► DISPLAY: existing per-stock curve_eval on D' (stock look, crossover, toe/shoulder)
             ─► existing colour stages (30–36), Develop & Scan, print, output
```

### 1. Negative curve

- Per channel, in log10 exposure: base + fog (`d_min`), a toe, a straight line of
  slope `neg_gamma` (about 0.55–0.65 for colour negatives), and a soft shoulder.
- Defaults are derived from the stock's `latitude_stops`. This uses the Portra 400
  example; the rule is the same for every stock.
  - The straight line covers about −3 to +7 EV around mid-grey for latitude 10.
  - Reversal stocks (latitude about 5) get a short curve on both sides. Slide film has
    no scan re-centring headroom, and that is correct for it.
- **New optional fields:** `negative.gamma`, `negative.toe_stops`,
  `negative.shoulder_stops`, `negative.toe_hardness`. They are only needed where a
  stock deviates from the derived defaults.
- **Colour.** The existing `channel_gamma_mult` crossover moves here. It is a property
  of the negative's layers, so it now shifts with exposure for free: warm, dense
  highlights when overexposed and cyan shadows when underexposed. That matches the
  Dehancer reference.

### 2. Scan / print re-centring

- **Auto** (default). The reference density is the frame's mid-grey density: a robust
  geometric mean of the green-channel density over the middle percentiles, as in
  spektrafilm's mid-grey normalisation. Film exposure then changes *density and the
  curve region used*, not brightness.
- **Fixed** (Develop & Scan, for the user who wants to see real over- and
  underexposure). The reference is the 0 EV mid-grey density, so exposure changes show
  as brightness too.
- **Limits.** Re-centring is limited to what a lab can print. About +4 / −3 stops of
  density correction, from `latitude_stops`. Beyond that the frame really is too dark
  or too light.
- **Bright-scene darkening (Corvette case).** This is expected to resolve here. Today
  the placement and the single shoulder darken a bright frame. With re-centring the
  frame's mid density goes back to mid-grey. The builder confirms this on the Corvette
  and lighthouse frames.

### 3. Grain in negative density

- Grain is applied to `D` before re-centring:
  - noise = field · σ;
  - σ² ∝ p(1 − p) / n_eff, where p = (D − d_min) / (d_max_neg − d_min);
  - n_eff comes from the stock's PGI target (more particles means finer grain).
- **Why it gets the shapes right:**
  - Thin, underexposed areas have small p. The noise is small in absolute density, but
    the scan's re-centring and the display curve's slope in the toe lift it. Visible
    grain rises in underexposed shadows, as on real film.
  - Dense, well-exposed areas have p in the middle; the display curve compresses them.
    They come out smooth.
  - The highlights of overexposed frames sit in the negative's shoulder. They come out
    smoother still.
- **Size.**
  - Clump scale grows with the scan gain (the re-centring amount in stops), using the
    existing `underexposure_coarsening` field as the coefficient. The field gains a
    real meaning instead of a 20% amplitude bump.
  - The spatial field (correlated, `clumpiness`, `layer_correlation`) is unchanged.
- **Calibration.** At EV 0 the integrated grain (rmsL on the ramp chart,
  `grain_measure.py`) matches today's per-stock values within 10%, so PGI spacing
  between stocks is kept.

### 4. Auto scan balance

These changes are independent of 1–3 and can ship first:

- **Exclude obvious non-neutrals before the grey-world mean.**
  - Exclude sky: OKLab hue 200–280° with b < −0.005.
  - Exclude pixels whose chroma is above the frame's 40th chroma percentile among the
    candidates.
- **Use a trimmed mean, not a plain mean.** Drop the top and bottom 10% of a and b.
- **Reduce the clamp from ±0.02 to ±0.012 OKLab.** That is about 1.5× the largest
  camera white-balance error seen in the review set; the builder checks this against
  the WB-error test frames.
- **Don't cancel the light.** When the candidate mean lies in the direction of the
  scene's estimated light cast (golden hour, shade), subtract that component.
  - `light_cast_ab` exists for this purpose. The builder checks why it is near zero for
    the golden-hour frame (5817471007) under `auto_balanced`. Either the estimate
    misses it, or it is consumed elsewhere.
- **Test.** `test_solver_auto_scan_keeps_white_balance` must stay green. Two
  image-based checks are added:
  - a pale-sky frame's sky keeps b < 0 with Auto scan on;
  - a warm-light frame keeps at least 90% of its skin b.

### Phase 1 result (implemented 2026-12-06)

- **Built as section 4, plus one change found while measuring.** The grey balance is now
  measured on the developed scene, before the stock acts (`estimate_scan_balance`), not
  on the film output.
  - Measured on the output, Auto scan treated each stock's intended neutral cast (for
    example Portra's warm whites) as an error and removed up to 0.02 of it.
  - Measured on the scene, it removes only the source cast.
  - Levels are still measured on the film output.
- **Kayak pale sky:** reached; 0.002 b from Auto-off, inside the 0.003 target.
- **Seven sky frames:**
  - pale-sky output a/b went from −0.0004 / −0.0038 to −0.0044 / −0.0106 (Auto off:
    −0.0064 / −0.0083);
  - pale-sky pixels rendered warm: 54% → 18%.
- **Golden-hour portrait:** skin b went from 0.0424 to 0.0461, which is 91% of
  Auto-off's 0.0508. Highlight b went from 0.0175 to 0.0212.
- **Goldens:** `ramp__portra_400` drifts max 46, mean 6.4. Before this change it drifted
  max 40, mean 5.8 from the Portra 400 V2 profile. The audit stops at the first drift.
  Nothing is rebaselined.
- **`light_cast_ab` on the golden-hour frame:** near zero because the camera recorded a
  near-daylight white balance. The warmth is in the scene, so Auto scan still takes about
  9% of it. That is accepted as scanner-like.

### Phase 2 result (implemented 2026-12-06, behind `filmic_v5`)

How it was built differs from sections 1–2 in three ways. Each is a ruling in
`docs/superpowers/plans/2026-12-06-negative-scan-phase2.md`; findings came from the brackets.

- **The scan applies only the change from normal exposure.**
  - The stock curve already models the negative at normal exposure. Applying the
    negative's toe on top of it lifted the blacks even at film EV 0.
  - `scan_display_logE` adds the difference between the negative's compression at the
    actual exposure and at normal exposure, shifted by the film exposure.
  - Film EV 0 is therefore exactly `filmic_v4`, blacks included.
- **The developed-input side of the blend is re-centred too.** RAWs render with tone strength
  about 0.44. Without this, Auto scan undid only part of the exposure change.
- **The re-centring range is set by latitude:** −0.3 to +0.4 of `latitude_stops`, within the
  ±3 EV of the pre-film gain. A slide stock gets little room.
- **Two `filmic_v4` flaws are fixed in `filmic_v5` only:**
  - the shoulder overshooting `d_max` on five V2 stocks;
  - a step near black at the luminance gain cap.

Measured results:

- **Normal exposure:** the probe found identical output to `filmic_v4` on all nine V2
  stocks from EV −2 to +2. At EV −4 the largest change is ΔE 0.009.
- **Brackets** (Portra 400, film EV −3 to +3, `test-outputs/negscan-p2-brackets2-20261206/`):
  - Auto scan holds the median L within ±0.03 of EV 0 on 5 of 6 frames; warm skin is
    +0.04 at +3.
  - The darkest 1% stays within +0.02 of EV 0, except the lighthouse at −3 (+0.03).
  - Overexposure renders softer and more pastel, with warm yellow-green highlights.
  - The brightest 1% drops to about 0.83–0.89 from +1 EV.
- **Open, for review:**
  - ~~Underexposure renders *more* saturated, because the colour stages still read the raw
    exposure.~~ Resolved 2026-12-07, below.

### Underexposure behaviour (2026-12-07, `filmic_v5` with Auto scan)

Target, agreed with the user: a rescued underexposure keeps its punch down to about −1. Past
that its shadows go muddy and its blacks lift into a murky dark grey. The mids and
highlights keep their contrast, so the frame is not fogged. Normal exposure is unchanged.

1. **Colour follows the printed placement.** `colour_stage_exposure_ev()` subtracts the scan
   re-centring before the colour stages place pixels in zones. This covers the colour
   response, the tonal cast, the authored character and the character edit. Before, a −3 EV
   frame read as all shadow and gained about 18% colour. The scene exposure key (crossover
   strength under misexposure) still reads the raw negative.
2. **The toe drains colour (gamma-colour coupling).** Each channel's log ratio to luminance
   is scaled by the negative's slope at the actual exposure over its slope at the printed
   placement. The ratio is 1 at EV 0 and on the straight line. Overexposure gets slightly
   richer shadows and paler highlights from the same rule.
3. **The thin negative's floor.** The scan lifts the bare base along with the image.
   - The amount, in OKLab L above the print's normal black, ramps with how far into the
     stock's printable underexposure the scan reaches: none up to a third of it, then up to
     0.11 at all of it.
   - It fades out by L 0.40.
   - Measured on Portra 400 (portrait, darkest 1%): L 0.08 / 0.08 / 0.11 / 0.15 at
     0 / −1 / −2 / −3 EV.
   - The floor depth is a taste call standing in for a typical lab scan's black point.

Evidence: `test-outputs/negscan-under-example-20261207/`, `negscan-under-fix1-20261207/`,
`negscan-under-ramp-20261207/`, `negscan-under-floor-20261207/`.

### Halation under exposure (2026-12-07, `filmic_v5` with Auto scan)

Halation is a fixed fraction of the light on the film, so overexposure should give modestly
more frequent and wider halos, mostly because the shoulder flattens the highlights and not
their halos. It should not give a glowing frame. Before, the source was thresholded at the
raw exposure (×8 at +3, so mid-grey walls emitted), and the halo landed on the scan-corrected
image unscaled.

- `scan_recentre_ev()`: every halation source call subtracts the scan's re-centring, so the
  threshold sees the printed placement. This covers the scene emitter and developed sources,
  in preview and export.
- Late path (the halo is added to the finished image): nothing more is needed.
- Early V2 path (the halo is added into the negative as exposure):
  `exposed_halation_source()` scales the glow back to the real exposure, and the scan
  prints it down with the image. The halo also passes through the film's shoulder.
- EV 0, `filmic_v4` and Fixed scan are unchanged.
- Evidence: `test-outputs/halation-brackets-20261207/`.
  - Corvette, Portra 400, late path: the v4 wheel rings at +1 to +3 are gone, leaving a
    faint ring at +2/+3.
  - Night frame, CineStill 800T, early path: the fringes hold at EV 0 strength. The crop's
    warm figure still falls as the stall lights blow to white, which is the image content,
    not the halo.
- The session plumbing has no unit test, because `dfee_session_tests` fails before this
  work. The helpers are tested, and the call sites are verified by the brackets.

Still open:
- The Corvette's frame-wide darkening (R3) is unchanged at EV 0, because EV 0 is
  identical to v4. It belongs to scene placement.

## Phases (each gets its own plan)

1. **Auto scan balance (section 4).**
   - Small; ships alone.
   - Its success criterion is the kayak pale sky: with Auto scan on it reaches the
     Auto-scan-off value within 0.003 b.
   - It changes EV 0 renders slightly, so it gets a goldens drift report. No
     rebaseline without approval.
2. **Negative curve and re-centring (sections 1–2),** behind `filmic_v5`.
   - Calibrate EV 0 against `filmic_v4` on the probe for all V2 stocks, within one JND.
     Most of the work is here.
3. **Grain in negative density (section 3).** Needs phase 2.
4. **Switch the desktop default to `filmic_v5`.**
   - Only after a photographic review of brackets: EV −3 to +3 on the skin, beach,
     lighthouse and interior frames, plus a night frame.
   - Profile versions and goldens follow the existing pipeline-version switch.

## Validation

- **Brackets at EV −3, −2, −1, 0, +1, +2, +3,** Auto scan on and Fixed scan, on the
  frames used in the Portra 400 review. Pass criteria:
  - +1 to +3 EV: mid-grey L within ±0.03 of EV 0 (Auto); highlight clipping no worse
    than EV 0.
  - −1 EV: acceptable. −2 EV: visibly lifted, low-contrast shadows.
  - The darkest 1% of pixels keeps L below that frame's EV 0 value + 0.02 (no milk).
- **Grain:** ramp-chart rmsL by EV.
  - Peak below EV −1, not at +1.
  - −2 EV with Auto scan: shadow rmsL ≥ 1.5× its EV 0 value.
  - EV 0 within 10% of today's value, per stock.
- **Stock character probe at EV 0:** V2 stocks within one JND of `filmic_v4`.
- **Performance:** preview render time within +10% of `filmic_v4`.

## Left to the builder

- Exact negative toe and shoulder shapes, and the defaults derived from latitude.
- How the re-centring limits map from `latitude_stops`.
- How σ maps to the PGI target, and the clump-scale coefficient.
- The root cause of `light_cast_ab` staying near zero on the golden-hour frame.

## Sources

- spektrafilm: https://github.com/andreavolpato/spektrafilm (`model/grain.py`,
  `runtime/stages/filming.py`, `runtime/stages/printing.py`; read 2026-12-06)
- Newson et al., Realistic Film Grain Rendering, IPOL 2017: https://www.ipol.im/pub/art/2017/192
- US 6204940 *Digital processing of scanned negative films*; US 6882451 *Estimated
  relative exposure values from optical density*; US 7728880 *Automatic white balance*
- Dehancer Portra 400 bracket test (fixed Noritsu scan), as summarised in
  `docs/film-look-development/portra-400-character-guide.md`
- Internal measurements: `test-outputs/p400-brackets-20261206/`,
  `test-outputs/p400-lighting-20261206/`, `test-outputs/p400-sky-20261206/`,
  `test-outputs/p400-grain-baseline-20261206/grain.json`
