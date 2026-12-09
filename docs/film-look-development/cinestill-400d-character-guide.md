# CineStill 400D: Character Guide And V2 Profile

Date: 2026-12-09. Status: **V2, approved after photographic review on 2026-12-09.** This
guide applies the common [technical axes](stock-character-axes-v1.md) to
CineStill 400Dynamic (400D). The descriptors are evidence-led directions, and the
profile values are authored, not measurements of film.

## 1. Identity And Readout

400D is CineStill's daylight-balanced, ISO 400 colour negative for still
photography. It was launched through a crowdfunding campaign in 2022 and comes
in 35 mm, 120 and 4×5. It is processed in C-41.

CineStill describes it as a new film, not a repackaged motion picture stock.
Forums often claim it is Vision3 250D, but CineStill denies this, and this
profile does not assume it.

- **Readout:** a scan of the C-41 negative at box speed.
- **Push processing:** not modelled.

## 2. Evidence

Evidence tags: **M** manufacturer, **R** external report, **O** observed gallery
statistics, **F** FilmLab measurement, **H** authored hypothesis.

### Manufacturer (M)

From the [product page](https://cinestillfilm.com/products/400dynamic-35mm) and the
[400D help centre](https://help.cinestillfilm.com/hc/en-us/sections/5077916711309-400D):

- **Colour:** "a soft color palette with natural saturation and rich, warm skin
  tones".
- **Exposure:**
  - "Wide exposure latitude".
  - Rated EI 200–800 with no push, and "can be push-processed up to 3 stops".
- **Halation:**
  - "Halation can occur at in-focus, overexposed highlights."
  - Asked whether 400D has rem-jet: "No".
  - Asked whether it is a repackaged motion picture stock without rem-jet: "No".
- **Origin:** "a new film". It is "based on advanced technology found in motion
  picture emulsions" and combines "components found in many different films".
- **Data:** no data sheet, characteristic curve or granularity figure is
  published.

### Reviews (R)

Six reviews from 2022–2023, most of them one or two rolls:

- **[35mmc, Ted Ayre](https://www.35mmc.com/?p=50017)** (Noritsu HS1800):
  - "a warm Californian alternative to Portra's cool East Coast vibes".
  - Tames the highlights and "evens out" the look.
  - Portra 400 holds more shadow detail.
  - Halation "just starting" at EI 400 and evident around neon at EI 800.
  - Grain "very fine", like Portra 400.
- **[Parallax](https://parallaxphotographic.coop/cinestill-400dynamic-film-review/):**
  - "true-to-life colours with a subtle, soft look".
  - Slightly warmer than Portra 400.
  - Grain "equally fine" as Portra 400.
  - No halation in sunlit frames.
- **[Emulsive, Ryan Gabbard](https://emulsive.org/articles/film-stock-review-cinestill-400d-by-ryan-gabbard):**
  - "a more muted tone" than Gold or Ektar, "even a bit less than Portra 400".
  - A "slightly flat 'cinematic look'".
  - Halation "slightly tamer than 800T", with "reddish-orange-tinged specular
    highlights".
  - Grain comparable to Portra 400.
  - A greenish undertone on one roll.
- **[Japan Camera Hunter](https://www.japancamerahunter.com/2022/10/film-review-cinestill-400d/)**
  (home CS41 developing):
  - "a slight lean to green in the shadows".
  - "punchy pastel".
- **[Fstoppers, Lucy Lumen](https://fstoppers.com/reviews/cinestill-400d-best-film-dynamic-lighting-conditions-608162)**
  (Fuji Frontier):
  - Like Gold "but not as golden and yellow, more brown and copper".
  - Reds "rendered gorgeously".
  - Highlights do not blow out.
  - "the most halation-ey of all" CineStill stocks, with a red glow on chrome.
- **[Heart Sung Photography](https://heartsungphotography.squarespace.com/blog/cinestill-400d-vs-portra-400-and-800-for-indoor-portraits)**
  (indoor, mixed light):
  - More magenta than Portra 400.
  - "slightly more grain than Portra 400, especially in the shadows", finer than
    Portra 800.
  - Latitude like Portra 400's.

### Gallery statistics against the anchors (O)

The sample is 298 Lomography photos from the 400D film pages (35 mm, 120 and
4×5). Pushed, expired, simulated and mixed-stock entries were excluded. The
method is the same as for the other V2 stocks: OKLab per photo, colour families
by hue window, medians across photos.

| | 400D | Portra 400 | Vision3 250D | Gold 200 |
|---|---|---|---|---|
| Mean chroma | **0.038** | 0.036 | 0.033 | 0.044 |
| p5 / p95 L | 0.19 / **0.89** | 0.19 / 0.91 | 0.20 / 0.92 | 0.19 / 0.90 |
| Neutral a/b, shadow | +0.002 / +0.004 | −0.005 / +0.007 | +0.008 / +0.004 | +0.001 / +0.007 |
| Neutral a/b, mid | +0.001 / +0.008 | −0.004 / +0.008 | +0.002 / +0.006 | −0.001 / +0.007 |
| Neutral a/b, highlight | −0.003 / +0.006 | 0.000 / +0.005 | −0.004 / +0.006 | 0.000 / +0.004 |
| Red hue / C / L | 29.3° / 0.057 / **0.395** | 30.1° / 0.063 / 0.449 | 29.3° / 0.053 / 0.378 | 31.1° / 0.063 / 0.449 |
| Orange C / L | 0.051 / 0.518 | 0.053 / 0.553 | 0.051 / 0.537 | 0.058 / 0.587 |
| Yellow hue / C | 98.9° / **0.052** | 98.1° / 0.045 | 95.9° / 0.050 | 97.5° / 0.057 |
| Green hue / C | 139.4° / **0.046** | 141.4° / 0.040 | 139.4° / 0.041 | 137.8° / 0.047 |
| Cyan hue / C | 208.0° / 0.039 | 210.3° / 0.040 | 209.6° / 0.039 | 214.5° / 0.047 |
| Blue hue / C | **257.8°** / 0.047 | 251.5° / 0.048 | 255.1° / 0.046 | 247.9° / 0.048 |
| Magenta C | **0.041** | 0.047 | 0.038 | 0.041 |

## 3. Descriptors

### Tone

- Softer than Portra 400 (R: "less contrasty", "slightly flat cinematic").
- Highlights are tamed: the gallery's p95 L is the lowest of the daylight
  anchors.
- The black is the same as Portra 400's (p5 L 0.19), with no lift.
- Latitude like Portra 400's: EI 200–800 without push.

### Neutrals and crossover

- Near neutral, with a faint warmth. Midtones lean slightly more to magenta than
  Portra 400's (O: a +0.001 against −0.004; R: "more magenta").
- Highlights are near neutral (O), not peach.
- Shadows are neutral to faintly warm (O). Two reviewers saw green shadows on
  their own rolls; the gallery does not.

### Colour families

| Family | Direction | Evidence |
|---|---|---|
| Red | Deeper; a little less saturated than Portra 400; hue like 250D's | O |
| Orange, skin | Level with Portra 400 and 250D, slightly deeper; warm skin | M, O |
| Yellow | Richer than Portra 400 (+16%), slightly green-leaning | O, R ("copper") |
| Green | Richer than both anchors (+12–15%) | O |
| Cyan | Like 250D | O |
| Blue | Leans violet: +6° from Portra 400, +3° from 250D | O |
| Magenta | Calmer than Portra 400 | O |
| Overall | Between Portra 400 and Gold 200; "natural saturation" | M, O |

### Exposure behaviour

- Warm colours quieten in the shadows.
- Colours hold into the highlights without peach or hue swings.
- Halation appears only on overexposed, in-focus highlights.

### Grain, sharpness and halation

- **Grain:** at or just above Portra 400's, a little more in the shadows (R).
- **Halation:** there is no rem-jet. Reviews describe a reddish-orange glow on
  speculars and practicals: stronger than Portra 400's, tamer than 800T's, and
  rarely visible on sunlit surfaces at box speed.

## 4. Feature-Axes Targets

| Axis | Target | Evidence |
|---|---|---|
| `T.mid` | At or below Portra 400 | R |
| `T.toe50` | True black, like Portra 400's | O |
| `T.shoulder50` | Softer than Portra 400's | O, R |
| `X.a / X.b` | Near zero; faint warm midtone, a slightly positive | O |
| `C.ratio` | Yellow and green up, red and magenta down, against Portra 400 | O |
| `H` | Blue +3–6° toward violet; red level with 250D | O |
| `L.delta` | Red and orange deeper | O |
| `C.cross` | Warm colours quieter in shadows; no highlight collapse | O, H |
| Grain | Just above Portra 400's | R |
| Halation | Between Portra 400 and 800T, onset at overexposure | M, R |

## 5. Baseline Measurement (profile before V2)

The conditions are the same as for the other V2 stocks: probe on filmic_v5,
analysis v2, adaptive off, effects off.

- **Neutrals:** shadows cool (b −0.023 at −4 EV) and highlights peach
  (a/b +0.020 / +0.036 at +1 EV). The gallery has neither. These are the
  pre-V2 cast scales that turned skies peach on other stocks, and the review
  renders show it (canal, bridge, dusk).
- **Skies:** blue and cyan collapse at +1 EV (chroma ratio 0.41 / 0.48 against
  Portra 400's 0.96 / 0.92).
- **Highlight hue swings:** red +12°, magenta +24°, green −21° at +1 EV.
- **Shadows:** warm colours muted (0.71–0.81 at −2 EV) while blues are boosted
  (1.43).
- **Black:** L 0.249 at −4 EV, against Portra 400's 0.238.

## 6. Profile Changes

| Setting | Before | After | Reason |
|---|---|---|---|
| `crossover` shadow / highlight a/b | −0.04 / −0.14, +0.16 / +0.22 | 0 / 0, 0 / +0.02 | Gallery neutrals |
| `color_response` shadow / highlight bias | 0 / −0.2 / −0.4, 0.10 / 0.50 / 0.80 | 0 / 0 / 0, 0 / 0.10 / 0.20 | Same |
| `color_response` midtone bias | 0 / 0.15 / 0.40 | 0 / 0.35 / 0.60 | Faint magenta-warm midtones |
| `hue_saturation_response` | saturation 1.12, red/orange 0.40, yellow/green 0.25, cyan/blue highlight 0.32 | 1.14, 0.25, 0.10, 0.20 | Warm colours and greens were over-muted; skies collapsed |
| `chroma_coupling` | highlight compression 0.45, hue convergence 0.25 | 0.30, 0.12 | Highlight colour loss and hue swings |
| `characteristic_curve` | gamma 1.05, toe hardness 0.52 | 1.08, 0.72 | True black; still softer than Portra 400 (1.15) |
| `authored_character` | none | see below | Gallery directions |
| `grain` | strength 0.24, model unset | `correlated`, size 0.40, strength 0.18, granularity 0.083, shadow response 0.66 | Just above Portra 400's |
| `halation` | 0.14, old fields | 0.65, scene-referred, threshold 0.85, exposure gain 1.5, red-orange core | No rem-jet; overexposed highlights only |

Stored authored character (damping applied):

| Family | Stored edit |
|---|---|
| Red | H −9°, D −0.065 |
| Orange | H −1.5°, D −0.039 |
| Yellow | S +8% |
| Green | H +3°, S +12% |
| Blue | H +4.5° |
| Shadow zone | red, orange, yellow S −25% |

## 7. Measured Result

Probe, chroma ratio (hue change):

| | Before | After | Portra 400 |
|---|---|---|---|
| Neutral L at −4 EV | 0.249 | **0.239** | 0.238 |
| Neutral a/b at −4 EV | −0.006 / −0.023 | **0.000 / 0.000** | −0.009 / −0.017 |
| Neutral a/b at +1 EV | +0.020 / +0.036 | **−0.004 / +0.008** | +0.003 / +0.010 |
| Red, EV 0 / +1 | 0.83 (+7°) / 0.94 (+12°) | **0.88 (+2°) / 0.74 (+4°)** | 0.96 (+4°) / 0.87 |
| Orange, EV 0 | 0.80 | **0.94** | 0.95 |
| Yellow, EV 0 | 0.87 | **1.07** | 0.97 |
| Green, EV 0 / +1 | 0.99 / 0.82 (−21°) | **1.17 / 0.91 (−1°)** | 0.99 / 0.87 |
| Cyan, +1 EV | 0.48 | **0.78** | 0.92 |
| Blue, +1 EV | 0.41 | **0.72** | 0.96 |
| Magenta, EV 0 / +1 | 0.92 / 0.84 (+24°) | **0.91 / 0.77 (+2°)** | 0.96 / 0.89 |
| Warm colours at −2 EV | 0.71–0.81 | **0.94–1.11** | 0.86–0.88 |

**Visual check:** 19 RAWs at desktop settings (filmic_v5, Auto scan), against
the old profile, Portra 400 and Vision3 250D. The set covers portraits, a red
food board, flowers, skylines and cars. Sheets are in
`test-outputs/cs400d-review-20261209/sheets/`, named
`cinestill_400d_<subject>.jpg`.

Measured on the renders, with the same family statistics as the gallery:

- **Mean chroma:** 0.046, against 0.046 for Portra 400 and 0.041 for 250D.
- **Highlights:** neutral a/b +0.003 / +0.009, the same as the anchors.
  The old profile gave +0.012 / +0.015.
- **Blue:** hue 259.2°, against 253.5° for Portra 400 and 256.4° for 250D, as
  the gallery shows.
- **Green:** chroma 0.065, above both anchors.
- **Red** sits about 1° and **green** about 3° toward yellow of the gallery
  direction. Palette hue edits move real photos only about 0.1° per stored
  degree: foliage and paint lie at the edges of the engine's colour families.
  These residuals are left, rather than authoring extreme values that would
  distort the probe.
- **Halation** was first authored at threshold 0.72. Sunlit white trim (the VW
  bus) and a lit sign's edge picked up red rims, which reviewers do not report
  at box speed outdoors. Threshold 0.85 keeps the glow on practicals and
  speculars only.

## 8. Distinctions

- **Against Portra 400:**
  - softer, with tamed highlights;
  - richer yellows and greens;
  - deeper, slightly quieter reds;
  - calmer magentas;
  - violet-leaning blues;
  - a faintly magenta-warm midtone;
  - more halation.
- **Against Vision3 250D:**
  - more saturated overall;
  - richer greens;
  - coarser grain;
  - visible halation (no rem-jet).
- **Against CineStill 800T:**
  - daylight balance;
  - much less halation, with a higher onset;
  - none of 800T's tungsten cast.

## 9. Tests

`test_core.cpp` pins the directions:

- deeper, non-orange reds; richer greens and yellows; violet-leaning blues;
- warm colours quieter in the shadows;
- no peach highlight and no cool shadow cast;
- correlated grain, with strength and granularity between Portra 400's and 800's;
- scene-referred halation stronger than Portra 400's, with a higher onset than
  800T's;
- gamma below Portra 400's.

## 10. Not Established

- **No manufacturer data:** there are no curves, spectral sensitivities or
  granularity figures. Tone and grain are judgements from reviews and gallery
  statistics.
- **The base emulsion is unknown.** CineStill denies that it is repackaged
  Vision3, so nothing is borrowed from 250D's data.
- **The galleries mix labs, scanners and photographers.** The two reports of
  green shadows may come from scanning, and the gallery does not show them.
- **The halation level is authored** from qualitative reports, and is
  between Portra 400's and 800T's by design.
