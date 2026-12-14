# Provia 100F reversal review 01 (2026-12-14)

Colour fit of `profiles/stocks/provia_100f.yaml` on the 19-photo review set, after the
reversal density block from 163AR0129B (`provia100f-reversal-data.md`). The target is
described in `docs/scene-to-film/provia100f-color-character-guide.md`.

## What was compared

- Renders: `test-outputs/k64-review/render.sh` (filmic_v5, analysis v2, scan auto) on the
  19 RAWs, Provia next to the Velvia 100 render of the same frame.
- Metrics: `tools/reversal_reference_metrics.py measure` (OKLCH family c50, casts, shadow
  depth), scored against the Openverse Provia corpus (`provia100f-reference-metrics.json`)
  and the locally measured Darkroom gallery (26 daylight frames, not committed).
- Limits: the review RAWs are digital captures developed through the film model. They are
  not Provia scans. The corpus is scanned and edited by many people. The numbers show
  direction relative to Velvia, not accuracy. No parity claim is made.

## Rounds (median c50 over the review set)

| Round | Change | red | orange | green | skin | flags |
|---|---|---|---|---|---|---|
| r0 | density block only | 0.059 | 0.093 | 0.049 | 0.053 | greens muted on 6 photos, skin and cast flags |
| r1 | green +0.22, orange −0.15, r-o compression 0.26, y-g muting 0.04 | 0.056 | 0.025 | 0.057 | 0.048 | 6 |
| r2 | green +0.28, orange −0.08, compression 0.30 | 0.057 | 0.027 | 0.059 | 0.050 | 4 |
| r3 | orange −0.03, compression 0.26 (kept) | 0.058 | 0.030 | 0.059 | 0.052 | 4 |

References: Openverse red 0.037, orange 0.029, green 0.045, skin 0.060. Darkroom daylight
red 0.039, orange 0.049, green 0.042, skin 0.059. Velvia corpus red 0.052, orange 0.092,
green 0.036, skin 0.067.

The r1 orange cut overshot into skin because the orange and skin hues overlap. r2 and r3
walk it back. r3 keeps the r2 greens and returns some warmth to skin and orange subjects.

Kept values (r3):

- `hue_saturation_response.red_orange_midtone_compression: 0.26`
- `hue_saturation_response.yellow_green_muting: 0.04`
- `hue_chroma_gain`: blue 0.04, green 0.28, orange −0.03

r3 other figures: yellow 0.046, cyan 0.045, blue 0.033. Mid cast a +0.0013, b +0.0030,
highlight b +0.0079. Shadow depth 0.066 (Velvia 0.056, corpus 0.130). The renders are
denser than the scanned corpus. No lift was added, by rule (no milky shadows).

## Remaining flags and rulings

- car_b, green below 0.85× Velvia: dark, shaded foliage. Accepted. Provia is meant to sit
  below Velvia there.
- car_c, red at Velvia level: marginal (0.056 vs 0.054), on an orange Beetle. Accepted.
- car_f, mid cast b −0.017 vs Velvia −0.009: a dusk sky the metric reads as neutral. It has
  been present since r0, so it comes from the data and the scene, not the fit. Accepted.
- portrait_market, skin c50 at red c90: marginal (0.053 vs 0.052). Accepted.

## Evidence

The sheets are regenerable and stay local: `test-outputs/provia-review-{r0,r1,r2,r3,velvia}`,
r3 side-by-side `test-outputs/provia-review-r3/_sheet_r3.jpg`. Old golden and render tests
were not used as a gate (new profile). `dfee_tests` Release passed after the fit.
