# Velvia 100 Reversal Review 01

Date: 2026-12-13. Branch: `feat/velvia100-profile`.

## What Was Compared

- **Reference:** 400 Velvia 100 web scans in
  [velvia100-reference-metrics.json](velvia100-reference-metrics.json), from the 691-item
  [register](velvia100-reference-register.json). The register holds 19 Commons files and 672
  Creative Commons Flickr photos found through Openverse. Cross-processed, Velvia 100F, Velvia 50,
  other-film, expired, damaged and digitally emulated frames were excluded. The sample is subject-balanced, with
  landscapes capped at 40%.
- **Renders:** the 19-photo review set, as preview JPEGs from `dfee_bespoke_portra800` on the
  desktop path: filmic_v5, analysis v2, Auto scan, as-shot placement.
- **Rounds:**
  - **before:** the earlier path, the negative stage with no `reversal_density`.
  - **r0:** the reversal stage from AF3-202E, with the old authored colour.
  - **r1:** red and green chroma gain trimmed, and yellow-green muting raised.

## Limits

The corpus is flared, re-balanced web scans from many scanners. Its deltas are directions, not
targets. In particular:
- **Shadow depth:** matching it would need a fog lift, which is ruled out.
- **Red and green chroma:** these stay above the corpus because the density curves carry them.

Nothing here is a claim of accuracy.

## Family Metrics (OKLCH medians)

| Metric | Corpus | Before | r0 | r1 |
|---|---|---|---|---|
| Red C | 0.052 | 0.077 | 0.085 | 0.082 |
| Red L | 0.386 | 0.244 | 0.244 | 0.261 |
| Orange C | 0.092 | 0.131 | 0.110 | 0.106 |
| Yellow C | 0.049 | 0.059 | 0.050 | 0.054 |
| Green C | 0.036 | 0.051 | 0.062 | 0.059 |
| Green L | 0.531 | 0.284 | 0.324 | 0.324 |
| Blue C | 0.048 | 0.043 | 0.046 | 0.046 |
| Blue L | 0.517 | 0.235 | 0.328 | 0.328 |
| Skin C | 0.067 | 0.060 | 0.061 | 0.062 |
| Skin L | 0.626 | 0.662 | 0.636 | 0.621 |
| Earth C | 0.040 | 0.041 | 0.045 | 0.045 |
| Shadow depth L (darkest 5%) | 0.134 | 0.042 | 0.056 | 0.056 |
| Neutral share | 0.181 | 0.292 | 0.281 | 0.287 |

Neutral casts stay within 0.007 in a and b in every zone, in every round.

**What the reversal stage changed:**
- **Blues and greens open up:** blue L went from 0.235 to 0.328, and green L from 0.284 to 0.324.
- **Yellow and orange chroma came down to near the corpus.**
- **Red and green chroma went up.**

## Round 1 Change

| Setting | Before | After |
|---|---|---|
| `hue_chroma_gain.red` | 0.10 | 0.02 |
| `hue_chroma_gain.green` | 0.12 | 0.02 |
| `hue_saturation_response.yellow_green_muting` | 0.04 | 0.08 |

`saturation_boost` (1.55) is shared with Velvia 50 under a plan constraint, which a `test_core`
assertion also states. That assertion is a bare `assert()`, so it is compiled out of Release
builds. The value was left alone.

The effect was small (red C 0.085 → 0.082, green C 0.062 → 0.059). As with Kodachrome 64, most of
the chroma comes from the data-sheet density stage. Further cuts would flatten the slide rather
than move it toward Velvia, so the fit stopped at r1.

## Failure Criteria From The Colour Guide (r1)

1. **Neutrals:** pass. The mid cast is a 0.004 / b 0.003, and clear film and whites are neutral.
2. **Blacks:** pass. They are deep, not lifted (shadow L 0.056), and do not go green or cyan.
3. **Reds:** pass. They run crimson to scarlet, and the folds hold on car_a, car_b,
   portrait_street and red_food_board.
4. **Yellows:** pass. car_e is golden and flowers_c clean, not ochre.
5. **Greens:** pass. Foliage varies on car_d and flowers_a/b. The grass in flowers_d leans a
   little yellow-green, but is not neon.
6. **Skies:** pass. skyline_b, c and d are deep blue, not cyan, not purple and not posterised.
7. **Skin:** pass. portrait_market is quiet, portrait_street mildly pink, and skin C 0.062 sits
   below red C 0.082.
8. **Violets:** pass. flowers_d stays violet, distinct from blue.
9. **Separation:** pass. Neighbouring families stay separated. It does not read as Provia with
   more saturation.

## Evidence

The sheets are regenerable and were not committed:
- `test-outputs/velvia100-research/_sheet_before.jpg`
- `test-outputs/velvia100-research/_sheet_r0.jpg`
- `test-outputs/velvia100-research/_sheet_r1.jpg`

`dfee_tests` passed after r1.
