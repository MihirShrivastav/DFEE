# Kodak Ektar 100: Character Guide And V2 Profile

Date: 2026-12-08. Status: **V2, reviewed on rendered sheets.** This guide applies
the common [technical axes](stock-character-axes-v1.md) to Ektar 100. The
values are authored starting points informed by Kodak's data sheet, reviews,
Lomography galleries and FilmLab probe measurements. They are not measurements
of film.

## Intent

Ektar 100 is Kodak's finest-grained, most saturated colour negative.

- It is the most vivid of the Kodak negatives in blues. Skies are deep and stay
  blue as they brighten, instead of fading to pale or peach.
- Reds lean crimson rather than orange, and skin comes out ruddy.
- Greens are quieter than its reputation suggests: no more saturated than
  Portra 400, and slightly cool.
- Oranges and yellows are strong but below Gold 200's warmth. Ektar is punchy and
  neutral-to-cool, not golden.
- The neutral cast is small. Shadows go slightly blue-cyan when underexposed;
  highlights turn a little warmer and paler when overexposed.
- Contrast is higher than Portra's, with true blacks and no haze.
- Grain is the finest of the colour negatives.

## Evidence

Evidence tags: **M** manufacturer, **R** external report, **O** observed
statistics, **H** authored hypothesis.

- **M:** Kodak [E-4046 Ektar 100 data sheet](https://www.kodakprofessional.com/sites/default/files/2025-07/e4046.pdf).
  - Print Grain Index under 25 at 4×6 from 35 mm (38 at 8×10, 66 at 16×20), the
    finest Kodak colour negative.
  - Characteristic curves (Status M, reference log H −0.84): the toe starts about
    4 stops under the reference grey and runs about 2 stops into D-min. The
    records stay straight to log H +1.2, about 6.8 stops over, with no shoulder
    in the plotted range. The blue record is the steepest (slope about 0.62
    against about 0.52 for green and red), which the scan's balance absorbs.
  - Resolution: MTF 50% at about 40–60 cycles/mm. ESTAR base in 120.
- **R:** reviews and lab notes.
  - Agreed: high saturation, deep skies, red or ruddy skin, and a tendency
    toward magenta in skin.
  - [Adorama](https://www.adorama.com/alc/product-review-kodak-ektar-100-120-roll-film-test):
    biased toward red, less saturated greens; latitude about 4–5 stops over and
    2–3 under.
  - A [Pentax Forums exposure test](https://www.pentaxforums.com/forums/8-film-slrs-compact-film-cameras/66735-ektar-exposure-tests-2-2-stops.html)
    (read from search summaries; the page refused automated fetches):
    overexposure lowers contrast and saturation, underexposure turns magenta and
    exaggerates saturation. Other reports describe a blue cast when
    underexposed.
  - Also used: [PetaPixel portrait guide](https://petapixel.com/2018/12/27/a-guide-to-shooting-portraits-with-kodak-ektar-100/),
    [Casual Photophile](https://casualphotophile.com/2020/10/16/ektar-100/),
    [Lens Lurker](https://lenslurker.com/kodak-ektar-100/),
    [Digital Camera World](https://www.digitalcameraworld.com/au/cameras/film-cameras/kodak-ektar-100-film-review-demands-precision-rewards-excellence),
    [The Phoblographer](https://www.thephoblographer.com/2017/02/22/review-kodak-ektar-100-35mm-and-120-various-formats/).
- **O, gallery:** the Lomography galleries for
  [Kodak Ektar 100 (35mm)](https://www.lomography.com/films/871957249-kodak-ektar-100-35mm/photos)
  and its general Ektar 100 gallery, 456 usable photos in total. They were analysed with the method in
  [V2 stock colour profiles](v2-stock-color-profiles.md#evidence), against the
  Gold 200, UltraMax 400 and Portra 400 galleries. The thumbnails are not kept
  in the repository.

### Gallery statistics against the anchors

Median chroma C, hue and lightness L per family (OKLab), all Ektar photos
against the anchors:

| Family | Ektar | Gold 200 | UltraMax 400 | Portra 400 |
|---|---|---|---|---|
| Red | C 0.057, 28.4°, L 0.49 | C 0.060, 30.6°, L 0.44 | C 0.066, 30.2° | C 0.063, 30.1° |
| Green | C 0.045, 140° | C 0.047, 139° | C 0.046, 142° | C 0.040, 141° |
| Cyan | C 0.043 | C 0.048 | C 0.044 | C 0.040 |
| Blue | **C 0.054**, 250° | C 0.050 | C 0.049 | C 0.048 |
| Neutral midtone a/b | −0.002 / +0.004 | −0.001 / +0.008 | −0.003 / +0.005 | −0.004 / +0.008 |

- The galleries agree that blue is Ektar's most saturated family, that its
  neutrals are the least warm, and that its reds lean slightly crimson.
- They disagree on red saturation and on shadow depth: the two Lomography
  galleries (140 and 316 photos) differ by more than the gap between stocks
  (red C 0.064 against 0.055; Gold 0.060). Subject choice probably weighs more
  here than for the consumer stocks (H). So saturation *levels* were not taken
  from the galleries; only the agreed directions were applied.

## Targets

| Axis | Ektar target | Evidence |
|---|---|---|
| `T.mid`, `T.slope` | Steeper than Gold and Portra (gamma 1.30 kept) | M, R |
| `T.toe50`, `T.black` | Toe about 4 stops under grey; true black, no lift | M |
| `T.shoulder50` | No shoulder within about 6.6 stops over | M |
| `X.a/X.b` highlights | Small, a hint warm, below Gold's; grows with overexposure | O, R |
| `X.a/X.b` shadows | Slightly cool; blue-cyan with underexposure | O, R |
| `C.ratio` | Blue the highest of the negatives; reds strong; greens near Portra | O, R |
| `H` | Reds crimson of Gold and Portra | O |
| `C.cross` | Blues and cyans keep their colour at +1 EV | O, R |
| Grain | Finest of the colour negatives, below Vision3 250D and Portra 160 | M |
| Halation | Low; antihalation layer, slow emulsion | M, H |

## Profile Changes

| Setting | Before | After | Reason |
|---|---|---|---|
| `negative.*` (new) | latitude-derived defaults | toe_start −3.9, toe_span 2.0, shoulder_start 6.6, shoulder_span 3.0 | E-4046 toe and straight line under filmic_v5 |
| `characteristic_curve.toe_onset` / `toe_hardness` | 2.9 / 0.82 | 3.6 / 0.65 | Longer, gentler toe from E-4046; fixes shadow colour loss at film −2 EV |
| `characteristic_curve.channel_gamma_mult` | [1, 1, 1] | [1.01, 1.0, 0.98] | Hint-warm highlights, slightly cool shadows |
| `crossover.shadow_cast_a` | −0.03 | −0.01 | Less cyan in shadows at normal exposure (+0.02 tried; read magenta, rejected) |
| `crossover.exposure_sensitivity` | 0.30 | 0.45 | Casts grow off normal exposure, as reported |
| `hue_saturation_response.cyan_blue_highlight_compression` | 0.30 | 0.10 | Bright skies kept their blue |
| `hue_chroma_gain` green / blue | 0.10 / 0.12 | 0.02 / 0.06 | Greens no longer outrun reds; blue moved to the authored character |
| `authored_character` | red S +29%, magenta S +6%, highlight blue H −6° | red S +33%, magenta S −8%, highlight blue S +32%, highlight cyan S +16% | Ruddier reds, calmer magentas, skies that hold |
| `grain` | model unset, no granularity | `default_model: correlated`, granularity 0.026 | Finest negative grain (see below) |
| `halation.strength` | 0.08 | 0.06 | Slow, fine emulsion with antihalation |

**Grain.** In filmic_v5 visible grain is the granularity G amplified by the
curve's slope, and Ektar's curve is steeper than the others. G 0.035 left
Ektar's visible grain only 3% under Portra 160's and above Vision3 250D's. At
G 0.026 the EV 0 wedge peak is 0.0050, against 0.0061 for 250D and 0.0069 for
Portra 160. That is about 1.5 just-noticeable steps finer than Portra 160, on the
step that Portra 160 and 400 (PGI 29 and 37) show.

## Measured Result

**Probe.** The stock-character probe was run with filmic_v4, analysis v2,
adaptive off, effects off and input chroma 0.08. Numbers are against no film.

| | Before | After |
|---|---|---|
| Neutral L at −4 EV (none 0.222) | 0.192 | 0.207 |
| Neutral a/b at EV 0 | −0.001 / +0.006 | +0.001 / +0.008 |
| Neutral a/b at +1 EV | +0.010 / +0.012 | +0.007 / +0.016 |
| Neutral a/b at −4 EV | −0.005 / −0.010 | −0.004 / −0.014 |

Chroma ratio at EV 0 and at +1 EV:

| Family | EV 0 before | EV 0 after | +1 EV before | +1 EV after | Gold 200 EV 0 |
|---|---|---|---|---|---|
| Red | 1.09 | 1.09 | 1.05 | 1.05 | 1.09 |
| Orange | 1.09 | 1.11 | 1.08 | 1.09 | 1.14 |
| Yellow | 1.16 | 1.14 | 1.07 | 1.06 | 1.20 |
| Green | 1.20 | 1.11 | 0.99 | 0.98 | 1.10 |
| Cyan | 1.11 | 1.10 | 0.88 | 0.99 | 1.04 |
| Blue | 1.28 | 1.28 | 0.89 | **1.02** | 1.01 |
| Magenta | 1.19 | 1.07 | 1.01 | 0.99 | 0.94 |

**Exposure (filmic_v5, Auto scan).** Each render was compared with the same
stock's film 0 EV render. At film −2 EV the old profile lost 14% of its shadow
colour (0.86). V2 keeps it (1.00), like Gold and Portra.

**Renders.** These were rendered at desktop settings (filmic_v5, analysis v2,
Auto scan), as old Ektar, V2, Portra 400 V2 and Gold 200 V2. There were 11 mixed
RAWs and 18 skyline and sky RAWs, then 15 fresh RAWs with V2 only.

- **Skies:** V2's blue is 6–12% more saturated than Portra 400's on clear and
  dusk skies and equal on pale hazy ones; it is 16–63% above Gold 200's.
- **Warm colours and greens:** these were measured on the same pixels across the
  11 mixed photos.

  | Family | vs Portra 400 | vs Gold 200 | Hue (Ektar / Portra / Gold) |
  |---|---|---|---|
  | Red | +6% | +4% | 30° / 34° / 32° |
  | Orange | +12% | −5% | 56° / 60° / 57° |
  | Yellow | +13% | −10% | 88° / 89° / 84° |
  | Green | +2% | −5% | 129° / 127° / 125° |

- Portrait skin is ruddier than Portra's and Gold's. Lanterns are redder than
  Gold's and less amber. Warm colours render slightly darker, so they look
  dense rather than bright.

The individual comparison renders were pruned after review. Kept (not in the
repository): the four-way sheets in `test-outputs/ektar-renders-20261208/sheets_c4/`,
`ektar-sky-20261208/sheets/` and `ektar-sky2-20261208/sheets/`, and the 15 V2
renders and contact sheets in `ektar-fresh-20261208/`.

## Not Established

- Red saturation: reviews call Ektar's reds strong, but the galleries disagree.
  Reds were left at the old level, level with Gold and above Portra. Raising red
  saturation by about 8–10% is the next step if reds read too quiet.
- Underexposure cast: reports split between magenta and blue. The profile
  follows the galleries' cool shadows (blue-cyan).
- The steeper blue record on E-4046 is absorbed by the scan balance and is not
  modelled as a separate contrast.
- The Pentax and Photrio exposure tests could only be read through search
  summaries, so no per-stop data was used.
- Grain was matched with the filmic_v5 grain wedge, not against scanned film.
