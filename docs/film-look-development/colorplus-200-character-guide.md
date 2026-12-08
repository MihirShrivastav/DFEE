# Kodak ColorPlus 200: Character Guide And V2 Profile

Date: 2026-12-08. Status: **V2, reviewed on rendered sheets.** This guide applies
the common [technical axes](stock-character-axes-v1.md) to ColorPlus 200. The
values are authored starting points informed by reviews, a Lomography gallery, a
controlled exposure test and FilmLab probe measurements. They are not
measurements of film.

## Intent

ColorPlus 200 is Kodak's cheapest everyday colour film.

- Colour by colour, it sits close to Gold 200, just a little quieter overall.
  It is not a separate "look".
- Reds are deep and slightly dense, the darkest of the Kodak consumer films.
- Yellows are warm, and greens lean slightly yellow.
- Cyans are the most muted of the reference stocks, and skies are pale and quiet.
- Highlights are slightly less warm than Gold's. When overexposed, they drift
  green-yellow rather than golden.
- Shadows are cool. Underexposure pushes blues towards a more saturated violet.
- Grain is visible, slightly coarser than Gold's.

## Evidence

Evidence tags: **M** manufacturer, **R** external report, **O** observed
statistics, **H** authored hypothesis.

- **M:** none. Kodak has not published a data sheet for ColorPlus. The
  [Photrio ColorPlus thread](https://www.photrio.com/forum/threads/colorplus-200.147392/page-2)
  and reviews both note the gap. [Metergeist](https://metergeist-github-io.pages.dev/film/kodak-colorplus-200)
  gives a Print Grain Index of about 44, which could not be checked against a
  Kodak document. Gold 200's E-7022 sheet (PGI 44) is used as the nearest
  manufacturer reference.
- **R:** reviews agree that ColorPlus is less warm and a little more muted than
  Gold, with grain slightly less fine than Gold's or UltraMax's. It looks best in
  sun and flat on grey days. Some shooters call it reddish; others call it
  cooler and more neutral. Sources:
  [Bay Photo: Gold vs ColorPlus](https://bayphoto.com/blog/film-comparison-kodak-gold-vs-kodak-color-plus/),
  [Film Supply Club: Gold vs ColorPlus](https://filmsupply.club/blogs/film-photography-journal/kodak-gold-vs-colorplus-film-comparison),
  [Casual Photophile](https://casualphotophile.com/2021/06/23/kodak-colorplus-200/),
  [Lens Lurker](https://lenslurker.com/kodak-colorplus-200/),
  [35mmc](https://www.35mmc.com/26/07/2023/kodak-colorplus-200-colour-negative-film-mini-review/),
  [Analog.Cafe](https://analog.cafe/r/kodak-colorplus-200-film-review-fygr),
  [Digital Camera World](https://www.digitalcameraworld.com/cameras/film-cameras/kodak-colorplus-200-film-review-its-fine).
- **O, gallery:** the Lomography gallery for
  [Kodak Color Plus 200 (35mm)](https://www.lomography.com/films/871920145-kodak-color-plus-200-35mm/photos).
  308 usable photos from the popular and recent pages were analysed with the
  method in [V2 stock colour profiles](v2-stock-color-profiles.md#evidence).
  The thumbnails are not kept in the repository.
- **O, controlled exposure test:** Dehancer's
  [Kodak Color Plus 200 vs Fujicolor C200](https://www.dehancer.com/learn/articles/kodak-color-plus-200-fujicolor-c200)
  (Canon EOS 3, −4 to +10 EV) against their
  [Kodak Gold 200 test](https://www.dehancer.com/learn/articles/how-films-behave-at-different-exposures-kodak-gold-200).
  Both were scanned on the same scanner with automatic exposure and white
  balance, so absolute chroma against EV is normalised away. Only differences
  between the two stocks are used. The scenes differ: ColorPlus outdoors, Gold
  in a 5400 K studio.

### Gallery statistics against the anchors

Median per photo: hue is the chroma-weighted OKLab hue, C the median chroma,
C90 the 90th-percentile chroma and L the lightness.

| Stock | Mean C | Red hue / C / L | Orange C / L | Yellow C / L | Green C / C90 | Cyan C / C90 | Blue C / L |
|---|---|---|---|---|---|---|---|
| Portra 400 | 0.036 | 30.1° / 0.063 / 0.45 | 0.053 / 0.55 | 0.045 / 0.55 | 0.040 / 0.049 | 0.040 / 0.051 | 0.048 / 0.46 |
| Gold 200 | 0.043 | 30.6° / 0.060 / 0.44 | 0.058 / 0.58 | 0.056 / 0.62 | 0.047 / 0.068 | 0.048 / 0.063 | 0.050 / 0.58 |
| UltraMax 400 | 0.041 | 30.2° / 0.066 / 0.44 | 0.057 / 0.54 | 0.053 / 0.59 | 0.046 / 0.062 | 0.044 / 0.059 | 0.049 / 0.52 |
| **ColorPlus 200** | **0.037** | **30.9° / 0.061 / 0.42** | **0.052 / 0.53** | **0.053 / 0.61** | **0.046 / 0.063** | **0.039 / 0.048** | **0.045 / 0.52** |

Whole-image neutral balance (OKLab a/b of the near-neutral pixels):

| | Midtones | Highlights | Warm share |
|---|---|---|---|
| Gold 200 | +0.004 / +0.035 | +0.001 / +0.020 | — |
| ColorPlus 200 | +0.001 / +0.031 | −0.002 / +0.016 | 0.95 |

What the galleries support:

- **Saturation:** below Gold and UltraMax overall, about Portra 400's level.
- **Reds:** as saturated as Gold's, but the darkest of the four stocks.
- **Cyans:** the most muted of the reference stocks. Blues are slightly below
  Gold's.
- **Yellows and greens:** close to Gold.
- **Neutrals:** a warm yellow balance, slightly below Gold's. Highlights lean a
  touch green rather than red.

### Exposure test, ColorPlus against Gold

| Trait | ColorPlus | Gold |
|---|---|---|
| Neutral a at +2 / +5 EV | −0.005 / −0.017 (greener) | +0.001 / +0.009 (warmer) |
| Cyan chroma at +2 / +4 EV | 0.91 / 0.60 of normal, hue −6° / −13° (greener) | not in the scene |
| Blue chroma at −3 EV | 1.19 of normal | not in the scene |
| Orange (skin) hue at +2 / +5 EV | +5° / +10° (yellower) | +1° / +4° |

## Targets

Each target is the median of three estimates, one per anchor (Gold 200,
UltraMax 400, Portra 400). Each estimate is that anchor's probe value plus the
gallery difference between ColorPlus and the anchor. Lightness differences
are halved, because gallery lightness also carries exposure and printing
choices.

| Axis | ColorPlus target | Evidence |
|---|---|---|
| `T.mid`, `T.slope` | Gold's softer curve, not Gold's density | R, H |
| `T.toe50`, `T.black` | L at −4 EV about 0.24 (range 0.22–0.26) | O, H |
| `X.a/X.b` highlights | Slightly below Gold's warmth; green-leaning with overexposure | O |
| `X.a/X.b` shadows | Cool | O, H |
| `C.ratio` | Red 1.04, orange 0.99, yellow 1.14, green 1.13, cyan 0.92, blue 0.99, magenta 1.02 | O |
| `H` | Red +6°, orange +3° against no film | O |
| `L.delta` | Red −0.025, orange −0.031, yellow −0.007 | O (halved) |
| `C.cross` | Cyan fades and turns green with overexposure; blue richer when underexposed | O |
| Grain | Slightly coarser than Gold's 0.104 (PGI 44) | R, unverified secondary figure |
| Halation | Modest; conventional antihalation layer | H |

## Profile Changes

| Setting | Before | After | Reason |
|---|---|---|---|
| `characteristic_curve.channel_gamma_mult` | [1, 1, 1] | [1.0, 1.02, 0.96] | Green-yellow highlights and cool shadows |
| `crossover.highlight_cast_a/b` | 0.10 / 0.14 | 0.07 / 0.10 | Highlights below Gold's warmth (Gold 0.08 / 0.12) |
| `crossover.shadow_cast_a/b` | −0.03 / −0.12 | 0.01 / −0.12 | Cool shadows without a cyan tint |
| `hue_saturation_response.saturation_boost` | 1.10 | 1.14 | Every colour sat at 0.82–0.97, below the gallery |
| `red_orange_midtone_compression` / `yellow_green_muting` | 0.34 / 0.28 | 0.26 / 0.20 | Same |
| `cyan_blue_highlight_compression` | 0.44 | 0.08 | Blue kept 0.39 of its colour at +1 EV |
| `neon_compression` / `highlight_desaturation` | 0.75 / 0.60 | 0.65 / 0.45 | Same |
| `hue_chroma_gain` blue / cyan | −0.05 / none | 0.0 / −0.02 | Quiet cyans, blues near Gold |
| `density.strength` | 0.46 | 0.56 | Darker reds |
| `authored_character` | none | all seven families plus highlight blue/cyan and a midtone cast | See below |
| `grain` | strength 0.34, model unset, PGI target 46 | `default_model: correlated`, strength 0.23, granularity 0.108, PGI target 45 | Just coarser than Gold |
| `halation.strength` | 0.08 | 0.07 | Modest antihalation |

The authored character is stored with the usual damping already applied (see
[V2 stock colour profiles](v2-stock-color-profiles.md#per-stock-decisions)).
The colour-depth control moves lightness only about 0.03 L per EV, so depth is
stored in whole EV here, not hundredths. Only half the lightness the gallery
implies was applied.

| Family | Stored edit |
|---|---|
| Red | H −3°, S +20%, D −0.30 |
| Orange | H −12°, S −8%, D −0.20 |
| Yellow | S +16%, D +0.30 |
| Green | H −7.5°, S +12% |
| Cyan | S −14% |
| Blue | S +6%, D −0.03 |
| Magenta | H +1.5°, S +13% |
| Highlight zone | blue S +16%, cyan S +6% |
| Neutral midtone | b +0.009 |

The midtone warmth is authored on the neutral midtone zone because
`color_response.midtone_bias_lab` is scaled by 0.004 in the renderer and has
no visible effect. Two shadow-curve changes (`toe_onset` 3.7,
`tone_response.toe_strength` 0.34) also had no measurable effect and were
reverted.

## Measured Result

The stock-character probe was run with filmic_v4, analysis v2, adaptive off,
grain, halation and bloom off, and input chroma 0.08. Numbers are against no
film.

| | Before | After | Target |
|---|---|---|---|
| Neutral L at −4 EV (none 0.222) | 0.234 | 0.226 | 0.237 (0.217–0.258) |
| Neutral a/b at EV 0 | +0.003 / +0.010 | −0.000 / +0.014 | +0.001 / +0.015 |
| Neutral a/b at +1 EV | +0.012 / +0.026 | +0.008 / +0.026 | +0.008 / +0.023 |
| Neutral a/b at −4 EV | −0.009 / −0.017 | +0.003 / −0.023 | cool |

Colour response, as chroma ratio (hue change, lightness change):

| Family | EV 0 before | EV 0 after | Target | +1 EV after | Gold +1 EV |
|---|---|---|---|---|---|
| Red | 0.82 (+7°) | 1.00 (+4°, −0.030) | 1.04 (+6°, −0.025) | 0.96 | 1.09 |
| Orange | 0.82 | 1.03 (+3°, −0.025) | 0.99 (+3°, −0.031) | 1.03 | 1.21 |
| Yellow | 0.87 | 1.14 (−0.012) | 1.14 (−0.007) | 1.08 | 1.19 |
| Green | 0.97 | 1.13 | 1.13 | 0.98 | 0.98 |
| Cyan | 0.87 | 0.94 | 0.92 | 0.71 | 0.80 |
| Blue | 0.83 | 0.95 | 0.99 | 0.66 | 0.73 |
| Magenta | 0.82 | 0.99 | 1.02 | 0.86 | 0.86 |

**Visual check:** 11 RAWs were rendered at desktop settings with Auto scan on,
each as old profile, V2 and Gold 200 V2: van, garden, building, street,
beach flower, cheese board, lanterns (night), portrait, wildflowers, tropical
and skyline. The sheets are in
`test-outputs/colorplus-renders-20261208/v3/sheets/`.

- The van's pinkish sky became a clean, pale blue.
- The red tray on the cheese board is deep and slightly dense.
- Skin is warm but less orange than Gold's.
- Garden flowers are a little less saturated than Gold's, and the greens lean
  yellow.
- Night lanterns look almost the same as Gold, as the gallery suggests.

## Not Established

- There is no manufacturer data. Curve shape, latitude and grain are inferred
  from reviews and from Gold 200, its closest sibling.
- The exposure-test scenes differ between ColorPlus (outdoor) and Gold (studio),
  and the scans are auto-balanced. Only the directions of the differences are
  used.
- Gallery lightness is weak evidence for colour depth, so only half of it was
  applied.
- Reports disagree on the cast (reddish against cool-neutral). The gallery puts
  it close to Gold's yellow warmth, slightly weaker.
- The breakdown towards purple at +10 EV reported by Dehancer is not modelled.
