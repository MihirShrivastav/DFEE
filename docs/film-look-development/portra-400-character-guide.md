# Kodak Portra 400: Character Guide And V2 Profile

Date: 2026-12-06. Status: **V2 candidate, awaiting photographic review.** This
guide applies the common [technical axes](stock-character-axes-v1.md) to
Portra 400. The values are authored starting points informed by Kodak data,
reviews, a Lomography gallery and FilmLab probe measurements. They are not
measurements of film. The earlier evidence comparing Portra 400 with Portra 160
is in [Portra 160 and 400 comparison](portra-160-400-comparison.md).

## Intent

Portra 400 is the reference portrait and everyday professional negative.

- Skin is creamy and natural: warm, never orange.
- Whites are clean, with only a faint cream. They are not yellow, green or pink.
- Blue skies are soft and airy, leaning slightly towards cyan, and keep their
  colour as they brighten.
- Colour is moderate: richer than Portra 160, gentler than Portra 800.
  Yellows are sunny, greens a little sage, reds have body.
- Contrast is low and latitude very wide. Overexposure gives pastels, while
  underexposure turns muddy and drifts cyan-green.
- Grain is fine for a 400-speed film: between Portra 160 and 800.

## Evidence

Evidence tags: **M** manufacturer, **R** external report, **O** observed gallery
statistics, **H** authored hypothesis.

