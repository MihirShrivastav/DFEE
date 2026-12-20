# Ilford HP5 Plus Tone Character Guide

Status: appearance goals and failure criteria for `hp5_plus` on the black-and-white negative
stage (2026-12). The sources are Ilford's HP5 Plus sheets (2004 fact sheet, 2018 technical
information), a measured set of web scans (Openverse and Commons), Kodak's Tri-X data (for
the push only), and the stage's design. This guide does not measure the film and makes no
claim of accuracy.

## The Intended Character

HP5 Plus is Ilford's fast cubic-grain film, the usual alternative to Tri-X. An HP5 render
should read as a print from a normally developed negative:
- a real black, reached through a long toe rather than a clipped floor;
- a moderate mid-scale;
- a long straight line with no shoulder within the printed data;
- visible, Tri-X-like grain (the profile's print grain index is 54, Tri-X's 56);
- blue-sensitive greys, more so than Tri-X: skies print light, while reds, skin and foliage
  print darker than a luminance conversion would make them;
- a push that is clearly visible, because Ilford's push times are long.

**The push and pull are inferred, not data.** Ilford publishes only the normal curve. The
EI 800 and 1600 curves are built from it and from Kodak's Tri-X data, and the pulls use the
engine's extrapolation (`docs/film-look-development/hp5-plus-bw-negative-data.md`, Push
table). Treat anything this guide says about pushed HP5 as an inferred direction.

## Evidence And Limits

| Source | What it gives | Trust |
| --- | --- | --- |
| Ilford HP5 Plus fact sheet (July 2004) | One characteristic curve (ILFOTEC HC 1+31, 6 1/2 min, relative axis); wedge spectrogram | Manufacturer data; vector figures, traced |
| Ilford HP5 Plus technical information (Nov 2018) | Development times per EI (p. 3); the wedge spectrogram (raster cross-check) | Manufacturer data; table read from the PDF's text layer |
| Kodak F-4017, Tri-X | HC-110 (B) contrast-index curve; T-MAX developer curve family | Manufacturer data for Tri-X; used here only to **infer** HP5's push |
| `docs/film-look-development/hp5-plus-bw-negative-data.md` | Density block, push table, grey weights | Traced, derived and inferred; labelled per number |
| `docs/film-look-development/hp5_plus-reference-metrics.json` | Tone metrics of 77 web scans: 73 main, 3 pushed, 1 filter-tagged | Measured here; levelled scans, directions only |

Limits:
- **Pushed corpus shortfall.** Only 3 pushed scans were found (aim 10 or more). Openverse
  answered HTTP 429 after its first query on 2026-12-20. Lomography refused scripted access
  with a Cloudflare 403, and that was not bypassed. The main corpus (73) met its aim of 60.
- **Scans are not prints.** Web scans are usually levelled to fill 0–1. Their blacks are lifted
  and their whites reach paper white more often than a darkroom print's do.
- **The axis is anchored, not printed.** Ilford's exposure axis is relative. It is placed by
  the ISO speed relation at box speed (data note), so the curve's absolute position is derived.
- **Grey weights rest on an assumption.** The wedge's units are not stated, and one axis unit
  is taken as one log10 unit (data note).

## Tone From The Data And The Corpus

Corpus figures are OKLab L over the 73 main scans, as median (inter-quartile range). The Tri-X
corpus (107 main scans) is given for scale.

- **Black depth.**
  - The scans give black_p1 0.143 (0.067–0.213) and black_p5 0.209 (Tri-X 0.085 and 0.150).
    They are lifted, as levelled scans usually are.
  - HP5's base + fog (0.167) prints as paper black through the scan's toe. A thin negative
    prints black, never grey, and the renders do not copy the scans' lifted blacks (see the
    anti-goals).
  - The toe is long: from 4 to 2 stops under grey the normal curve's gradient is 0.38
    (Tri-X 0.39).
