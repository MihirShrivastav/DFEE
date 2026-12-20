# Kodak Tri-X 400 Tone Character Guide

Status: appearance goals and failure criteria for `tri_x_400` on the black-and-white negative
stage (2026-12). The sources are Kodak's F-4017 data sheet, a measured set of web scans
(Openverse/Commons), and the stage's design. This guide does not measure the film and makes
no claim of accuracy.

## The Intended Character

Tri-X 400 is the classic fast cubic-grain film. A Tri-X render should read as a print from a
normally developed negative:
- a real black, reached through a toe rather than a clipped floor;
- a moderate, slightly soft mid-scale at normal development (Kodak aims at CI 0.56);
- highlights that gently compress where the negative's upper curve rolls off;
- visible, gritty grain in the mid-tones;
- blue-sensitive panchromatic greys: skies print light, while reds and foliage print darker
  than a luminance conversion would make them.

Push is part of its identity. At EI 1600 (Film exposure −2, Push +2) shadows go thin and
blocky, the mid and upper scale get punchier, and grain rises.

## Evidence And Limits

| Source | What it gives | Trust |
| --- | --- | --- |
| Kodak F-4017 (2016) | Characteristic curves (T-MAX developer 6/7/9/11 min; D-76 evidence), contrast-index chart, spectral sensitivity, push tables, rms granularity 17 | Manufacturer data; vector figures, traced |
| `docs/film-look-development/tri-x-400-bw-negative-data.md` | Density block, push table (pulls derived), grey weights | Traced and derived; overlays checked |
| `docs/film-look-development/tri_x_400-reference-metrics.json` | Tone metrics of 121 web scans (107 main, 4 pushed, 10 tagged as filtered) | Many scanners, many edits, auto-levelled scans; directions only |

Limits:
- **Few pushed scans.** Only 4 pushed scans were measured. The pushed aggregate is not used
  as a target.
- **No Lomography data.** It refused scripted access (Cloudflare 403) on 2026-12-20, so there
  is none.
- **Scans are not prints.** Web scans are usually levelled to fill 0–1. Their blacks are lifted
  and their whites reach paper white more often than a darkroom print's do.

## Tone From The Data And The Corpus

Corpus figures are OKLab L, median with the inter-quartile range (IQR) in brackets.

- **Black depth.**
  - Corpus black_p1 is 0.085 (0.000–0.137) and black_p5 0.150 (0.107–0.207). Most scans sit
    above true black, which is a scanning habit.
  - The film's base + fog (0.316, a traced lower bound) prints as paper black through the
    scan's toe. A thin negative therefore prints black, never grey.
  - The renders do not copy the scans' lifted blacks (see the anti-goals).
- **Highlight end.**
  - Corpus hi_p99 is 0.991 (0.967–1.000) and top_decile_sep 0.093 (0.038–0.144).
  - The traced curves bend over above about log H −0.6 at 6 min: the gradient falls from
    about 0.62 (log H −1.4 to −0.6) to 0.51 (−0.2 to +0.3). A scene 2 stops over therefore compresses its top end.
- **Mid contrast.**
  - Corpus mid_slope_25_75 is 0.795 (0.642–0.964).
  - The data's window gradient is 0.557 at 6 min, 0.611 at 7, 0.725 at 9 and 0.846 at 11.
    Push +2 (8.75 min) is about 0.71.
- **Shadow detail.**
  - Corpus shadow_gradient_energy is 0.039 (0.024–0.053), and local_gradient 0.043.
  - Kodak's text describes underexposure as one stop with "a slight loss in shadow detail",
    and two stops with push as "further loss".
- **Skies, skin and reds.** The grey weights are R 0.185, G 0.364, B 0.450. Each row below is
  the change in EV against mid-grey, beside a Rec. 709 luminance conversion:

  | Patch (sRGB) | Tri-X | Rec. 709 luminance |
  | --- | --- | --- |
  | Saturated red (200, 30, 30) | −0.61 EV | −0.44 EV |
  | Light skin (224, 172, 140) | +1.18 EV | +1.39 EV |
  | Darker skin (141, 85, 60) | −0.81 EV | −0.53 EV |
  | Sky blue (110, 160, 220) | +1.41 EV | +0.90 EV |
  | Foliage (70, 110, 50) | −1.13 EV | −0.50 EV |

  So skies print about half a stop lighter than luminance (+0.51 EV), skin and reds a fifth
  to a third of a stop darker (−0.17 to −0.28 EV; light skin −0.21 EV), and foliage about
  two-thirds of a stop darker (−0.63 EV). This is what an unfiltered panchromatic film weighted
  toward blue does. A yellow or red filter is the photographer's correction, and it is not
  modelled.

## Failure Criteria

A Tri-X render fails if any of these holds:

1. **Milky blacks.**
   - At Film exposure −2 or with Shadow lift, the darkest 1% of a frame lifts off black
     (black_p1 > 0.03) while the frame still has true shadows.
   - Underexposure must show as flat, grainy shadows going to black, not a grey veil.
2. **Push as a contrast slider.**
   - From Push 0 to +2, shadow separation (L p25 − p2) rises, or it rises as much as the
     mid/upper separation does.
   - A push must open the mid and upper scale and leave the shadows thin.
3. **Auto scan undoing push.** With Auto scan on, Push +2's mid separation (L p75 − p25) is not
   above Push 0's on the same frame.
4. **Digital black and white.**
   - Skies, skin and reds grade as a luminance conversion would (the table above, within
     0.1 EV).
   - Or the frame shows a straight S-curve with no toe or shoulder: highlight separation that
     does not drop at Film exposure +2.
5. **Pull that does not flatten.** Push −2's mid separation is not below Push 0's.
6. **Grain loss.** The flat-area grain of the preview falls clearly below the old profile's
   grain at the same strength. The grain values were not re-fitted.

## Implementation State

- `profiles/stocks/tri_x_400.yaml` carries the `bw_negative_density` block and the derived grey
  weights. `characteristic_curve` and `tone_response` stay for older pipelines.
- Review record: `docs/film-look-development/tri-x-400-bw-review-01.md`.
- Push +1 develops as normal, following Kodak's own guidance. Pull times are derived.
