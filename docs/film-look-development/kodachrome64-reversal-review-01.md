# Kodachrome 64 Reversal Review 01

Date: 2026-12-13. Branch: `feat/reversal-pipeline`.

## What Was Compared

- **Reference:** 100 Kodachrome scans from Wikimedia Commons, chosen with balanced subjects from the
  369-item [register](kodachrome64-reference-register.json) and measured into
  [kodachrome64-reference-metrics.json](kodachrome64-reference-metrics.json) by
  `tools/reversal_reference_metrics.py`.
- **Renders:** the 19-photo review set (portraits, red food board, flowers, skylines, cars). Each is a
  preview JPEG made with `dfee_bespoke_portra800` on the desktop path: filmic_v5, analysis v2, Auto scan,
  as-shot placement.
- **Rounds:**
  - **before:** the earlier K64 path, which ran through the negative stage with no `reversal_density`;
  - **r0:** the reversal stage with the old authored colour;
  - **r1:** the reversal stage with the authored colour refitted.

## Limits

The corpus is web scans of slides from many decades. Most were flared, muted or re-balanced during
scanning, and trains and streets are over-represented. A delta against it shows a direction to check.
It is not an error to drive to zero. Matching its shadow depth would need a fog lift, and that is
ruled out. Nothing here is a claim of accuracy.

## Family Metrics (OKLCH medians)

| Metric | Corpus | Before | r0 | r1 |
|---|---|---|---|---|
| Red C | 0.038 | 0.067 | 0.083 | 0.076 |
| Red L | 0.526 | 0.306 | 0.323 | 0.304 |
| Yellow C | 0.041 | 0.062 | 0.059 | 0.053 |
| Green C | 0.035 | 0.047 | 0.051 | 0.045 |
| Green L | 0.447 | 0.242 | 0.306 | 0.322 |
| Blue C | 0.044 | 0.037 | 0.036 | 0.033 |
| Skin C | 0.053 | 0.057 | 0.057 | 0.054 |
| Skin L | 0.616 | 0.712 | 0.709 | 0.703 |
| Earth C | 0.033 | 0.038 | 0.044 | 0.040 |
| Shadow depth L (darkest 5%) | 0.158 | 0.038 | 0.067 | 0.067 |
| Highlight C at L 0.75 / 0.80 / 0.85 / 0.90 | .036/.032/.028/.020 | .046/.048/.038/.026 | .043/.040/.033/.020 | .037/.036/.030/.018 |

Neutral casts stay within ±0.006 in a/b in every zone, in every round.

## Round 1 Change

The density stage's dye crosstalk now adds saturation, so the authored boosts were lowered:

- `hue_saturation_response.saturation_boost` from 1.20 to 1.05;
- the authored red: chroma from 0.128 to 0.064, depth from −0.078 to −0.052;
- the authored yellow: chroma from 0.096 to 0.064.

Red chroma stays about twice the corpus median. Most of that comes from the E-55 density curves, not
the authored layer. Kodachrome reds are meant to be dense, and the corpus is muted, so the curves were
not bent to close the gap.

## Failure Criteria From The Colour Guide (r1, judged by eye on the sheet)

- **Red folds stay dark:** they do. Cloth on car_b and portrait_street stays crimson, not orange.
- **Greens restrained:** they are. The foliage is deep without turning olive.
- **Blues not all aqua:** they aren't. The skies on skyline_b, c and d are deep blue.
- **Skin quiet:** it is. Skin chroma matches the corpus, and the lightness sits higher because the
  subjects are lit portraits.
- **No milky shadows:** there are none. Blacks stay deep, and the shadow depth is lower than the
  corpus's on purpose.
- **Held:** several frames, such as skyline_d and portrait_street, render dark at as-shot exposure.
  That is slide latitude, and Film exposure covers it. It is not a colour defect.

## Evidence

The sheets are regenerable and were not committed: `test-outputs/k64-review/_sheet_before.jpg`,
`_sheet_r0.jpg` and `_sheet_r1.jpg`. The engine suite (`dfee_tests`) passed after r1.
