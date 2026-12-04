# Kodak UltraMax 400: Character Guide And V2 Profile

Date: 2026-12-04. Status: **V2 candidate, awaiting photographic review.** This
guide applies the common [technical axes](stock-character-axes-v1.md) to
UltraMax 400. The values are authored starting points informed by Kodak data,
reviews, a Lomography gallery and FilmLab probe measurements. They are not
measurements of film.

## Intent

UltraMax 400 is Kodak's bright everyday colour film.

- Colour is vivid without being Ektar-loud. Reds are strong and lean slightly
  orange, yellows warm and golden, greens lush and natural, blue skies deep.
- Contrast is snappier than Portra 400, with dense, deep blacks.
- Highlights are warm, at about Gold 200's level, not peach.
- Shadows turn cool cyan when the frame is underexposed or shot in grey light.
- Grain is visible but fine.

## Evidence

Evidence tags: **M** manufacturer, **R** external report, **O** observed gallery
statistics, **H** authored hypothesis.

- **M:** [Kodak E-7023](https://kodakprofessional.com/sites/default/files/wysiwyg/pro/resources/E7023_max_400.pdf)
  (Kodak Alaris, revised 2/16):
  - "consistently bright, vibrant colors with accurate skin-tone reproduction";
    "fine grain and high sharpness".
  - Print Grain Index 46 at 4×6 in. That is close to Portra 800's target (45)
    and Gold's (44), and above Portra 400's (34).
  - The characteristic curves are long and straight, from about log H −2.8 to
    beyond +0.6 (log H ref −1.44), with no shoulder in the plotted range.
  - The blue record is visibly the steepest, about 0.6 density per log H against
    about 0.5 for red and green. Read from the published graph; approximate.
  - "Printing compatible with KODAK GOLD Films": it is designed for consumer
    paper printing.
- **R:** reviews describe it as more saturated than professional films, with
  rich blue skies and lush greens, and no obvious bias towards one hue. Skin is
  good at box speed but yellower than Portra 400, especially when overexposed.
  It has more contrast and coarser grain than Portra 400, and it "falls apart"
  sooner when underexposed. Sources:
  [Digital Camera World](https://www.digitalcameraworld.com/cameras/film-cameras/kodak-ultramax-400-film-review),
  [Analogue Wonderland](https://analoguewonderland.co.uk/blogs/film-review/kodak-ultramax-400-review),
  [Casual Photophile](https://casualphotophile.com/2018/08/15/kodak-ultramax-400-film-review/),
  [PetaPixel](https://petapixel.com/2026/08/14/the-excellent-kodak-ultramax-400-is-an-unfortunate-victim-of-bad-branding/),
  [Analogue Wonderland: UltraMax vs Gold](https://analoguewonderland.co.uk/blogs/film-photography-blog/kodak-ultramax-vs-kodak-gold?page=2).
- **O:** the Lomography galleries for
  [Kodak UltraMax 400](https://www.lomography.com/films/871958665-kodak-ultramax-400/photos)
  and [UltraMax 400 (35mm)](https://www.lomography.com/films/871945457-kodak-ultramax-400-35mm/photos).
  619 usable photos from the popular and recent pages were analysed with the
  method in [V2 stock colour profiles](v2-stock-color-profiles.md#evidence).
  The thumbnails are not kept in the repository.

### Gallery statistics against the anchors

Median per photo: hue is the chroma-weighted OKLab hue, C the median chroma,
C90 the 90th-percentile chroma and L the lightness.

| Stock | Mean C | Red hue / C90 / L | Yellow C / L | Green C / C90 | Blue C90 / L | Neutral b, shadow / highlight |
|---|---|---|---|---|---|---|
| Portra 400 | 0.036 | 30.1° / 0.093 / 0.45 | 0.045 / 0.55 | 0.040 / 0.049 | 0.063 / 0.46 | +0.007 / +0.005 |
| Gold 200 | 0.043 | 30.6° / 0.090 / 0.44 | 0.056 / 0.62 | 0.047 / 0.068 | 0.069 / 0.58 | +0.008 / +0.005 |
| Superia 400 | 0.040 | 28.1° / 0.104 / 0.50 | 0.051 / 0.54 | 0.044 / 0.057 | 0.065 / 0.58 | +0.007 / +0.001 |
| Ektar 100 | 0.043 | 28.7° / 0.095 / 0.45 | 0.051 / 0.65 | 0.043 / 0.058 | 0.081 / 0.51 | +0.003 / +0.003 |
| **UltraMax 400** | **0.041** | **30.2° / 0.101 / 0.44** | **0.053 / 0.59** | **0.046 / 0.062** | **0.069 / 0.52** | **+0.006 / +0.004** |

What the galleries support:

- **Saturation:** overall level with Gold and Superia, clearly above Portra 400.
- **Reds:** as strong as Superia's but with Gold's orange-leaning hue.
- **Yellows and greens:** rich but slightly behind Gold.
- **Blues:** as saturated as Gold's and nearly as dark as Ektar's.
- **Highlights:** close to neutral, not warm. The old 0.15/0.22 cast had no
  support here.
- **Shadows:** the cool shadows of underexposure don't show in the gallery
  medians. Labs balance most frames, so the trait rests on reviews (**R**).

The contact sheet reads the same way: warm, vivid and contrasty, with deep
blacks, golden light, saturated reds, deep blue skies and teal-cyan casts in
fluorescent and grey light.

## Feature-Axes Targets

| Axis | UltraMax target | Evidence |
|---|---|---|
| `T.mid`, `T.slope` | Firmer midtones than Portra 400 and Gold | R, H |
| `T.toe50`, `T.black` | Deep blacks; shadow detail drops sooner than Portra's | R, O |
| `T.shoulder50`, `T.white` | Highlights hold; no display shoulder implied by the film curve | M, H |
| `X.a/X.b` highlights | Warm, at most Gold's level | O, H |
| `X.a/X.b` shadows | Cool cyan, growing with underexposure | R, M (blue record), H |
| `C.ratio` | Gold/Superia level; reds strongest, cyan restrained | O |
| `H` | Reds slightly orange (Gold-like), no global rotation | O |
| `L.delta` | Deep blues; reds slightly dense | O |
| `C.cross` | Blues hold as they brighten (no peach skies) | O |
| Grain | Print Grain Index 46: visible, fine, coarser than Portra 400 | M |
| Halation | Modest: the stock has a conventional antihalation layer | H |

## Profile Changes

| Setting | Before | After | Reason |
|---|---|---|---|
| `crossover.highlight_cast_a/b` | 0.15 / 0.22 | 0.07 / 0.12 | The pre-V2 scale turned skies peach; now Gold's level |
| `crossover.shadow_cast_a/b` | −0.04 / −0.15 | −0.06 / −0.10 | Cyan rather than blue shadows |
| `characteristic_curve.channel_gamma_mult` | [1, 1, 1] | [1.03, 0.99, 0.97] | Curve crossover: cyan-leaning shadows, warm highlights |
| `characteristic_curve.gamma` | 1.28 | 1.22 | Blacks were the most crushed of any colour stock |
| `characteristic_curve.toe_onset` / `toe_hardness` | 3.2 / 0.8 | 3.6 / 0.70 | Same reason |
| `hue_saturation_response.red_orange_midtone_compression` | 0.34 | 0.22 | Reds sat at neutral (1.00) despite the gallery's strong reds |
| `hue_saturation_response.yellow_green_muting` | 0.24 | 0.30 | Greens outran every other colour (1.18) |
| `hue_chroma_gain` red / green / cyan | 0.08 / 0.04 / 0.08 | 0.12 / 0.0 / 0.04 | Same balance |
| `authored_character` | none | red, orange, yellow, green, cyan, blue, magenta, and highlight blue/cyan | See below |
| `grain` | strength 0.34, model unset, PGI target 48 | `default_model: correlated`, strength 0.23, PGI target 46 | Kodak's PGI; correlated model as on Gold/Portra 800 |
| `halation.strength` | 0.10 | 0.07 | Antihalation layer; modest |

The authored character is stored with the usual damping already applied (see
[V2 stock colour profiles](v2-stock-color-profiles.md#per-stock-decisions)):

| Family | Stored edit |
|---|---|
| Red | H −9°, S +5%, D −0.03 |
| Orange | S +10% |
| Yellow | S +13% |
| Green | D −0.03 |
| Cyan | S −11% |
| Blue | D −0.07 |
| Magenta | S −5% |
| Highlight zone | blue S +13%, cyan S +8% |

## Measured Result

The stock-character probe was run with filmic_v4, analysis v2, adaptive off,
grain, halation and bloom off, and input chroma 0.08. Numbers are against no film.

| | Before | After |
|---|---|---|
| Neutral L at −4 EV (none 0.222) | 0.185 | 0.197 |
| Neutral a/b at +1 EV | +0.024 / +0.043 | +0.014 / +0.025 |
| Neutral a/b at −4 EV | −0.006 / −0.025 | −0.012 / −0.016 (cyan) |

Colour response, as chroma ratio and hue change:

| Family | EV 0 before | EV 0 after | +1 EV before | +1 EV after |
|---|---|---|---|---|
| Red | 1.00 (+9°) | 1.12 (+6°) | 1.21 | 1.17 |
| Orange | 0.98 | 1.08 | 1.25 | 1.20 |
| Yellow | 1.04 | 1.07 | 1.23 | 1.15 |
| Green | 1.18 | 1.11 | 1.09 | 0.99 |
| Cyan | 1.10 | 1.06 | 0.71 | 0.77 |
| Blue | 1.11 | 1.07 | 0.60 | 0.74 |
| Magenta | 1.06 | 1.04 | 1.01 | 0.94 |

- Warm colours now lead, as in the galleries.
- Blue at +1 EV kept 0.60 of its colour before and keeps 0.74 now, about
  Gold's 0.73. Skies are blue again.
- Off-neutral hue swings with exposure are smaller.

**Visual check:** `3071874357.arw` (van), `P1011077.RW2` (garden) and
`1959333264.arw` (building) were rendered at desktop settings with Auto scan
on. The sheets are in `test-outputs/um250d-renders-20261204/sheets/`.

- The peach sky on the van and the building became a clean pale blue.
- The lips are a strong red.
- The garden is more vivid: copper hair and saturated dahlias.
- The brick holds its warmth.

Probe reports are in `test-outputs/um250d-baseline-20261204/` and
`test-outputs/um250d-final-20261204/`.

## Not Established

- The −4 EV black (0.197) is still the deepest of the colour negatives. That
  suits UltraMax's reputation for deep shadows, but check it on dark scenes.
- Underexposure behaviour is authored from reviews only. No bracketed UltraMax
  scans were available.
- Grain strength was set from Kodak's Print Grain Index against other stocks'
  targets. It has not yet been compared on 100% crops.
- Fluorescent behaviour (Kodak's filter tables) is not modelled.
