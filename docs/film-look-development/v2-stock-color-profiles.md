# V2 Stock Colour Profiles: Per-Family Hue, Saturation And Depth

Date: 2026-12-04. Stocks: Portra 160, Portra 400, Portra 800, Gold 200,
Superia X-TRA 400, Ektar 100 and Kodachrome 64. CineStill 800T already had one
([800T guide](cinestill-800t-character-guide.md)).

The values are authored starting points for photographic review. They are
informed by published descriptions, user galleries and FilmLab measurements.
They are not measurements of film, and no stock is claimed to match its film.

## What Changed

Each stock gains `authored_character.default_edit_json`, the same mechanism
CineStill 800T uses. It is a version-2 character edit:

- `palette.<family>`: `hue` in OKLab degrees (+ turns counter-clockwise, so red
  moves toward orange), `chroma` as a saturation gain offset (+0.10 = +10%), and
  `depth` as a lightness change in EV (negative = denser).
- `crossover.families.<family>.<zone>`: the same fields, added in one exposure
  zone only.

Family centres are red 29°, orange 55°, yellow 105°, green 145°, cyan 200°,
blue 260° and magenta 330° (`film_character.cpp`). The tonal-cast settings of the
`crossover:` block remain separate, so the Tonal cast slider still controls them.

With scene analysis v2 (the desktop's setting), the engine applies the edit as the
stock's baseline, scaled by Strength, before the user's Color mixer edit
(`apply_authored_stock_character`, `session.cpp`). The mixer's 0 is therefore the
stock's own character.

Portra 400 also changed in two of its broad settings (see
[Portra 400 corrections](#portra-400-corrections)).

## Evidence

**Published descriptions.** Kodak data sheets and independent reviews give the
directions, not the numbers:

- Portra 400: natural skin; a warm, creamy rendering with restrained greens
  ("sage"); blues that hold. Overexposure drifts toward yellow-green highlights
  and cyan shadows.
  [Digital Camera World](https://www.digitalcameraworld.com/reviews/kodak-portra-400-35mm-film-review),
  [Fstoppers](https://fstoppers.com/film/unofficial-film-film-look-long-term-review-kodak-portra-400-502260),
  [Dehancer exposure test](https://www.dehancer.com/learn/articles/Kodak-Portra-400-Exposure-test),
  [Kodak E-4050](https://www.freestylephoto.com/static/pdf/product_pdf/kodak/e4050_Kodak_Portra_400.pdf).
- Portra 160 / 400 / 800: 160 is the least saturated and the most neutral, and
  400 is a little warmer and richer. Accounts of 800 range from "like 400" to
  "more saturated"; Kodak calls it "well balanced color saturation".
  [Fstoppers comparison](https://fstoppers.com/film/sibling-rivalry-comparison-kodaks-portra-160-400-and-800-430820),
  [Kodak E-4040](https://www.freestylephoto.com/static/pdf/product_pdf/kodak/e4040_Kodak_Portra_800.pdf).
- Gold 200: warm, golden yellows and oranges. Reviews disagree on greens. Blues
  are clean but weaker than the warm colours.
  [PetaPixel](https://petapixel.com/2026/09/04/kodak-gold-is-somehow-both-very-popular-and-underappreciated/),
  [Brooklyn Film Camera](https://brooklynfilmcamera.com/blogs/guides/kodak-gold-review),
  [Kodak E-7022](https://www.kodakprofessional.com/sites/default/files/wysiwyg/pro/resources/E7022%20Gold%20tech%20sheet.pdf).
- Superia X-TRA 400: cooler than Kodak, with punchy cool greens, bright pinks
  and magentas, and pinker skin. It has a fourth, cyan-sensitive layer.
  [Fujifilm Superia](https://en.wikipedia.org/wiki/Fujifilm_Superia),
  [Unique Photo](https://www.uniquephoto.com/photoinsider/fujifilm-superia-x-tra-400-profile-punchy-greens-and-forgiving-exposure),
  [Superia vs Ultramax](https://shootitwithfilm.com/fuji-superia-400-vs-kodak-ultramax-400/).
- Ektar 100: "ultra-vivid", with deep reds and blues, ruddy skin and deep skies.
  [Kodak E-4046](https://www.kodakprofessional.com/sites/default/files/2025-07/e4046.pdf),
  [PetaPixel portrait guide](https://petapixel.com/2018/12/27/a-guide-to-shooting-portraits-with-kodak-ektar-100/).
- Kodachrome 64: celebrated reds; strong orange on fair skin; greens and blues
  that read muted beside the reds; K-14 dyes added in processing.
  [Wikipedia](https://en.wikipedia.org/wiki/Kodachrome),
  [Photo.net discussion](https://www.photo.net/discuss/posts/4008810/),
  [35mmc](https://www.35mmc.com/?p=48542).
  The existing [K64 review](kodachrome64-filmlab-review-01.md) also applies.

**Lomography galleries.** About 150 photographs per stock were taken from the
popular and recent galleries of each stock on lomography.com. Gold 200 (300) and
Superia (450) pool their gallery entries; Kodachrome pools five K64 entries
(about 220). For each photograph, every engine colour family records its
chroma-weighted OKLab hue, its median chroma and its lightness. Medians are then
taken across photographs, so each counts once.

Scenes, scanners and edits all vary, so only the differences between stocks are
used.

| Stock | Mean chroma | Red hue | Yellow C / L | Green hue / C90 | Blue hue / C / L | Neutral highlight b |
|---|---|---|---|---|---|---|
| Portra 160 | 0.034 | 27.8° | 0.048 / 0.55 | 143.6° / 0.063 | 246.6° / 0.046 / 0.62 | -0.000 |
| Portra 400 | 0.036 | 30.1° | 0.045 / 0.55 | 141.4° / 0.049 | 251.5° / 0.048 / 0.46 | +0.005 |
| Portra 800 | 0.051 | 30.3° | 0.059 / 0.60 | 140.9° / 0.063 | 250.2° / 0.062 / 0.59 | +0.005 |
| Gold 200 | 0.043 | 30.6° | 0.056 / 0.62 | 138.7° / 0.068 | 249.4° / 0.050 / 0.58 | +0.005 |
| Superia 400 | 0.040 | 28.1° | 0.051 / 0.54 | 140.3° / 0.057 | 254.4° / 0.049 / 0.58 | +0.001 |
| Ektar 100 | 0.043 | 28.7° | 0.051 / 0.65 | 142.5° / 0.058 | 252.5° / 0.057 / 0.51 | +0.003 |
| Kodachrome 64 | 0.052 | 24.8° | 0.053 / 0.59 | 138.7° / 0.058 | 266.8° / 0.075 / 0.51 | -0.003 |

What the galleries support:

- **Portra:** 160 is the most muted, with the most cyan and the lightest skies.
  400 has the most muted greens and yellows. 800 is the most saturated, with the
  strongest reds.
- **Gold:** bright, saturated yellows and the largest share of warm colours.
- **Superia:** neutral rather than warm highlights; lighter, rose-leaning reds;
  violet-leaning blues.
- **Ektar:** the densest, most saturated blues among the negative stocks.
- **Kodachrome:** crimson reds.

Kodachrome's very saturated, violet blues are mostly a scanning artifact. Many
gallery frames show the blue-violet cast an unprofiled scanner gives K-14 slides,
so only the balanced frames informed blues. These show deep yellows, crisp reds,
dense shadows and high contrast. The user-supplied
`0005_A.aDil_The-Kodachrome-Project.jpg` is a digital emulation, not a film
scan. It agrees on deep crimson reds, copper skin and strong blues.

The thumbnails stay outside the repository. The gallery URL lists are under
`.playwright-mcp/` (untracked).

## Per-Stock Decisions

Stored values (H hue, S saturation, D depth in EV):

| Stock | Red | Orange | Yellow | Green | Cyan | Blue | Magenta | Per-tone |
|---|---|---|---|---|---|---|---|---|
| Portra 160 | H -6°, S +14%, D -0.03 | H -4.5°, S +6%, D +0.04 | S -3% | S -5% | H -4.5°, D +0.05 | H -9°, D +0.05 | – | highlight blue S +24%, cyan S +13% |
| Portra 400 (updated 2026-12-06) | H -6°, S +16%, D -0.04 | H -4.5°, S +5%, D +0.03 | – | H -3°, S -16%, D -0.04 | – | H -3°, S +13%, D -0.01 | S -3% | highlight blue S +32%, cyan S +16% |
| Portra 800 | H -6°, S +13%, D -0.05 | H -4.5°, S +3% | S +5%, D -0.03 | S -3%, D -0.04 | S +5%, D -0.03 | S +13%, D -0.07 | S +3% | highlight blue S +24%, cyan S +13% |
| Gold 200 | H -4.5°, D -0.03 | H -3°, S +8% | H -6°, S +10%, D +0.04 | H -6°, S -10% | S -5% | S -6%, D +0.03 | S -3% | highlight blue S +16%, cyan S +8% |
| Superia 400 | H -4.5°, D +0.04 | H -4.5°, S -5%, D +0.03 | H +4.5°, S -3% | H +7.5°, D -0.05 | D -0.03 | H +6°, S +5% | H -4.5°, S +13%, D +0.03 | – |
| Ektar 100 (updated 2026-12-08) | H -4.5°, S +33%, D -0.08 | H -6°, S +19%, D -0.03 | D +0.03 | S -24% | S +3%, D -0.04 | H +3°, S +10%, D -0.10 | S -8% | highlight blue H -6°, S +32%; cyan S +16% |
| Kodachrome 64 | H -10.5°, S +13%, D -0.08 | H -3°, S +6%, D -0.03 | H -4.5°, S +10%, D -0.03 | H -4.5°, S -24%, D -0.02 | H +4.5°, S -3%, D -0.05 | H +4.5°, S +6%, D -0.08 | H -4.5° | – |
| UltraMax 400 | H -9°, S +5%, D -0.03 | S +10% | S +13% | D -0.03 | S -11% | D -0.07 | S -5% | highlight blue S +13%, cyan S +8% |
| ColorPlus 200 (added 2026-12-08) | H -3°, S +20%, D -0.30 | H -12°, S -8%, D -0.20 | S +16%, D +0.30 | H -7.5°, S +12% | S -14% | S +6%, D -0.03 | H +1.5°, S +13% | highlight blue S +16%, cyan S +6%; neutral midtone b +0.009 |
| Pro 400H (added 2026-12-08) | H -4.5°, S +12%, D +0.6 | S -6% | – | H +1.5°, S +13% | H -9°, S -10% | H +7.5° | D +0.6 | shadow orange S -40%, yellow S -30%; highlight red S +35%, orange S +20%; neutral midtone b -0.004 |
| Vision3 250D | H -4.5°, D -0.05 | – | D +0.04 | S -18%, D +0.04 | S -11%, D +0.04 | H +4.5°, S -6% | S -13%, D -0.04 | highlight cyan S +32%, blue S +26% |
| CineStill 400D (added 2026-12-09) | H -9°, D -0.07 | H -1.5°, D -0.04 | S +8% | H +3°, S +12% | – | H +4.5° | – | shadow red/orange/yellow S -25% |
| Fuji Eterna 250D (added 2026-12-09) | H -9°, S +5%, D +0.03 | S +3%, D -0.03 | D -0.07 | H +6°, S +10%, D +0.07 | H -6°, S -6% | D +0.03 | H -4.5°, S +12% | highlight red S +15%, orange/cyan/blue S +10%; shadow red/orange/yellow S -25% |
| Vision3 500T (added 2026-12-09) | S -4%, D -0.03 | – | D +0.03 | H +4.5°, S +5% | S +5% | S -10%, D -0.08 | S -5% | highlight cyan S +24%, blue S +24% |

UltraMax 400 and Vision3 250D were added later the same day, with their own
research: see the [UltraMax 400](ultramax-400-character-guide.md) and
[Vision3 250D](vision3-250d-character-guide.md) guides. Portra 400 was
re-researched and retuned on 2026-12-06: see the
[Portra 400 guide](portra-400-character-guide.md). Its row above and its line
below are current; the measurements further down are from 2026-12-04.
ColorPlus 200 was added on 2026-12-08: see the
[ColorPlus 200 guide](colorplus-200-character-guide.md). Its depth values are in
whole EV because the depth control moves lightness only about 0.03 L per EV.
Ektar 100 was re-researched and retuned on 2026-12-08: see the
[Ektar 100 guide](ektar-100-character-guide.md). Its row above is current; its
lines and measurements further down are from 2026-12-04.
Pro 400H was added on 2026-12-08: see the
[Pro 400H guide](pro-400h-character-guide.md). Its depth values are in whole EV.
Vision3 500T was added on 2026-12-09: see the
[Vision3 500T guide](vision3-500t-character-guide.md).
Fuji Eterna 250D was added on 2026-12-09: see the
[Fuji Eterna 250D guide](fuji-eterna-250d-character-guide.md).
CineStill 400D was added on 2026-12-09: see the
[CineStill 400D guide](cinestill-400d-character-guide.md).

Per-stock intent (also in each YAML):

- **Portra 160:** the quietest Portra. Reds are gentle but distinct and skin is
  luminous. Skies are pale and lean cyan; greens and yellows stay natural.
- **Portra 400:** natural, creamy skin and clean whites; slightly sage greens and
  sunny yellows; reds with body; airy, slightly cyan blues that stay blue as they
  brighten.
- **Portra 800:** the richest Portra. Substantial reds, deep cool greens and dense
  blues sit beside natural skin.
- **Gold 200:** golden, luminous yellows and rich oranges lead. Greens lean warm,
  toward yellow-green. Blues are clean but lighter and quieter than the warm colours.
- **Superia 400:** deep, cool emerald greens; bright pinks and magentas; lighter,
  rose-leaning reds; pinker skin; violet-leaning blues.
- **Ektar 100:** deep saturated reds, ruddy skin and dense deep-blue skies. Greens
  stay vivid but no longer outrun the reds.
- **Kodachrome 64:** dense crimson reds, copper skin, rich golden yellows and deep
  ultramarine blues. Muted, dark greens and cyans let the reds sing.

**How the values were set.** The first pass used the intended net change.

- Later stages damp the edit to about half. These are the shared hue/saturation
  response, compression and tone, and on dense stocks the subtractive density
  stage, which adds saturation back to colours made darker. The stored values are
  therefore the targets scaled by hue ×1.5, saturation ×1.6 and depth ×1.3.
- On Ektar and Kodachrome, darkening greens cancelled their muting. Their greens
  are therefore muted with little or no extra depth.

### Portra 400 Corrections

Two broad Portra 400 settings were older than the V2 review of Portra 160 and 800.
They worked against the authored character:

- **Highlight tonal cast:** 0.14 / 0.21 changed to **0.06 / 0.09**. The old value
  came from a 2026-08-05 rescale of an earlier, stronger crossover. It was three
  times that of the reviewed Portras and turned bright skies peach; a blue patch
  at +1 EV kept only 35% of its colour. Lomography's Portra 400 skies are plainly
  blue. The new value remains warmer than 160 and 800 and below Gold's 0.08 / 0.12.
- **Hue/saturation response:** `red_orange_midtone_compression` 0.30 changed to
  0.24, and `highlight_desaturation` 0.62 to 0.52. Its reds had fallen below
  Portra 160's. Both settings remain slightly above 160's (0.22 / 0.48), and the
  yellow/green muting (0.30) that gives 400 its sage greens is unchanged.

## Measured Result

The [stock-character probe](../../tools/stock_character_probe.py) was run under
the same conditions as earlier measurements: filmic_v4, analysis v2, adaptive off,
grain, halation and bloom off, input chroma 0.08.

Each cell gives the chroma ratio against no film, and the hue change against no
film (shown in brackets), before and after. Rows are stocks at EV 0; the last
column is the blue patch at +1 EV.

| Stock | Red | Orange | Yellow | Green | Cyan | Blue | Magenta | Blue +1 EV |
|---|---|---|---|---|---|---|---|---|
| Portra 160 | 0.84 → 0.91 (+7° → +3°) | 0.84 → 0.88 (+7° → +3°) | 0.90 → 0.91 | 0.95 → 0.97 | 0.92 → 0.93 (-2° → -6°) | 0.91 → 0.90 (-2° → -10°) | 0.89 → 0.88 | 0.56 → 0.60 |
| Portra 400 | 0.85 → 0.92 (+8° → +3°) | 0.85 → 0.86 | 0.87 → 0.81 | 1.01 → 0.91 | 0.92 → 0.95 | 0.91 → 0.97 | 0.92 → 0.94 | 0.35 → 0.60 |
| Portra 800 | 0.97 → 1.06 (+8° → +4°) | 0.98 → 1.03 | 1.02 → 1.04 | 1.08 → 1.09 | 0.97 → 1.04 | 0.97 → 1.06 | 0.94 → 1.04 | 0.61 → 0.71 |
| Gold 200 | 1.06 → 1.09 | 1.08 → 1.14 | 1.15 → 1.20 (+1° → -4°) | 1.14 → 1.10 (-5° → -8°) | 1.10 → 1.04 | 1.06 → 1.01 | 0.98 → 0.94 | 0.73 → 0.73 |
| Superia 400 | 1.01 → 1.05 | 0.99 → 0.98 | 1.04 → 1.02 | 1.22 → 1.19 (-3° → +1°) | 1.14 → 1.16 | 1.10 → 1.17 (-4° → +1°) | 1.03 → 1.11 | 0.72 → 0.76 |
| Ektar 100 | 0.91 → 1.09 | 0.98 → 1.09 | 1.12 → 1.16 | 1.30 → 1.20 | 1.12 → 1.11 | 1.19 → 1.28 | 1.04 → 1.19 | 0.84 → 0.89 |
| Kodachrome 64 | 1.14 → 1.24 (+3° → -3°) | 1.08 → 1.14 | 1.08 → 1.12 (+1° → -3°) | 1.08 → 0.97 | 1.08 → 1.05 | 1.17 → 1.19 | 1.13 → 1.14 | 0.93 → 0.95 |

- Portra now orders 160 < 400 < 800 in red body. Before, 400's reds were no
  richer than 160's.
- Ektar's reds were below neutral and are now vivid. Its blues are the strongest
  of the negatives.
- Kodachrome's reds turn crimson, and its greens drop below neutral.

**Visual check.** Before/after renders cover three RAWs on all seven stocks, with
the desktop's settings and Auto scan on:

- `3071874357.arw`: van, pink paint, red lips, sky.
- `P1011077.RW2`: garden portrait, hair, foliage, dahlias.
- `1959333264.arw`: brick building, blue paint, sky.

The renders are in `test-outputs/stock-color-renders-20261204/` (sheets under
`sheets/`).

- Portra 400 changes most: peach skies become blue on the van and the building.
- Ektar's skies are deeper and its lips denser.
- Kodachrome's lips turn crimson, the portrait's hair copper, and its greens
  quieter.
- The other stocks change subtly, as intended for a baseline.

Probe reports are `test-outputs/stock-color-baseline-20261204/` and
`test-outputs/stock-color-final-20261204/`. The intermediate runs
(`authored-v1`, `-v3`, `-v4`, `-v5-p400`) record the tuning.

An invalid `authored-v2` run was deleted: a script error had truncated the
profiles' characteristic curves. The files were restored from git before any
later measurement.

## Not Established

- No matched film exposures, charts or controlled scans exist, so no hue, chroma
  or depth value is a film measurement.
- Gallery statistics mix scene content, exposure, scanner and editing.
- Kodachrome's blue and violet behaviour remains uncertain because of the
  scan-cast problem.
- Superia's fourth-layer behaviour under fluorescent light is not modelled.
- Ektar's greens still exceed its reds at the probe's patch chroma (1.20 vs 1.09).
  This was accepted as consistent with "vivid landscapes"; review it with foliage.
- Existing saved edits on these stocks adopt the new baseline, and golden images
  that use these stocks will drift. They are not rebaselined here.

`test_v2_stock_authored_character` (`cpp_engine/tests/test_core.cpp`) requires
each V2 colour stock to have a parseable, non-identity authored character. It
also pins the main directions above and keeps Portra 400's highlight cast below
Gold's.
