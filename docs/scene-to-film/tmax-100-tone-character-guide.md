# Kodak T-Max 100 Tone Character Guide

Status: appearance goals and failure criteria for `tmax_100` on the black-and-white negative
stage (2026-12). The sources are Kodak's F-4016 data sheet, a very small set of measured web
scans (Commons), and the stage's design. This guide does not measure the film and makes no
claim of accuracy.

## The Intended Character

T-Max 100 is Kodak's fine-grain tabular film. A T-Max render should read as a print from a
normally developed negative:
- a real black, reached through a short, clean toe rather than a clipped floor;
- a moderate mid-scale at normal development, close to Tri-X's;
- a long straight line that keeps steepening into the highlights: no shoulder within the
  printed data, so highlights separate where Tri-X's compress;
- fine, quiet grain (diffuse rms granularity 8, against Tri-X's 17);
- blue-sensitive panchromatic greys, very close to Tri-X's: skies print light, while reds and
  foliage print darker than a luminance conversion would make them.

The contrast with Tri-X is at the top of the scale. Two stops over, a T-Max frame keeps its
highlight separation; a Tri-X frame compresses.

## Evidence And Limits

| Source | What it gives | Trust |
| --- | --- | --- |
| Kodak F-4016 (revised 6-18) | Characteristic curves (T-MAX developer 6/7/10/12 min; D-76 and T-MAX RS evidence), contrast-index chart, spectral sensitivity, push tables, rms granularity 8 | Manufacturer data; vector figures, traced |
| `docs/film-look-development/tmax-100-bw-negative-data.md` | Density block, push table (pulls derived), grey weights | Traced and derived; overlays checked |
| `docs/film-look-development/tmax_100-reference-metrics.json` | Tone metrics of 13 Commons files: 11 scans by one author and 2 grain test frames; no pushed scans | Too small and too narrow to be a target; directions only |

Limits:
- **The corpus is a shortfall.** The aim was 60 or more main scans and 10 or more pushed. On
  2026-12-20 Openverse refused every query (HTTP 429; its anonymous search limit of 10 a day
  was spent, Retry-After about 23 hours), and Lomography refused scripted access (Cloudflare
  403). Commons gave 13 eligible files. Eleven of them are one photographer's zoo and
  aquarium frames, and two are grain test frames (uniform fields) that carry no tone
  information. The corpus figures below drop those two and are context only.
- **Scans are not prints.** Web scans are usually levelled to fill 0–1. Their blacks are lifted
  and their whites reach paper white more often than a darkroom print's do.
- **The table ends early.** The traced grid stops at log H +0.30, about 4.6 stops above grey
  (Tri-X: 6.6). Scene values above that print at the row's end density (data note).

## Tone From The Data And The Corpus

Corpus figures are OKLab L, median over the 11 photographs with the inter-quartile range
where it is useful. The Tri-X corpus (107 main scans) is given beside them for scale.

- **Black depth.**
  - The 11 scans give black_p5 0.222 (Tri-X corpus 0.150). They are lifted, as levelled scans
    usually are.
  - The film's base + fog (0.243, a traced lower bound) prints as paper black through the
    scan's toe. A thin negative therefore prints black, never grey.
  - The toe is short: at 7.5 min the curve's gradient is already 0.53 four to two stops under
    grey, against Tri-X's 0.39. Shadows a few stops under grey separate more than Tri-X's,
    on the data.
  - The renders do not copy the scans' lifted blacks (see the anti-goals).
- **Highlight end.**
  - The 11 scans give hi_p99 0.979 and top_decile_sep 0.122 (Tri-X corpus 0.991 and 0.093).
  - The traced curves steepen with exposure instead of bending over. At 7.5 min the gradient
    goes from 0.61 (log H −1.4 to −0.6) to 0.78 (−0.6 to −0.2) and 0.87 (−0.2 to +0.3). Over
    two to four stops above grey it is 0.82, against Tri-X's 0.61.
  - So a scene 2 stops over keeps, or gains, top-end separation. This is the expected
    difference from Tri-X.
- **Mid contrast.**
  - The 11 scans give mid_slope_25_75 0.658 (0.541–0.745); Tri-X corpus 0.795 (0.642–0.964).
    With one author, this is not a T-Max target.
  - The data's window gradient is 0.514 at 6 min, 0.592 at 7, 0.708 at 10 and 0.799 at 12.
    Normal (7.5 min) is about 0.61, and push +2 (12.25 min) about 0.81.
  - Over one stop each side of grey the normal curve's gradient is 0.59, against Tri-X's
    0.58: the curves predict nearly the same mid contrast for the two films.
- **Shadow detail.**
  - The 11 scans give shadow_gradient_energy 0.027 (Tri-X corpus 0.039).
  - Kodak's push text: "some loss in shadow detail, an increase in graininess, and an increase
    in contrast", excellent at 1 and 2 stops.
- **Skies, skin and reds.** The grey weights are R 0.175, G 0.389, B 0.437. Each row below is
  the change in EV against mid-grey, beside Tri-X and a Rec. 709 luminance conversion:

  | Patch (sRGB) | T-Max 100 | Tri-X 400 | Rec. 709 luminance |
  | --- | --- | --- | --- |
  | Saturated red (200, 30, 30) | −0.69 EV | −0.61 EV | −0.44 EV |
  | Light skin (224, 172, 140) | +1.17 EV | +1.18 EV | +1.39 EV |
  | Darker skin (141, 85, 60) | −0.83 EV | −0.81 EV | −0.53 EV |
  | Sky blue (110, 160, 220) | +1.40 EV | +1.41 EV | +0.90 EV |
  | Foliage (70, 110, 50) | −1.08 EV | −1.13 EV | −0.50 EV |

  So skies print about half a stop lighter than luminance, and skin, reds and foliage a
  quarter to half a stop darker. T-Max and Tri-X differ by under 0.1 EV on every patch: the
  two films are not told apart by their greys. A yellow or red filter is the photographer's
  correction, and it is not modelled.

## Failure Criteria

A T-Max render fails if any of these holds:

1. **Milky blacks.**
   - At Film exposure −2 or with Shadow lift, the darkest 1% of a frame lifts off black
     (black_p1 > 0.03) while the frame still has true shadows.
   - Underexposure must show as flat shadows going to black, not a grey veil.
2. **Push as a contrast slider.**
   - From Push 0 to +2, shadow separation (L p25 − p2) rises, or it rises as much as the
     mid/upper separation does.
   - A push must open the mid and upper scale and leave the shadows thin.
3. **Auto scan undoing push.** With Auto scan on, Push +2's mid separation (L p75 − p25) is not
   above Push 0's on the same frame.
4. **Digital black and white.**
   - Skies, skin and reds grade as a luminance conversion would (the table above, within
     0.1 EV).
   - Or the frame shows a generic S-curve: highlight separation that falls at Film exposure +2
     the way Tri-X's does. T-Max must hold it.
5. **Pull that does not flatten.** Push −2's mid separation is not below Push 0's.
6. **Grain loss or Tri-X grain.** The flat-area grain of the preview falls clearly below the
   old profile's at the same strength, or reaches Tri-X's. The grain values were not
   re-fitted.

## Implementation State

- `profiles/stocks/tmax_100.yaml` carries the `bw_negative_density` block and the derived grey
  weights. `characteristic_curve` and `tone_response` stay for older pipelines.
- Review record: `docs/film-look-development/tmax-100-bw-review-01.md`.
- Push +1 develops as normal, by Kodak's printed table. Pull times are derived. The
  engine renders −1 flatter than the chart target (0.795 against 0.857 of normal) and holds −2
  at its 0.75 × normal cap (data note, Push table).
