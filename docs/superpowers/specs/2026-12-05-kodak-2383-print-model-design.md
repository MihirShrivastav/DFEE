# Kodak 2383 Print Model: Design

Date: 2026-12-05. Status: draft for review.

## Intent

The current Kodak 2383 does not behave like a print. Today's `print_v2` adjusts an image that
has already been finished:

- it reshapes tone with a curve delta;
- it scales chroma by tone zone;
- it adds Lab biases.

Printer lights are only small Lab nudges, so timing never behaves like real timing.

The goal is to rebuild 2383 as a real print stage:

1. Take the film's output.
2. Work out the negative density behind it.
3. Expose 2383 through printer lights.
4. Develop it with 2383's own per-layer curves.
5. Show it as a projected print.

Vision3 250D, now a V2 stock, is the test negative, because that is how 2383 is really used.

We are free to replace 2383's internals completely.

## Decisions Made With The User

1. **Approach A: a density-domain print model built from Kodak's published data.**
   - It is our own code using Kodak's numbers.
   - spektrafilm is used only as an offline comparison (see Approaches).
2. **Print stays its own tab.**
   - It is a separate stage after the film. It does not take over the Develop panel.
   - For a pure print look, the user leaves Develop untouched. With Auto scan off and every scan
     control at zero, `develop_scan_is_identity` skips that stage exactly (develop_scan.cpp:153,
     201–203; session.cpp:3058), so 2383 receives the film output directly.
   - If someone uses both, the scan still runs first, as today.
3. **The stock is modelled honestly, and the "Hollywood" feel comes from default timing.**
   - Each print stock profile carries a default timing (printer lights).
   - For 2383 that default gives the warm Hollywood look: warm highlights, golden skin, dense
     slightly cool blacks.
   - Selecting the stock sets the sliders to that timing, and Reset returns to it.
   - Moving the lights toward zero gives a neutral, properly timed print. Zero is marked on the
     colour sliders.
4. **Editorial Matte moves to the Texture tab as a paper finish.**
   - It is a paper surface, not a print film, so it leaves the print-stock list.
   - More finishes, such as glossy and lustre, can be added later.
   - Colour print papers as a printing medium (Endura, Crystal Archive) would be future print
     stocks on the Print tab, not finishes.
5. **The other print stocks stay on `print_v2` unchanged for now:** 2393, Fuji 3510 and Eastman
   5381 (`eastman_2302`). They move to the new model later, one at a time.

## Goals

- A 2383 print stage that follows the physical chain:
  1. negative density;
  2. printer lights in printer points;
  3. 2383's per-layer D–log H curves;
  4. dye cross-talk;
  5. projection to the display.
- Auto timing, which times a frame to print at Kodak's lab aim, as the lab timer does. *Amended
  2026-12-05: off by default (see Auto timing below).*
- Print-tab controls that act like the real ones:
  - Density (overall light);
  - C/M/Y printer lights;
  - Contrast, a small trim around 2383's fixed gamma;
  - Paper black, which acts through the toe.
- The warm default timing for 2383, tuned on Vision3 250D renders.
- Paper finish on Texture: None or Matte, carrying Editorial Matte's intent.

## Non-Goals

- No spectral per-pixel rendering.
- No other print stocks migrated in this project.
- No change to the film stage or the Develop scan.
- No new paper finishes beyond Matte.
- No accuracy or parity promises. The values are authored from Kodak data and judged by eye; they
  are not measured prints.

## Anti-Goals (failure even if it "works")

- **Milky blacks.** Paper black and Matte act through the toe and keep a true black. No floor
  lift or fog.
- **Timing that behaves like a white-balance slider.** Lights must shift colour non-uniformly
  across tone, as density-domain timing does.
- **A default look that needs fixing.** With Auto timing on, the default 2383 print on an
  ordinary frame should look finished: not dark, not crushed, not blown.
- **Doubled curves.** Applying the stock's tone and then 2383's S-curve on top must not crush
  shadows or flatten highlights in a way the real chain wouldn't.

## Constraints

