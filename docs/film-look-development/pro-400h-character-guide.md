# Fujifilm Pro 400H: Character Guide And V2 Profile

Date: 2026-12-08. Status: **V2, reviewed on rendered sheets.** This guide applies
the common [technical axes](stock-character-axes-v1.md) to Pro 400H. The values
are authored starting points informed by Fujifilm's data sheet, reviews, two
photo galleries and FilmLab probe measurements. They are not measurements of
film.

## Intent

Pro 400H is Fujifilm's professional 400 negative, discontinued in 2021 and still
the reference for the "airy wedding film" look.

- Greens are its signature: richer than Portra 400's, cool and slightly minty.
- Cyans lean green; blues are clean and about as strong as Portra's.
- Reds lean pink-crimson and are lighter than Kodak's; skin is cooler and a little
  pinker than Portra's warm orange.
- Neutrals are the least warm of the reference stocks, and highlights stay neutral.
- Overall saturation is about Portra 400's. The "pastel" look is lightness and soft
  contrast when overexposed, not faded colour: colours stay clear in the highlights.
- Underexposed, shadows turn green-cyan and grittier.
- Grain is fine, just coarser than Portra 400's.

## Evidence

Evidence tags: **M** manufacturer, **R** external report, **O** observed
statistics, **H** authored hypothesis.