- **M:** [Kodak E-4050](https://www.freestylephoto.com/static/pdf/product_pdf/kodak/e4050_Kodak_Portra_400.pdf):
  - "Beautiful, natural skin tones"; "Optimized sharpness"; "World's
    finest-grain" 400-speed colour negative.
  - Print Grain Index **37** at 4×6 in. (35 mm), 59 at 8×10 and 89 at 16×20.
    Portra 160 is 29 and Portra 800 is 45.
  - The characteristic curves are straight from about log H −2.8 to beyond
    +0.5, over ten stops, with no visible shoulder.
  - Status M slopes are about red 0.55, green 0.57 and blue 0.67. The blue
    record is the steepest. Read from the published graph; approximate.
  - The red layer's sensitivity peaks near 650 nm and cuts off sharply.
- **R:** reviews agree on the following.
  - Creamy, natural skin and soft blues, with natural rather than vivid
    saturation.
  - Overexposing by one to two stops gives pastel, airy colour.
  - Underexposure gives muddy shadows.
  - Frontier scans lean cooler and blue-green; Noritsu scans warmer.

  Sources:
  [Digital Camera World](https://www.digitalcameraworld.com/reviews/kodak-portra-400-35mm-film-review),
  [Moment](https://www.shopmoment.com/articles/kodak-portra-400-review-the-film-stock-everyone-loves),
  [Fstoppers long-term review](https://fstoppers.com/film/unofficial-film-film-look-long-term-review-kodak-portra-400-502260),
  [Casual Photophile](https://casualphotophile.com/2015/06/12/film-profile-kodak-portra-400/),
  [Dehancer exposure test](https://www.dehancer.com/learn/articles/Kodak-Portra-400-Exposure-test),
  [Fstoppers: Portra 160, 400 and 800](https://fstoppers.com/film/sibling-rivalry-comparison-kodaks-portra-160-400-and-800-430820),
  [Photrio: 160 vs 400](https://www.photrio.com/forum/threads/real-differences-between-portra-160-and-400.179365/).
- **O:** the Lomography gallery for
  [Kodak Portra 400 (35mm)](https://www.lomography.com/films/871962642-kodak-portra-400-35mm/photos).
  - 277 photos from pages 1–8 were analysed, and 264 had enough colour to use.
    The method is in [V2 stock colour profiles](v2-stock-color-profiles.md#evidence).
  - The earlier mixed-format Portra 400 sample of 141 photos is shown for
    comparison.
  - The thumbnails are not kept in the repository.

### Gallery statistics against the anchors

Median per photo: hue is the chroma-weighted OKLab hue, C the median chroma and
L the lightness. Neutral a/b is the mean OKLab cast of near-neutral pixels.

| Stock | Mean C | Orange C | Yellow hue / C | Green C / L | Blue hue / C / L | Blue share | Highlight neutral a / b |
|---|---|---|---|---|---|---|---|
| **Portra 400 (35 mm)** | **0.038** | **0.053** | **99.6° / 0.051** | **0.045 / 0.38** | **247.8° / 0.049 / 0.61** | **0.215** | **−0.001 / +0.002** |
| Portra 400 (mixed) | 0.036 | 0.053 | 98.1° / 0.045 | 0.040 / 0.37 | 251.5° / 0.048 / 0.46 | 0.192 | +0.000 / +0.005 |
| Portra 160 | 0.034 | 0.052 | 98.6° / 0.048 | 0.044 / 0.50 | 246.6° / 0.046 / 0.62 | 0.105 | −0.004 / −0.000 |
| Portra 800 | 0.051 | 0.061 | 97.9° / 0.059 | 0.049 / 0.46 | 250.2° / 0.062 / 0.59 | 0.104 | −0.004 / +0.005 |
| Gold 200 | 0.043 | 0.058 | 97.5° / 0.056 | 0.047 / 0.44 | 249.4° / 0.050 / 0.58 | 0.115 | −0.000 / +0.005 |
| UltraMax 400 | 0.041 | 0.057 | 97.2° / 0.053 | 0.046 / 0.43 | 250.9° / 0.049 / 0.52 | 0.117 | −0.002 / +0.004 |
| Vision3 250D | 0.033 | 0.051 | 95.9° / 0.050 | 0.041 / 0.52 | 255.1° / 0.046 / 0.54 | 0.129 | −0.004 / +0.006 |

What the gallery supports:

- **Saturation:** between Portra 160 and 800, below Gold and UltraMax.
- **Skin:** oranges are as soft as Portra 160's, softer than Gold's.
- **Whites:** the cleanest of the warm stocks. The highlight cast is almost zero,
  with no green tint (the other stocks lean slightly green, a < 0).
- **Blues:** the most frequent colour after skin and yellow (share 0.215). They
  are bright (L 0.61), moderately saturated and lean towards cyan (hue 248°),
  between Portra 160 and Portra 800.
- **Yellows:** sunnier than Portra 160's, not muted.
- **Greens:** moderate chroma and dark, like Portra 160's: a little sage, not lush.

## Feature-Axes Targets

| Axis | Portra 400 target | Evidence |
|---|---|---|
| `T.mid`, `T.slope` | Low contrast, close to Portra 160 | M, R |
| `T.toe50`, `T.black` | Long, open toe; black still true, no fog lift | M, R, H |
| `T.shoulder50`, `T.white` | No film shoulder in range; pastel when overexposed | M, R |
| `X.a/X.b` highlights | Clean, faint cream; a about 0, no pink | O |
| `X.a/X.b` shadows | Faintly cool, drifting cyan-green when underexposed | R, M (blue record), H |
| `C.ratio` | Between Portra 160 and 800; skin soft; yellows unmuted | O |
| `H` | Blues lean slightly cyan; no global rotation | O |
| `L.delta` | Airy blues (lighter than UltraMax's); greens a little dark | O |
| `C.cross` | Blues and cyans hold as they brighten | O, R |
| Grain | Print Grain Index 37: between Portra 160 (29) and 800 (45) | M |
| Halation | Restrained: conventional antihalation layer | H |

## Probe Before The Upgrade

The baseline probe of the earlier profile found three problems:
- **Under-saturated colour.** Every colour family was below 1.0 at EV 0. Yellows
  (0.81) and oranges (0.86) sat below Portra 160's, although the gallery places
  Portra 400 above 160. The cause was a muting stack heavier than either
  sibling's: `yellow_green_muting` 0.30 (Portra 800: 0.14), highlight
  desaturation 0.52, compression crosstalk 0.26, and palette cuts to yellow and
  green.
- **Skies lost colour.** Blue kept only 0.60 of its chroma at +1 EV (Portra 800:
  0.71).
- **Warm whites.** The neutral cast at +1 EV was +0.009 / +0.021, warmer than both
  siblings, where the gallery shows near-neutral whites.

## Profile Changes

| Setting | Before | After | Reason |
|---|---|---|---|
| `hue_saturation_response.yellow_green_muting` | 0.30 | 0.18 | Yellows were flatter than Portra 160's |
| `hue_saturation_response.red_orange_midtone_compression` | 0.24 | 0.22 | Same broad balance as the siblings |
| `hue_saturation_response.highlight_desaturation` | 0.52 | 0.46 | Skies and light colours faded too early |
| `hue_saturation_response.cyan_blue_highlight_compression` | 0.44 | 0.38 | Blue at +1 EV kept 0.60 |
| `compression.crosstalk` | 0.26 | 0.20 | Muddied colour; siblings use 0.18 |
| `color_response.highlight_bias_lab` | [0.10, 0.70, 1.10] | [0.10, 0.45, 0.85] | Clean whites |
| `crossover.highlight_cast_a/b` | 0.06 / 0.09 | 0.03 / 0.07 | Clean, faint cream; no pink |
| `crossover.shadow_cast_a/b` | −0.03 / −0.12 | −0.04 / −0.08 | Cyan-green rather than blue shadows |
| `characteristic_curve.channel_gamma_mult` | [1, 1, 1] | [1.02, 1.0, 0.98] | Curve crossover; gentler than Portra 160's |
| `characteristic_curve.toe_hardness` | 0.60 | 0.66 | −4 EV was the most lifted of the anchors |
| `authored_character` | see below | see below | Unmuted yellow and cyan; airy, cyan-leaning blues |
| `grain` | strength 0.26, size 0.35, model unset, PGI 34 | `default_model: correlated`, strength 0.17, size 0.40, PGI 37 | Kodak's PGI; the old strength exceeded Portra 800's |
| `halation` | specular, strength 0.10 | scene-referred, strength 0.28 | Red-orange fringe on point lights; see Halation below |

The authored character is stored with the usual damping already applied (see
[V2 stock colour profiles](v2-stock-color-profiles.md#per-stock-decisions)):

| Family | Before | After |
|---|---|---|
| Red | H −6°, S +16%, D −0.04 | unchanged |
| Orange | H −4.5°, S +5%, D +0.03 | unchanged |
| Yellow | S −8% | none |
| Green | H −3°, S −16%, D −0.04 | unchanged |
| Cyan | H +4.5°, S −5% | none |
| Blue | S +8%, D −0.04 | H −3°, S +13%, D −0.01 |
| Magenta | S −5% | S −3% |
| Highlight zone | blue S +24%, cyan S +13% | blue S +32%, cyan S +16% |

**Halation (revised 2026-12-06).** The first V2 pass kept the specular model
at 0.08. On three night RAWs (neon sign, fairground, lanterns) that glow was
almost invisible and nearly neutral in colour (red bias +0.1). Real halation is
red-orange, because light reflected from the base re-exposes the red layer
first. Portra 400 has a conventional antihalation layer like Portra 800's, and
reviews describe only faint glow around point lights. It now uses the
scene-referred model at about half of Portra 800's return:

| Setting | Portra 400 | Portra 800 |
|---|---|---|
| `strength` | 0.28 | 0.55 |
| `threshold` | 0.80 | 0.75 |
| `exposure_gain` | 1.3 | 1.5 |
| `radius_inner` / `radius_outer` | 6 / 24 | 8 / 28 |
| core / fringe weight, colours | as Portra 800 | |

Halation on minus off, preview JPEG codes:

| Frame | Old 0.08 (mean / p99.5 / red bias) | Now | Portra 800 |
|---|---|---|---|
| Neon | 1.22 / 23 / +1.1 | 2.04 / 30 / +4.0 | 3.83 / 50 / +7.9 |
| Fairground | 1.53 / 13 / +0.1 | 1.84 / 17 / +2.9 | 3.15 / 32 / +4.9 |
| Lanterns | 1.15 / 10 / +0.1 | 1.17 / 14 / +0.9 | 1.67 / 26 / +2.1 |
| Lighthouse (day) | — | 0.82 / 4 / +0.1 | — |

In daylight the only local change is a faint fringe on the sunlit tower's
shadowed edge, under 6 codes and invisible at 3× zoom. Sheets:
`test-outputs/p400-halation-cand-20261206/crops_{neon,fair,lanterns}.jpg`.

**Grain measurement (2026-12-06).** A flat grey ramp (−4 to +3 EV, 3072×2048)
was exported at full resolution with grain on and off. Display luma residual,
in 8-bit codes:

| EV | −4 | −3 | −2 | −1 | 0 | +1 | +2 |
|---|---|---|---|---|---|---|---|
| Portra 160 (PGI 29) | 0.07 | 0.20 | 0.43 | 0.89 | 1.55 | 1.98 | 0.70 |
| **Portra 400 (PGI 37)** | 0.10 | 0.32 | 0.69 | 1.43 | 2.50 | 3.21 | 1.12 |
| Portra 800 (PGI 45) | 0.05 | 0.35 | 0.94 | 2.10 | 3.86 | 4.87 | 1.21 |
| Gold 200 (PGI 44) | 0.09 | 0.40 | 0.98 | 2.14 | 3.87 | 4.90 | 1.31 |
| UltraMax 400 (PGI 46) | 0.01 | 0.26 | 0.91 | 2.33 | 4.48 | 5.57 | 0.86 |

- Strength across stocks follows Kodak's index: each 8 PGI points multiplies
  amplitude by about 1.6, and Portra 400 sits midway between 160 and 800.
- The tonal shape is the renderer's, for every stock. Grain is added in the
  output image's density, so its display amplitude follows display brightness.
  It peaks at +1 EV (skies) and nearly vanishes below −2 EV. A scanned negative
  behaves the other way: thin, underexposed shadows show the most grain and
  overexposure smooths it. Grain size (autocorrelation half-width 0.55 px at
  the 2048 reference) does not change with exposure, so
  `underexposure_coarsening` only adds a little amplitude.
- This is an engine-wide model question, not a Portra 400 setting. It is open
  for review. Report: `test-outputs/p400-grain-baseline-20261206/grain.json`.

## Measured Result

The stock-character probe was run with filmic_v4, analysis v2, adaptive off,
grain, halation and bloom off, and input chroma 0.08. Numbers are against no film.

| | Before | After | Portra 160 | Portra 800 |
|---|---|---|---|---|
| Neutral L at −4 EV (none 0.222) | 0.243 | 0.238 | 0.239 | 0.215 |
| Neutral a/b at +1 EV | +0.009 / +0.021 | +0.004 / +0.016 | +0.004 / +0.016 | +0.007 / +0.017 |
| Neutral a/b at −4 EV | −0.008 / −0.020 | −0.009 / −0.017 | −0.007 / −0.014 | −0.000 / −0.023 |

Colour response, as chroma ratio:

| Family | EV 0 before | EV 0 after | +1 EV before | +1 EV after | Portra 160 / 800, EV 0 |
|---|---|---|---|---|---|
| Red | 0.92 | 0.98 | 0.91 | 0.91 | 0.91 / 1.06 |
| Orange | 0.86 | 0.95 | 0.89 | 0.92 | 0.88 / 1.03 |
| Yellow | 0.81 | 0.97 | 0.83 | 0.90 | 0.91 / 1.04 |
| Green | 0.91 | 0.99 | 0.75 | 0.86 | 0.97 / 1.09 |
| Cyan | 0.95 | 1.02 | 0.61 | 0.74 | 0.93 / 1.04 |
| Blue | 0.97 (−2°) | 1.05 (−5°) | 0.60 | 0.73 | 0.90 / 1.06 |
| Magenta | 0.94 | 0.96 | 0.83 | 0.85 | 0.88 / 1.04 |

- Colour now sits between Portra 160 and 800, as in the gallery. Skin (orange)
  stays the softest of the warm families.
- Blue at +1 EV kept 0.60 of its colour and now keeps 0.73, slightly above
  Portra 800's 0.71. Bright skies stay blue.
- Whites at +1 EV match Portra 160's clean cast. The pink component halved.
- The blue hue leans 5° towards cyan. The gallery places Portra 400's skies
  cyan of both Portra 800 and UltraMax.

Probe reports are in `test-outputs/p400-baseline-20261206/` and
`test-outputs/p400-final-20261206/`.

**Goldens.** The nine Portra 400 preview references in
`cpp_engine/tests/golden/preview/` (ramp, bright and lowkey; plain, geometry and
2383 print) were recorded with the earlier profile. A drift audit
(`dfee_session_tests --800t-golden-audit`) stops at the first:
`ramp__portra_400` differs by max 40, mean 5.8 levels. They have not been
re-recorded; that waits for approval of the look. `dfee_session_tests` already
fails before the golden check, on the pre-existing halo check.

## Airy Skies Revision (2026-12-06)

A bracket and lighting-set review on new RAWs (12 frames, including darker skin,
shade, overcast and golden hour) found pale skies still turning cream or peach.
The blue pixels were tracked through the stage dumps. In the bright zone, three
chroma reducers stacked: `cyan_blue_highlight_compression`,
`highlight_desaturation` and `chroma_coupling.hi_compression`. They sat on top of
the warm `highlight_bias_lab` and the crossover highlight cast. Together they
removed about two thirds of a pale sky's blue.

| Setting | Was | Now |
|---|---|---|
| `hue_saturation_response.cyan_blue_highlight_compression` | 0.38 | 0.0 |
| `hue_saturation_response.highlight_desaturation` | 0.46 | 0.40 |
| `chroma_coupling.hi_compression` | 0.44 | 0.30 |
| `color_response.highlight_bias_lab` | [0.1, 0.45, 0.85] | [0.1, 0.30, 0.55] |
| `crossover.highlight_cast_a / _b` | 0.03 / 0.07 | 0.02 / 0.04 |

The authored blue and cyan highlight hold now does the shaping alone.

Probe at +1 EV, as chroma ratio against no film:

| | Blue | Cyan |
|---|---|---|
| Was | 0.73 | 0.72 |
| Now | 0.96 | 0.92 |

- Every other family is within 0.04 of before.
- Whites at +1 EV stay warm, at b +0.010 (was +0.016).

On seven sky RAWs, with Auto scan on:

| | Mean pale-sky a/b | Warm pixels in pale sky |
|---|---|---|
| Was | +0.004 / +0.007 | 92% |
| Now | −0.000 / −0.004 | 54% |

Sheets: `test-outputs/p400-sky-20261206/`.

Two effects that remain are engine-wide, not Portra 400 settings:

- **Auto scan warms blue-dominated scenes and cools golden-hour scenes.** Its
  grey-world balance counts pale sky and warm light as neutral. With Auto scan
  off, the pale sky keeps b −0.008. Golden-hour skin keeps b +0.052 instead of
  +0.043. Every Portra shows the same shift.
- **Bright scenes render darker on the film path.** The Corvette frame is
  darker on every stock: neutrals by −0.04 in the mids and −0.08 in the
  highlights. Portra 160, 400, 800 and Gold are within 0.01 of each other there,
  so this is placement and shoulder, not stock colour.

Both are in the engine design note on separating the negative from the scan.

## Not Established

- Photographic review on RAWs is pending.
- Underexposure behaviour (muddy, cyan-green) is authored from reviews only. No
  bracketed Portra 400 scans were available.
- Grain strength was interpolated from Kodak's Print Grain Index between the
  Portra 160 and 800 targets. It has not yet been compared on 100% crops.
- Scanner differences (Frontier cooler, Noritsu warmer) are not modelled. The
  profile aims for the neutral middle.
- No Portra-specific halation kernel exists in the available sources; the
  halation is scaled from Portra 800 and judged on three night frames.