- **Pipeline order is unchanged:** film stage → `apply_develop_scan` → `apply_print_finish` →
  post-film colour (session.cpp ~3096–3103).
- **Cost:** per pixel it is a few LUT lookups and a 3×3 matrix. A heavy fit, such as the
  cross-talk matrix, is computed once offline or at profile load.
- **Licensing:** no spektrafilm code, profiles, tables or LUTs in the product (its code is GPLv3;
  profiles CC BY-SA 4.0; see `docs/scene-to-film/emulation-roadmap-01.md`). It is used only as an
  isolated research comparison.
- **Repository rules:**
  - research outputs go through `tools/research_storage.py` (1 GiB budget);
  - goldens are never rebaselined automatically;
  - always rebuild Release;
  - engine tests use throwing checks, because `assert` is compiled out in Release.
- **Saved edits:** existing edits that use 2383 will render with the new model; the old look is
  not preserved. This is accepted, as with earlier stock upgrades (my call; see Calls).

## Evidence

- **Kodak VISION Color Print Film 2383/3383 data sheet**
  ([H-1-2383t](https://www.kodak.com/content/products-brochures/Film/KODAK-VISION-Color-Print-Film-2383-3383-data-sheet.pdf)):
  - per-layer sensitometric curves (Status A density against log exposure);
  - spectral dye density curves;
  - matched toes for neutral highlights and a high D-max.
- **Laboratory aim density for 2383**
  ([H-61b](https://www.kodak.com/content/products-brochures/Film/LAD-for-KODAK-VISION-Color-Print-Film-H-61b.pdf)):
  - a negative's mid-grey (LAD) patch prints to Status A 1.09 R / 1.06 G / 1.03 B;
  - that is a neutral of 1.0 visual density.
- **Printer point** ([reference](https://en.wikipedia.org/wiki/Printer_point); Kodak
  [H-61f](https://www.kodak.com/content/products-brochures/Film/LAD-for-Duplicate-Negatives-H61f.pdf)):
  one point = 0.025 log₁₀ exposure, and 12 points = 1 stop.
- **System contrast:** print gamma is about 2.6 against a negative's about 0.6 (American
  Cinematographer, 2005).
- **Vision3 250D data sheet** (H-1-5207): parallel curves, straight from about −3 to +6 stops.
  It is already summarised in `docs/film-look-development/vision3-250d-character-guide.md`.
- **Density-domain printing as established practice:**
  - Cineon and ADX printing-density encodings;
  - electronic colour analysers that integrate a frame to grey
    ([Kodak H-61](https://www.kodak.com/content/products-brochures/Film/Set-Up-an-Electronic-Color-Analyzer-and-Printing-Control-H-61.pdf)).

## Approaches

| | Approach | Trade-off | Outcome |
|---|---|---|---|
| A | Density-domain model from Kodak data: invert to negative density, then printer lights, 2383 per-layer curves, cross-talk matrix, projection | Our own code, licence-clean, cheap. Approximate where the film output has clipped toes or shoulders. | **Chosen** |
| B | Full spectral pipeline (spektrafilm) | Most physically complete, but GPL/CC BY-SA cannot ship, and spectral per-pixel rendering is too heavy (already rejected in the roadmap) | Offline comparison only |
| C | Retune today's `print_v2` | Cheapest, but timing can't behave like real timing; still a positive-domain adjustment | Rejected |

**Reuse decision:**
- Reuse the existing `CharacteristicCurve` and `curve_eval` for the curve shapes where they fit.
- Reuse the existing solver/renderer plan plumbing (`PrintFinishPlan`, `print_pipeline` switch).
- Reuse the scan-baseline estimator's frame-statistics approach as the starting point for Auto
  timing, if it fits.
- Nothing novel is proposed as a solver. Auto timing is the standard integrate-to-grey analyser,
  with suppression of large single-colour areas ("subject failure").

## Design

### Pipeline switch

- `kodak_2383.yaml` sets `print_pipeline: print_density_v1`.
- `apply_print_finish` dispatches:
  - `print_density_v1` → the new model;
  - `print_v2` and legacy → the current code, unchanged.

### Input: from film output to negative density

**What I found when reading the code:** the film stage has no per-channel negative density to
tap. `apply_film_tone_response` (renderer.cpp:1469) applies the stock's characteristic curve to
**luminance** in perceptual tone. It keeps chroma through an RGB scale, with optional per-channel
crossover ratios. Colour stages follow in the positive domain.

So the print stage reconstructs exposure:

1. For each pixel, take luminance and invert the **negative stock's own** curve (`curve_eval` is
   monotonic) to recover log exposure.
   - This needs the camera stock's `CharacteristicCurve`, its scene anchor and its tone strength
     added to the print plan. The solver has them.
2. Recover per-channel log exposure from the channel's ratio to luminance:
   `logE_c = logE_Y + log10(v_c / Y)`. This keeps the stock's colour and crossover.
3. Turn that into a reference negative density per channel:
   `D_neg,c = D0_c + γ_neg · logE_c`.
   - γ_neg is about 0.6, the ECN-2 camera-negative slope.
   - D0 is set so that the stock's mid-grey sits at the negative's LAD.
   - The orange mask is folded in, so it cancels against the printer's balance. It is not
     modelled as a visible cast.

The inversion is approximate where the film output was clipped or had colour stages applied
after the tone curve. It runs on whatever reaches the print stage. If the user also applied a
scan, the inversion is knowingly approximate; that case is allowed, not corrected.

### Printing

- Print exposure per channel:
  `logH_c = −D_neg,c + timing_c`, where
  `timing_c = auto_c + 0.025 · (density_points + light_points_c + default_points_c)`.
- **Auto timing** (off by default since the RAW review on 2026-12-05: the RAW placement has
  already exposed the frame, and grey-world timing pulled scene colour, turning a green garden
  magenta): measures the frame's integrated negative density, weighted
  toward the centre and with saturated, dominant colour areas damped. It sets `auto_c` so that the
  result prints at 2383's LAD (Status A 1.09/1.06/1.03). With Auto off, `auto_c` is a fixed
  value that prints the stock's own mid-grey at LAD.
- **2383 curves:** per-layer Status A D–log H curves, digitised from H-1-2383t and stored as
  sampled tables in `kodak_2383.yaml` (about 20–30 points per layer, interpolated
  monotonically). They are not fitted to the generic `CharacteristicCurve` unless that fit is
  shown to be close; the builder checks the fit and records it.
- **Contrast:** scales print slope about LAD by ±15% at the slider ends. It is a trim, not a
  free gamma.
- **Paper black:** reshapes the toe's approach to D-max, bounded. Negative values go deeper.
  Positive values give a softer, still-true black: the curve still reaches its D-max, it gets
  there later. It never adds a floor.

### Dye cross-talk and projection

- **Cross-talk:** a 3×3 matrix from Status A densities to analytical (display) densities,
  computed offline from H-1-2383t's spectral dye density curves and a projector lamp/display
  primaries assumption. It is stored in the YAML, with the script that made it in `tools/`.
- **Projection:**
  - transmittance `T_c = 10^−(D_c − Dmin_c)`, relative to clear print base;
  - converted to display linear through a view transform, so that a LAD grey (visual density
    1.0) lands at the engine's mid-grey;
  - print D-max is compressed into the display range with a smooth toe, not clipped. The
    builder picks the exact view transform and documents it.

### Strength

`print_strength` blends between the input and the print result in perceptual tone, matching the
existing convention. 0 is exact identity.

### Default timing

`kodak_2383.yaml` stores `default_timing: {density, c, m, y}` in printer points.

- On choosing the stock, the controller writes these into the sliders, and Reset returns to them.
- The values are found by tuning on Vision3 250D renders toward the Hollywood look: warm
  highlights, golden skin, dense slightly cool blacks.
- Neutral is reached by moving the lights to zero.

### Print tab (UI)

```
Print
  [ Kodak Vision 2383 ▾ ]
  Strength
  Auto timing                 [ on ]
  Density        Darker ── Lighter   (printer points)
  Contrast       Soft ── Hard
  Paper black    Deep ── Softer
  Color head
    Cyan / Magenta / Yellow          (printer points; zero marked)
```

- **Slider ranges** (my call):
  - Density: ±24 points (±2 stops).
  - Each light: ±12 points.
- **Display:** show values as points.
- **Tips:** one or two short sentences each.
- **Stocks on `print_v2`:** the tab shows the old controls and hides Auto timing and Density.
- **Slide and B&W films (user decision):** the Print tab is disabled when the camera stock is not
  a colour negative.
  - The UI uses the catalog group, and greys out the card and controls with a one-line note:
    "Print films print from colour negatives."
  - The engine also skips the print stage for those stocks. A saved edit that combines one with a
    print stock keeps its print value, but renders without it.
  - "No film" counts as not a negative, so the Print tab is disabled for it too.

### Paper finish (Texture)

- **Control:** Texture gains a "Paper finish" choice: None (default) or Matte.
- **What Matte does:**
  - a lower maximum black, shaped through a toe;
  - gentler contrast;
  - slightly muted colour.
  It carries over the authored intent of `editorial_matte.yaml`.
- **Where it runs:** after the print stage and before post-film colour.
- **Profile removal:** `editorial_matte.yaml` is deleted from `profiles/print_stocks`.
- **Saved edits:** an edit that chose `editorial_matte` as its print stock is migrated on load to
  print None plus Paper finish Matte.

## Verification

- **Tests:** throwing checks in `cpp_engine/tests/test_core.cpp`, written first and seen to fail.
  - **Identity:** strength 0 → exact input; stocks on `print_v2` unchanged byte for byte.
  - **Neutral ramp through Vision3 250D + 2383** (Auto timing off, neutral lights):
    - mid-grey prints at LAD within tolerance;
    - system slope near mid-grey lands in the range a negative-plus-print chain gives;
    - blacks reach the print's D-max mapping without any floor.
  - **Timing moves colour non-uniformly:**
    - +M points darkens green more in the midtones than in highlights compressed by the
      shoulder;
    - +density darkens overall;
    - 12 points shifts mid-grey by about one stop of print exposure.
  - **Auto timing:** two exposures of one scene, 1 stop apart, time to near the same mid-grey.
  - **Paper black and Matte:** black stays the darkest value; no lift of true zero beyond the
    stated D-max mapping.
- **Probe:** run `tools/stock_character_probe.py` through `research_storage.py`, giving a neutral
  ramp and a colour atlas for 250D + 2383 at neutral and at default timing.
- **Offline comparison:** spektrafilm renders the same 250D patches through its 2383 path, in an
  isolated research venv. Compare direction only: slope, the colour shifts of timing, and
  saturation.
- **Renders:** the same RAWs as before, at default timing, at neutral, and with Auto timing off.
  Ask the user before running them.
- **Goldens:** list any that use 2383 or editorial_matte, and report drift. Never rebaseline.

## Calls I Made (for review)

- Saved edits using 2383 change look; no versioned fallback to the old model.
- Slider ranges: Density ±24 points, lights ±12 points.
- Strength blends in perceptual tone.
- Scan plus print is allowed, with an approximate inversion. No warning in the UI.
- 2383 curves are stored as sampled tables rather than forced into `CharacteristicCurve`.
- Editorial Matte edits migrate to Paper finish Matte.
- For developed TIFF input, where the stock curve is applied only partly (`tone_response_strength`
  below 1), the inversion uses the same effective blend, so the recovered exposure matches what
  the film stage actually did.
- 2383's separate print-grain overlay is dropped. Print grain at projection size is negligible
  beside the negative's grain.

## Left To The Builder

- The exact view transform from print density to display.
- The cross-talk derivation, as long as it is documented and reproducible.
- The Auto timing weighting details.
- The table sampling density.
- Code structure, including whether the new model lives in its own source file. It should,
  given that renderer.cpp is already large.