- **Highlight end.**
  - The scans give hi_p99 0.964 (0.943–0.980) and top_decile_sep 0.088 (Tri-X 0.991 and
    0.093).
  - The curve is a straight line to the end of the data: its gradient is 0.653 from grey to
    2 stops over and 0.645 from 2 to 4 stops over (Tri-X 0.608 and 0.608; T-Max 100 0.642 and
    0.823).
  - It neither compresses like a shoulder nor steepens like T-Max's.
- **Mid contrast.**
  - **The scans are soft:** mid_slope_25_75 0.597 (0.418–0.733), against Tri-X's 0.795. This
    is the familiar softer HP5.
  - **Ilford's curve is not soft.** Its window CI is 0.611, and its gradient one stop either
    side of grey 0.672. Tri-X's 6-min T-MAX developer curve gives 0.557 and 0.575.
  - The two sheets use different developers, and Ilford states no aim contrast. So the data
    show a steeper normal negative than Tri-X's, while the scans show a softer result (review
    01, Accepted deviations).
- **Shadow detail.**
  - The scans give shadow_gradient_energy 0.027 (0.019–0.044), against Tri-X's 0.039.
  - The 3 pushed scans give mid slope 0.814, black_p5 0.085 and shadow energy 0.016: harder
    and thinner in the shadows than the main set, as a push should be. Three scans cannot
    carry a target.
- **Push (inferred).**
  - Ilford's EI 800 and 1600 times are 46% and 115% longer than normal. Read through Kodak's
    Tri-X HC-110 (B) chart, that is a CI 1.29 and 1.60 times normal.
  - For comparison, Kodak's own Tri-X +2 (8 3/4 min in T-MAX developer) is 1.30 times.
  - So an HP5 push opens the mid and upper scale more visibly than a Tri-X push, by
    inference.
- **Skies, skin and reds.** The grey weights are R 0.134, G 0.333, B 0.532, the most
  blue-heavy of the three stocks. Each row is the change in EV against mid-grey:

  | Patch (sRGB) | HP5 Plus | Tri-X 400 | Rec. 709 luminance |
  | --- | --- | --- | --- |
  | Saturated red (200, 30, 30) | −1.02 EV | −0.61 EV | −0.44 EV |
  | Light skin (224, 172, 140) | +1.07 EV | +1.18 EV | +1.39 EV |
  | Darker skin (141, 85, 60) | −1.00 EV | −0.81 EV | −0.53 EV |
  | Sky blue (110, 160, 220) | +1.53 EV | +1.41 EV | +0.90 EV |
  | Foliage (70, 110, 50) | −1.22 EV | −1.13 EV | −0.50 EV |

  - Skies print about 0.6 EV lighter than luminance.
  - Skin, reds and foliage print 0.3–0.7 EV darker.
  - Saturated reds go about 0.4 EV darker than on Tri-X. This is where HP5 and Tri-X are told
    apart by their greys.
  - The weights depend on the wedge-units assumption (data note; a halved or doubled axis
    scale moves w_b between 0.50 and 0.54).
  - A yellow or red filter is the photographer's correction, and it is not modelled.

## Failure Criteria

An HP5 render fails if any of these holds:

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
   - Or the frame shows a generic S-curve, with a hard shoulder the data do not show.
5. **Pull that does not flatten.** Push −2's mid separation is not below Push 0's.
6. **Inferred push passed off as data.** Any doc or label calls HP5's push or pull curves
   Ilford's.
7. **Grain loss.** The flat-area grain of the preview falls clearly below the old profile's at
   the same strength. The grain values were not re-fitted.

## Implementation State

- `profiles/stocks/hp5_plus.yaml` carries the `bw_negative_density` block (one traced row and
  two inferred push rows) and the derived grey weights. `characteristic_curve` and
  `tone_response` stay for older pipelines.
- Inferred rows: `python tools/bw_datasheet_data.py infer-push hp5_plus`.
- Review record: `docs/film-look-development/hp5-plus-bw-review-01.md`.
