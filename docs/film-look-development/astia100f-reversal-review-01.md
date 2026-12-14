# Astia 100F reversal review 01 (2026-12-14)

Colour fit of `profiles/stocks/astia_100.yaml` on the 19-photo review set, after the
reversal density block from AF3-149E (`astia100f-reversal-data.md`). The target is
`docs/scene-to-film/astia100f-color-character-guide.md`.

## What was compared

- Renders: `test-outputs/k64-review/render.sh` (filmic_v5, analysis v2, scan auto) on the
  19 RAWs. Each Astia frame sits next to the fitted Provia 100F render of the same frame
  (review 01, r3), the stock Astia must read softer than.
- Metrics: `tools/reversal_reference_metrics.py measure` (OKLCH family c50, casts,
  highlight chroma, shadow depth), against the Openverse Astia corpus
  (`astia100f-reference-metrics.json`).
- Limits: the review RAWs are digital captures developed through the film model, not Astia
  scans. The corpus is scanned and edited by many people. The numbers show direction
  relative to Provia, not accuracy. No parity claim is made.

## Rounds (median over the review set)

| Round | Change | red | yellow | green | skin | hl chroma L0.75 | flags |
|---|---|---|---|---|---|---|---|
| r0 | density block, old authored palette | 0.059 | 0.038 | 0.048 | 0.046 | 0.029 | 10 |
| r1 | casts to near neutral, yellow-green muting 0.12 → 0.04, red-orange compression 0.38 → 0.30 (kept) | 0.064 | 0.030 | 0.049 | 0.048 | 0.024 | 2 |

Provia r3 renders: red 0.058, yellow 0.046, green 0.059, skin 0.052, highlight chroma 0.032.
Corpus: red 0.041, yellow 0.047, green 0.037, skin 0.057, highlight chroma 0.042.

**r0.** The old profile authored a warm cast: midtone b +1.0, highlight b +1.1, crossover
highlight b +0.06. This gave tinted highlights, and 8 photos had highlight chroma above
Provia's. Its yellow-green muting of 0.12 turned the yellow 2CV (car_e) olive: yellow
0.052 against Provia's 0.099.

**r1.** The casts were set to Provia's near-neutral values. Muting and compression were eased.
- **Highlights:** now creamier than Provia's on 18 of 19 photos.
- **car_e:** the 2CV is yellow again (0.086).
- **Greens:** stay below Provia.
- **Neutral casts:** mid a +0.0005, b +0.0029; highlights b +0.0073, the same as Provia r3.

The median yellow fell from r0 to r1 only because the set of photos with enough yellow to
count changed. Per photo, yellow rose wherever it was present.

Only one round was needed, so the remaining three were not used.

**Kept values (r1):**
- `color_response.midtone_bias_lab: [0.0, 0.0, 0.2]`
- `color_response.highlight_bias_lab: [0.15, 0.15, 0.4]`
- `crossover.highlight_cast_a: 0.01`, `highlight_cast_b: 0.02`
- `hue_saturation_response.red_orange_midtone_compression: 0.30`
- `hue_saturation_response.yellow_green_muting: 0.04`

**Unchanged:** `highlight_desaturation` 0.38 (the creamy highlights), `saturation_boost` 0.94
and `hue_chroma_gain.green` 0.03.

## Remaining flags and rulings

- **portrait_indoor, highlight chroma 0.050 against Provia's 0.049; skin c50 0.066 equal to red
  c90 0.066.** A warm, tungsten-lit portrait. Both flags are ties. Clearing them would mean
  cutting orange, which would pull skin further below the corpus (0.048 against 0.057).
  Accepted.
- **Red median 0.064, a touch above Provia's 0.058.** The corpus has Astia's red above Provia's
  too (0.041 against 0.037). It is not a failure criterion. Accepted.
- **Shadow depth 0.067 against the corpus 0.161.** The renders are denser than the scans, as
  with Provia. No lift was added, by rule (no milky shadows).

## Evidence

The sheets are regenerable and stay local: `test-outputs/astia-review-{r0,r1}`, with the
side-by-side `test-outputs/astia-review-r1/_sheet_r1.jpg` (Astia | Provia). The old golden
and render tests were not used as a gate (new profile). `dfee_tests` Release passed after
the fit.
