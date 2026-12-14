# Kodachrome 25 reversal review 01 (2026-12-14)

Colour fit of `profiles/stocks/kodachrome_25.yaml` on the 19-photo review set, after the
reversal density block from Kodak E-55 (`kodachrome25-reversal-data.md`). The target is
`docs/scene-to-film/kodachrome25-color-character-guide.md`.

## What was compared

- **Renders.** `test-outputs/k64-review/render.sh` (filmic_v5, analysis v2, scan auto) on the
  19 RAWs. Each frame sits next to a fresh Kodachrome 64 render of the same frame, made with
  the same build.
- **Metrics.** `tools/reversal_reference_metrics.py measure` (OKLCH family c50, casts,
  highlight chroma, shadow depth), against the Kodachrome 25 corpus
  (`kodachrome25-reference-metrics.json`, 76 scans).
- **Limits.**
  - The review RAWs are digital captures developed through the film model, not Kodachrome 25
    scans.
  - The corpus is small, scanned and edited by many people, and made from aged slides.
  - The numbers show direction relative to Kodachrome 64, not accuracy. No parity claim is
    made.

## Rounds (median c50 over the review set)

| Round | hue_chroma_gain | red | orange | yellow | green | blue | skin | flags |
|---|---|---|---|---|---|---|---|---|
| r0 | K64's: red 0.14, orange 0.03, blue 0.08, green −0.05 | 0.076 | 0.027 | 0.054 | 0.045 | 0.033 | 0.054 | 1 |
| r1 | red 0.20, blue 0.15, green 0.00 | 0.079 | 0.027 | 0.055 | 0.047 | 0.034 | 0.056 | 3 |
| r2 (kept) | red 0.26, blue 0.22, green 0.04 | 0.081 | 0.027 | 0.057 | 0.048 | 0.035 | 0.056 | 4 |

Kodachrome 64 renders: red 0.076, orange 0.028, yellow 0.053, green 0.045, blue 0.033, skin
0.054.

- **r0** rendered almost exactly as Kodachrome 64. The dyes are the same, and auto scan
  cancels the 0.41 log H speed difference. Only the finer grain set the two apart.
- **r1** followed the corpus direction (richer reds, blues and greens). The medians moved
  3–4%, which is too little to see.
- **r2** doubled the step. Red, green and blue now sit 6–7% above K64's renders. On real red
  subjects, red c50 is:
  - portrait_street 0.084 against 0.078;
  - red_food_board 0.113 against 0.107;
  - flowers_b 0.120 against 0.111;
  - car_a 0.107 against 0.110.

  Skies gain the same way: skyline_b blue 0.066 against 0.060, flowers_c 0.119 against
  0.109. Side by side at 520 px, r2 reads a touch richer in reds and skies and nothing goes
  neon. Rounds stopped here. Pushing further would go past what the conflicting sources
  support.

**Kept values (r2).** `hue_chroma_gain`: red 0.26, orange 0.03, blue 0.22, green 0.04. The rest
of the profile is Kodachrome 64's, apart from the density block and the grain.

**r2 other figures.**
- **Casts.** Mid a +0.0031, b +0.0027. Highlights a +0.0038, b +0.0054.
- **Highlight chroma at L 0.75.** 0.041 (K64 0.037, corpus 0.040).
- **Shadow depth.** 0.070 (K64 0.067, corpus 0.148). The renders are denser than the scans,
  as with the other slides. No lift was added, by rule (no milky shadows).

## Remaining flags and rulings

- **C5 car_e and car_f: red L above K64's.** Red covers 1.3% and 1.9% of these frames, made
  up of sign edges and small details. The extra gain pulls lighter edge pixels from orange
  into the red family (car_f's red share rose from 1.2% to 1.9%), which raises the family
  median L. The real red subjects keep their lightness within 0.005 of K64's (car_a 0.410 r1
  against 0.405, red_food_board 0.339 against 0.335). Accepted as a sector-boundary effect.
- **C4 car_f: red 0.114 against 0.088 (1.30×).** The same 1.9% of edge pixels. The sign
  itself reads as K64's at review size. Accepted.
- **C4 car_c: orange 0.134 against 0.099.** Orange is about 5% of this frame, and its median
  is unstable across rounds: r0 0.043, r1 0.131, r2 0.134, against K64's 0.099. The beetle
  looks the same in all rounds. Accepted.
- **Car_a red 0.107 against 0.110 (0.97×).** Within criterion 3.

## Not changed

- The tone curve, crossover casts and compression are K64's. The data gives no reason to
  change them: K25's mid-scale slope is within 5% of K64's.
- The corpus shows darker reds (L50 0.41 against 0.53). That was not authored. The difference
  is partly subject mix in a small corpus, and the reversal density already renders reds
  dense.