- **M:** Fujifilm product information bulletin
  [AF3-176E, Fujicolor Pro 400H Professional](https://www.macodirect.de/media/pdf/4f/c9/b3/FH4011_Datenblatt_e.pdf).
  - Diffuse RMS granularity **4** (48 µm aperture, D-min + 1.0). Resolving power
    50 lines/mm at 1.6:1, 125 at 1000:1.
  - A fourth, cyan-sensitive layer (peak about 540 nm, dashed on the spectral
    chart) in addition to the RGB layers, "to reproduce colors as they are
    perceived by the human eye", with natural colour under fluorescent and mixed
    light.
  - Characteristic curves (Status M, daylight): the three records run nearly
    parallel (slopes about 0.6). The toe starts about 3 stops under normal
    exposure, and the records stay straight to the end of the plot, about 7 stops
    over, with no shoulder. The chart prints no reference exposure, so these
    positions carry about half a stop of uncertainty.
  - Stated character: "faithful reproduction of neutral grays ... over a wide
    exposure range", "superb skin tones with smoothly continuous gradation", and
    "clearer colors in the highlights and appropriately controlled color
    saturation in the shadows".
  - A conventional antihalation layer (film structure diagram).
- **R:** reviews and forum reports.
  - Cooler and greener than Portra 400; Kodak favours yellows and reds, Fuji blues
    and greens; skin colder or a little pink
    ([Fstoppers](https://fstoppers.com/film/archenemies-kodak-portra-400-versus-fuji-pro-400h-507223),
    [SLR Lounge](https://slrlounge.com/fuji-400h-vs-kodak-portra-400-the-film-battle-of-titans),
    [PetaPixel shootout](https://petapixel.com/2020/08/21/film-photography-shootout-fujifilm-pro-400h-vs-kodak-portra-400/)).
  - "Just loves overexposure"; overexposed, the palette lightens and shifts
    pastel. Under, it is "not forgiving", goes green and gets grittier in shadows
    ([Photrio](https://www.photrio.com/forum/threads/fujifilm-400h-pro-what-is-it-for.176977),
    [Casual Photophile](https://casualphotophile.com/2018/11/28/fujifilm-fujicolor-pro-400h-film-profile/),
    [Emulsive](https://emulsive.org/reviews/film-reviews/fuji-film-reviews/fujifilm-pro-400h-the-best-film-ill-never-shoot-again-by-simon-king)).
  - Portra 400 is reported as slightly finer-grained.
  - Frontier scans are associated with the soft pastel palette and Noritsu scans
    with punchier greens; that is scanner rendering, not modelled here.
- **O, galleries:** the [Lomography Pro 400H gallery](https://www.lomography.com/films/871912904-fuji-pro-400h/photos)
  (387 usable photos) and the [Flickr Fuji Pro 400H group](https://www.flickr.com/groups/1084764@N20/)
  (233), analysed with the method in
  [V2 stock colour profiles](v2-stock-color-profiles.md#evidence) against the
  Portra 400, Portra 160, Superia, Gold and UltraMax galleries. Thumbnails are
  not kept in the repository.

### Gallery statistics against the anchors

The two 400H sources agree closely, so they were pooled (620 photos).

| | Pro 400H | Portra 400 | Superia 400 | Gold 200 |
|---|---|---|---|---|
| Mean chroma | 0.035 | 0.036 | 0.040 | 0.043 |
| Neutral midtone a / b | −0.005 / +0.003 | −0.004 / +0.008 | −0.001 / +0.004 | −0.001 / +0.008 |
| Neutral highlight a / b | −0.001 / 0.000 | 0.000 / +0.005 | 0.000 / +0.001 | 0.000 / +0.005 |
| Red: hue, C, L | 26.6°, 0.063, 0.54 | 30.1°, 0.063, 0.45 | 28.1°, 0.066, 0.50 | 30.6°, 0.060, 0.44 |
| Green: hue, C, L | 144.6°, **0.048**, 0.44 | 141.4°, 0.040, 0.37 | 140.3°, 0.044, 0.41 | 138.7°, 0.047, 0.44 |
| Cyan: hue, C | **204°**, 0.041 | 210°, 0.040 | 210°, 0.042 | 211°, 0.048 |
| Blue: hue, C | 254°, 0.049 | 252°, 0.048 | 254°, 0.049 | 249°, 0.050 |
| Shadow p5 L | 0.22 | 0.19 | 0.21 | 0.20 |

Lightness differences are partly exposure habit (400H is usually overexposed),
so they were halved, as for the other stocks.

## Targets

| Axis | Pro 400H target | Evidence |
|---|---|---|
| `T.mid`, `T.slope` | A touch softer than Portra 400 | M, R |
| `T.toe50`, `T.black` | Toe about 3 stops under; true black (L at −4 EV about 0.24) | M, O |
| `T.shoulder50` | No shoulder within about 6.6 stops over | M |
| `X.a/X.b` mid and highlights | Neutral; less warm than Portra | O, M |
| `X.a/X.b` shadows | Green-cyan, more so underexposed | R, O |
| `C.ratio` EV 0 | Red ~1.0, orange ~0.93, yellow 1.05, green 1.17, cyan 1.04, blue 1.10, magenta ~1.0 | O |
| `C.ratio` +1 EV | Warm colours and greens hold (~1.0); blues about Portra's | M, O |
| `C.ratio` −2 EV | Orange and yellow calmer (0.7–0.8) | M, O |
| `H` | Reds pinker, cyans greener | O |
| `L.delta` | Reds and magentas lighter | O (halved) |
| Grain | RMS 4: just coarser than Portra 400 (PGI 37); grittier in shadows | M, R |
| Halation | Faint; conventional antihalation layer | M |

The colour targets are the median of three estimates (Gold, UltraMax and
Portra 400 anchors), moved toward the Portra estimate where the anchors
disagreed, because Portra 400 is the closest stock in design and use.

## Profile Changes

| Setting | Before | After | Reason |
|---|---|---|---|
| `hue_saturation_response` | boost 1.12, red-orange 0.40, yellow-green 0.28, cyan-blue highlight 0.32, neon 0.78, highlight desat 0.62 | 1.16, 0.20, 0.10, 0.0, 0.74, 0.30 | Warm colours sat at 0.68–0.85 and everything faded to ~0.65 at +1 EV |
| `density.strength` / `compression.strength` | 0.50 / 0.50 | 0.44 / 0.48 | Lighter, airier colours |
| `hue_chroma_gain` | green 0.04, cyan 0.03, magenta −0.02 | green 0.04, cyan 0, magenta 0 | Greens carried by the authored character |
| `crossover` | shadow −0.02/−0.06, highlight 0.04/0.03, sensitivity 0.34 | shadow −0.06/−0.06, highlight 0/0, sensitivity 0.40 | Neutral highlights, green-cyan shadows |
| `characteristic_curve` | gamma 1.10, latitude 11, toe 4.2 / 0.45, mult [1,1,1] | gamma 1.11, latitude 10.5, toe 3.6 / 0.66, mult [1.01, 1.0, 0.99] | Less lifted black; faint warm-high / cool-low tilt |
| `tone_response.toe_length` | 0.48 | 0.38 | Same |
| `negative.*` (new) | latitude-derived | toe_start −3.3, toe_span 1.8, shoulder_start 6.6, shoulder_span 3.0 | AF3-176E curve |
| `authored_character` (new) | none | see below | Gallery and data-sheet character |
| `grain` | model unset, no granularity | correlated, granularity 0.082 | RMS 4 |
| `halation` | old, strength 0.03 | V2 scene-referred, like Portra 400's | Antihalation layer |

| Family | Stored edit |
|---|---|
| Red | H −4.5°, S +12%, D +0.6 (lighter) |
| Orange | S −6% |
| Green | H +1.5°, S +13% |
| Cyan | H −9°, S −10% |
| Blue | H +7.5° (holds blue against the cyan shift) |
| Magenta | D +0.6 (lighter) |
| Shadow zone | orange S −40%, yellow S −30%, green S −12%, cyan S −16%, blue S +12%; neutral a −0.004 |
| Highlight zone | red S +35%, orange S +20%, blue S +8%, cyan S −4% |
| Neutral midtone | b −0.004 |

**Grain.** In the filmic_v5 grain wedge, granularity 0.082 puts the EV 0 peak at
0.0098 against Portra 400's 0.0094 (about 4% coarser, a third of a
just-noticeable step), and at −2 EV 0.0155 against 0.0138, grittier, as
reviews describe.

## Measured Result

**Probe** (filmic_v4, analysis v2, adaptive off, effects off, input chroma 0.08;
numbers against no film):

| | Before | After | Target |
|---|---|---|---|
| Neutral L at −4 EV (none 0.222) | 0.257 | 0.239 | 0.241 |
| Neutral a/b at EV 0 | −0.001 / +0.006 | 0.000 / 0.000 | cooler than Portra (−0.001 / +0.006) |
| Neutral a/b at +1 EV | +0.004 / +0.007 | −0.001 / +0.003 | neutral |
| Neutral a/b at −4 EV | −0.005 / −0.009 | −0.013 / −0.012 | green-cyan |

| Family | EV 0 before | EV 0 after | +1 EV before | +1 EV after | −2 EV after | Portra 400 EV 0 |
|---|---|---|---|---|---|---|
| Red | 0.68 | 0.96 (L +0.033) | 0.65 | 0.93 | 0.81 | 0.96 |
| Orange | 0.70 | 0.96 | 0.67 | 0.97 | 0.79 | 0.95 |
| Yellow | 0.79 | 1.02 | 0.70 | 0.98 | 0.89 | 0.97 |
| Green | 1.00 | **1.17** | 0.78 | 1.02 | 1.19 | 0.99 |
| Cyan | 1.01 | 1.08 (−3°) | 0.67 | 0.95 | 1.22 | 1.07 |
| Blue | 1.01 | 1.10 | 0.64 | 0.96 | 1.38 | 1.11 |
| Magenta | 0.85 | 0.99 (L +0.048) | 0.72 | 0.97 | 1.14 | 0.96 |

**Renders.** These were rendered at desktop settings (filmic_v5, analysis v2,
Auto scan): 16 RAWs as old 400H, V2, Portra 400 V2 and Superia 400 V2, plus an
exposure series (film −2, 0, +1, +2 EV) on two portraits for V2 and Portra 400.

- Greens are clearly richer and cooler than Portra's; reds are pinker; whites
  are clean, without Portra's cream.
- Overexposed, 400H keeps its colour (chroma within 1% of EV 0) and softens a
  little more than Portra (5–95% lightness spread 0.66 against 0.69 at +2 EV).
- Underexposed, its shadows go green-cyan (a −0.009) where Portra's go blue.
- V2 renders about a quarter stop brighter than Portra 400 in the midtones
  (median lightness 0.328 against 0.310 on six frames; blacks 0.074 against
  0.070). Neither gamma (1.13 against 1.15) nor the negative curve shape changed
  this; the remaining lever is `tone_response.midtone_contrast` (0.94 against
  Portra's 1.02). The galleries also show 400H scans brighter than Portra's, so it
  was kept on review.

The four-way sheets are in `test-outputs/h4-renders-20261208/sheets/`
(`pro400h_<subject>.jpg`) and the exposure sheets in
`test-outputs/h4-series-20261208/`; the individual renders were pruned.

## Not Established

- The chart prints no reference exposure, so the toe and straight-line positions
  are estimated within about half a stop.
- RMS 4 was mapped to the Print Grain Index scale with an approximate conversion;
  the grain match relies on it and on reports that Portra 400 is finer.
- Gallery lightness mixes film and exposure habit; only half of it was used.
- Frontier against Noritsu scanning changes the look of 400H a lot; the profile
  aims between the two, slightly toward the Frontier's softer palette.
- The fourth layer's benefit under fluorescent and mixed light is not modelled
  beyond the palette.
- The 2020-era 400H was sometimes reported to go dull when stale; not modelled.
