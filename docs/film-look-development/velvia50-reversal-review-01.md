# Velvia 50 reversal review 01 (2026-12-14)

Colour fit of `profiles/stocks/velvia_50.yaml` on the 19-photo review set, after the reversal
density block from the RVP 50 bulletin (`velvia50-reversal-data.md`). The target is
`docs/scene-to-film/velvia50-color-character-guide.md`.

## What was compared

- **Renders.** `test-outputs/k64-review/render.sh` (filmic_v5, analysis v2, scan auto) on the
  19 RAWs. Each frame sits next to the Velvia 100 render of the same frame (Velvia 100 review
  01). Velvia 50 must read cooler-saturated than that render, not warmer.
- **Metrics.** `tools/reversal_reference_metrics.py measure` (OKLCH family c50, casts,
  highlight chroma, shadow depth), against the Openverse Velvia 50 corpus
  (`velvia50-reference-metrics.json`).
- **Limits.**
  - The review RAWs are digital captures developed through the film model, not Velvia 50
    scans.
  - The corpus is scanned and edited by many people.
  - The numbers show direction relative to Velvia 100, not accuracy. No parity claim is made.

## Rounds (median c50 over the review set)

| Round | hue_chroma_gain (and other changes) | red | orange | yellow | green | blue | skin | flags |
|---|---|---|---|---|---|---|---|---|
| r0 | old profile: green 0.11, blue 0.05, yellow 0.07, red 0.09, orange 0.06 | 0.087 | 0.106 | 0.045 | 0.057 | 0.045 | 0.058 | 26 |
| r1 (kept) | green 0.18, blue 0.20, cyan 0.15, yellow 0.15, red 0.02, orange −0.08 | 0.077 | 0.126 | 0.044 | 0.062 | 0.050 | 0.057 | 11 |
| r2 | as r1, orange −0.15, red-orange compression 0.14 → 0.20 | 0.071 | 0.125 | 0.043 | 0.061 | 0.050 | 0.065 | 14 |

Velvia 100 renders: red 0.082, orange 0.106, yellow 0.054, green 0.059, blue 0.046, skin
0.062. The Velvia 50 corpus: red 0.037, orange 0.042, yellow 0.048, green 0.044, blue 0.051,
skin 0.065.

- **r0** was Velvia 100 with an extra warm push, the reverse of the corpus. Orange was at or
  above Velvia 100 on 8 photos, and blue, green or cyan below 0.95× on 10.
- **r1** moved the gains to the cool side. Greens and blues now sit above Velvia 100 on 18 of
  19 photos. Reds dropped below Velvia 100.
- **r2** cut orange harder. The cut bled into red (car_f's red sign fell to 0.74× Velvia 100)
  and raised skin, so the profile is back to r1.

**Kept values (r1).** `hue_chroma_gain`: green 0.18, blue 0.20, cyan 0.15, magenta 0.05,
yellow 0.15, red 0.02, orange −0.08. The rest of the profile is unchanged.

**r1 other figures.**
- **Casts.** Mid a +0.0032, b +0.0029. Highlights b +0.0074, the same as Velvia 100's renders.
- **Highlight chroma at L 0.75.** 0.041 (Velvia 100 0.037).
- **Shadow depth.** 0.058 (Velvia 100 0.056, corpus 0.153). The renders are denser than the
  scans, as with the other slides. No lift was added, by rule (no milky shadows).

## Remaining flags and rulings

- **Yellows (C8): car_a, car_c, car_d, car_e, flowers_a, red_food_board, skyline_a.** These
  are mostly sector-boundary effects. Over all warm-yellow pixels (hue 50–115°, C > 0.06),
  Velvia 50 is within about 6% of Velvia 100's chroma and slightly warmer:
  - car_e: hue 65.6° against 66.9°, C 0.091 against 0.097;
  - flowers_c: C 0.097 against 0.101.

  The yellows are also darker (L 0.42 against 0.45 on car_e). That comes from the data: the
  RVP 50 yellow dye absorbs more green (crosstalk 0.153 against Velvia 100's 0.044). Yellows
  therefore render deeper and more ochre. Reviewers describe Velvia 50's yellows as "warmer"
  than Velvia 100's. Accepted.
- **portrait_indoor, orange 0.126 against Velvia 100's 0.112 (C5).** The same cause, in
  tungsten-warm skin and walls: yellow-orange pixels move warmer. A harder orange cut (r2)
  bled into red. Accepted.
- **portrait_window, orange 0.030 against 0.027 (C5).** Marginal. Accepted.
- **portrait_market, skin c50 0.070 above red c90 0.066 (C6).** Marginal. Rockwell's "way too
  red" skin points the same way. Accepted.
- **car_c, blue 0.041 against 0.95 × 0.044 (C3).** A small blue patch behind an orange car.
  Accepted.

## Old test

`test_negative_stage_latitude` now fails, at "a slide's short latitude limits how far the scan
lifts it".
- **Why.** It used `velvia_50` as its example of a slide without datasheet tables. A slide on
  the reversal stage is not printed back: `recentre_ref_ev` is 0, as the test "a slide is not
  printed back" asserts.
- **Consequence.** No colour-reversal stock is left on the old path.
- **Not changed.** By instruction, old tests do not bind new profiles, and the failure is
  reported rather than rebaselined.
- **Verification.** It throws and stops the suite. The rest of `dfee_tests` was verified in a
  local run with that one line disabled: all other tests passed, including the six-stock
  reversal checks.

## Evidence

The sheets are regenerable and stay local: `test-outputs/v50-review-{r0,r1,r2}`. The r1
side-by-side (Velvia 50 | Velvia 100) is `test-outputs/v50-review-r1/_sheet_r1.jpg`.
