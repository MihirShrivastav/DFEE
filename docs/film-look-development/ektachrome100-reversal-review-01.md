# Ektachrome E100 reversal review 01 (2026-12-14)

Colour fit of `profiles/stocks/ektachrome_100.yaml` on the 19-photo review set, after the
reversal density block from E-4000 (`ektachrome100-reversal-data.md`). The target is
`docs/scene-to-film/ektachrome100-color-character-guide.md`.

## What was compared

- **Renders.** `test-outputs/k64-review/render.sh` (filmic_v5, analysis v2, scan auto) on the
  19 RAWs. Each frame sits next to a fresh Provia 100F render of the same frame, from the same
  build.
- **Metrics.** `tools/reversal_reference_metrics.py measure` against both E100 corpora: Openverse
  (246 scans) and Lomography (111 scans, 56 photographers).
- **Limits.**
  - The review RAWs are digital captures developed through the film model, not E100 scans.
  - The corpora are scanned and edited by many people.
  - The numbers show direction relative to Provia, not accuracy. No parity claim is made.

## Rounds (median c50 over the review set, ratio to the Provia renders)

| Round | Changes | red | yellow | green | cyan | blue | skin | hl chroma L0.75 | flags |
|---|---|---|---|---|---|---|---|---|---|
| r0 | old profile: red 0.08, magenta 0.06, orange 0.04 | 1.01 | 1.04 | 0.88 | 1.04 | 1.11 | 1.09 | 0.032 (=) | 17 |
| r1 | orange −0.10, yellow −0.05, cyan −0.05, blue 0.12; highlight_cast_b 0.01 → 0 | 1.15 | 0.71 | 0.84 | 1.00 | 1.23 | 1.00 | 0.038 | 15 |
| r2 | as r1, yellow 0, midtone_bias_lab b −0.15 | 1.16 | 0.72 | 0.86 | 1.01 | 1.24 | 1.00 | 0.038 | 13 |
| r3 | as r1, yellow +0.06, midtone bias reverted | 1.17 | 0.74 | 0.89 | 1.01 | 1.23 | 1.01 | 0.038 | 14 |
| r4 (kept) | as r3, blue 0.07 | 1.17 | 0.74 | 0.89 | 1.01 | 1.19 | 1.01 | 0.036 | 13 |

Provia renders' highlight chroma at L 0.75 is 0.032.

- **r0** was a warm E100. Skin was 9–21% above Provia on the portraits, and the orange Beetle
  and the red shirt (portrait_street) leaned orange.
- **r1** moved it to the cool side. Skin matches Provia, and blues are 23% deeper. The orange
  cut spilled into yellow (0.71×).
- **r2.** The cool midtone bias changed nothing measurable (mid b +0.0028 before and after).
  It is scaled to zero on this render path, so r3 reverted it rather than leave a dead edit.
  Setting yellow back to 0 barely moved yellow, because the drop comes from the neighbouring
  orange cut.
- **r3** offset the spill with yellow +0.06. Per-photo yellows are back within range on all
  but three frames.
- **r4** lowered blue from 0.12 to 0.07. The stronger gain was lifting bright sky highlights
  above Provia's; r4 still keeps blues 19% deeper.

**Kept values (r4).**
- `hue_chroma_gain`: red 0.08, magenta 0.06, orange −0.10, yellow 0.06, cyan −0.05, blue 0.07.
- `crossover.highlight_cast_b`: 0.0.

**r4 other figures.**
- **Casts.** Mid a +0.0005, b +0.0028 (Provia +0.0013, +0.0030). Highlights b +0.0056 (Provia
  +0.0079).
- **Highlight chroma.** At L 0.85 it is 0.020, against Provia's 0.025.
- **Shadow depth.** 0.056 (Provia 0.066). The renders are denser than the scans, as with the
  other slides, and no lift was added.

Side by side at 520 px:
- skies and cornflowers are deeper blue;
- the green wall in portrait_market is a truer green, where Provia's leans teal;
- skin and the Beetle are close to Provia's.

## Remaining flags and rulings

- **C7, highlight chroma at L 0.75: flowers_b, portrait_indoor, red_food_board and skylines
  b, c, d.** These are sky and bright saturated petals, where the deeper-blue goal and the
  clean-highlight goal pull against each other. Nearer white (L 0.85) E100 is cleaner than
  Provia, and highlight b is cooler. Accepted. Lowering blue further would lose the blue
  signature.
- **C1, neutrals warmer than Provia: portrait_street, skyline_c.** The differences are
  0.004–0.005 in b, and both frames are cool overall (b −0.012 and −0.001). The cast-shifting
  field available (`midtone_bias_lab`) does not act on this path, and the corpora show no
  mid cast at all. Accepted. Making E100 measurably cooler than Provia in neutrals would need
  a new control, which is out of scope here.
- **C5 and C8, car_c: yellow 1.41×, red 0.80×.** The orange Beetle sits on the
  red/orange/yellow sector boundary, so its family split moves between rounds. It looks the
  same as Provia's at review size. Accepted.
- **C5, car_a 1.03× and car_d 0.83×; C6, portrait_indoor skin 1.08×.** All are within 0.02 of
  the bounds. Accepted.
