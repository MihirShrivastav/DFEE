# Kodak Vision3 250D: Character Guide And V2 Profile

Date: 2026-12-04. Status: **V2 candidate, awaiting photographic review.** This
guide applies the common [technical axes](stock-character-axes-v1.md) to
Vision3 250D (5207/7207). The values are authored starting points, not
measurements of film.

## Intent And Readout

Vision3 250D is a daylight cinema negative for scanning and colour grading.

- **Default readout:** the scanned ECN-2 negative, which is how still
  photographers use it. That gives flat-ish, natural, gentle colour.
- **Cinema print look:** belongs to the Print tab (`kodak_2383`), not to the
  stock. See the [Kodak 2383 print guide](kodak-2383-print-guide.md).

The target look:

- Gentle, accurate colour, the quietest of the V2 colour negatives.
- Deep but quiet reds, light olive greens, airy cyan-teal skies that keep their
  colour into the highlights, and muted magentas.
- Neutral blacks and whites.
- Very fine grain, and almost no halation because of the rem-jet backing.

It must stay distinct from three neighbours:

- **Fuji Eterna 250D:** more muted and flatter. It measures 0.62 on reds.
- **CineStill 400D:** warmer highlights, and halation, because it has no rem-jet.
- **Portra 160:** a still-photography negative with warmer highlights.

## Evidence

Evidence tags: **M** manufacturer, **R** external report, **O** observed gallery
statistics, **H** authored hypothesis.

- **M:** [Kodak H-1-5207](https://www.kodak.com/content/products-brochures/Film/VISION3-250D-Technical-Data-EN.pdf)
  (March 2022).
  - **Colour:** "outstanding skin tones and color reproduction".
  - **Latitude:** "2 stops of extended highlight latitude"; "noticeably reduced
    grain in shadows".
  - **Balance:** 5500 K daylight; EI 64 under tungsten with an 80A filter.
  - **Base:** acetate base with **rem-jet backing**.
  - **Curves:** the sensitometric curves for R, G and B run **parallel**. They
    are straight from about −3 to +6 camera stops and roll off gently above.
  - **Grain:** diffuse rms granularity σD of about 0.004–0.006 at mid densities,
    which is very low.
  - **Use:** designed for the digital intermediate process and for printing to
    LAD aims.
- **R:**
  - ECN-2 scans are "deliberately low in contrast" and "very flat, as it's
    intended to be scanned and then undergo colour timing". Colour is more
    muted than C-41 cross-processing.
  - Latitude is very wide, and shadow detail is good.
  - Skin tones get mixed reports, which depend on the lab and the scan.
  - Sources:
    [35mmc ECN-2 vs C-41](https://www.35mmc.com/03/07/2019/kodak-vision-3-250d-c41-ecn2-comparison/),
    [Emulsive review](https://emulsive.org/reviews/film-reviews/film-review-35mm-kodak-vision3-250d-motion-picture-film-5207),
    [Eclectachrome](https://eclectachrome.substack.com/p/is-vision3-250d-the-perfect-mid-day),
    [Photrio discussion](https://www.photrio.com/forum/threads/anyone-try-kodak-vision3-250d-35mm-motion-picture-film-5207.163190).
- **O:** the Lomography gallery for
  [Kodak Vision3 250D](https://www.lomography.com/films/871939862-kodak-vision3-250d/photos).
  - 293 usable photos.
  - Scans mix home and lab ECN-2, and some C-41 cross-processing; only
    differences against the other stocks are used.

### Gallery statistics against the anchors

| Stock | Mean C | Red C / L | Yellow C / L | Green C90 / L | Cyan C / L | Blue hue / C | Magenta C / L | Neutral a, shadow |
|---|---|---|---|---|---|---|---|---|
| Portra 160 | 0.034 | 0.054 / 0.43 | 0.048 / 0.55 | 0.063 / 0.50 | 0.043 / 0.66 | 246.6° / 0.046 | 0.044 / 0.43 | −0.000 |
| Portra 400 | 0.036 | 0.063 / 0.45 | 0.045 / 0.55 | 0.049 / 0.37 | 0.040 / 0.48 | 251.5° / 0.048 | 0.047 / 0.36 | −0.005 |
| **Vision3 250D** | **0.033** | **0.053 / 0.38** | **0.050 / 0.66** | **0.054 / 0.52** | **0.039 / 0.66** | **255.1° / 0.046** | **0.038 / 0.34** | **+0.008** |

What the galleries support:

- **Saturation:** the lowest of every stock measured.
- **Reds:** the darkest reds, and no more saturated than Portra 160's.
- **Light colours:** light yellows, greens and cyans; greens have the lowest
  peak chroma.
- **Blues:** lean slightly violet.
- **Magentas:** muted and dark.
- **Shadows:** neutral shadows lean a little magenta. A scanner or ECN-2
  effect is plausible, so this is not authored.

The contact sheet reads the same way: soft, airy and natural, with pastel
cyan-teal skies, creamy highlights, olive greens and gentle coral reds.

## Feature-Axes Targets

| Axis | Vision3 250D target | Evidence |
|---|---|---|
| `T.mid`, `T.slope` | The lowest midtone contrast of the V2 negatives | M, R |
| `T.toe50`, `T.black` | Long, open toe, but a true black (no haze) | M, H |
| `T.shoulder50`, `T.white` | The longest, softest shoulder: highlights roll rather than clip | M |
| `X.a/X.b` | Near neutral at every exposure; the dye curves run parallel | M, O |
| `C.ratio` | The quietest V2 colour negative | O, R |
| `L.delta` | Reds deeper; greens, cyans and yellows lighter | O |
| `C.cross` | Cyan and blue keep colour into the highlights | O, H |
| Grain | Finest of the V2 negatives | M |
| Halation | Near zero (rem-jet) | M |

## Profile Changes

| Setting | Before | After | Reason |
|---|---|---|---|
| `crossover.highlight_cast_a/b` | 0.09 / 0.13 | 0.03 / 0.05 | Parallel curves; the gallery highlights are neutral |
| `crossover.shadow_cast_a/b` | −0.03 / −0.10 | −0.02 / −0.06 | Same reason |
| `characteristic_curve.toe_hardness` | 0.50 | 0.65 | The −4 EV neutral was lifted almost to Eterna's level |
| `channel_gamma_mult` | [1, 1, 1] | [1, 1, 1], now documented | Kodak's curves run parallel |
| `hue_saturation_response.cyan_blue_highlight_compression` | 0.34 | 0.24 | Skies lost half their colour at +1 EV |
| `authored_character` | none | red, yellow, green, cyan, blue, magenta, and highlight cyan/blue | See below |
| `grain` | strength 0.22, model unset, PGI target 31 | `default_model: correlated`, strength 0.13, PGI target 29 | Kodak rms; just finer than Portra 160 (0.14) |
| `halation.strength` | 0.06 | 0.02 | Rem-jet backing |

The tone curve otherwise stays as it was. Gamma 1.08 is already the lowest of
the V2 negatives, and the latitude is 11.4 stops.

Stored authored character (damping applied):

| Family | Stored edit |
|---|---|
| Red | H −4.5°, D −0.05 |
| Yellow | D +0.04 |
| Green | S −18%, D +0.04 |
| Cyan | S −11%, D +0.04 |
| Blue | H +4.5°, S −6% |
| Magenta | S −13%, D −0.04 |
| Highlight zone | cyan S +32%, blue S +26% |

## Measured Result

The conditions are the same as for UltraMax.

| | Before | After |
|---|---|---|
| Neutral L at −4 EV (none 0.222) | 0.255 | 0.244 (Portra 400: 0.243) |
| Neutral a/b at +1 EV | +0.009 / +0.021 | +0.003 / +0.010 |

Colour response, as chroma ratio and hue change:

| Family | EV 0 before | EV 0 after | +1 EV before | +1 EV after |
|---|---|---|---|---|
| Red | 0.84 (+7°) | 0.79 (+2°) | 0.84 | 0.71 |
| Orange | 0.84 | 0.80 | 0.89 | 0.75 |
| Yellow | 0.92 | 0.88 | 0.89 | 0.79 |
| Green | 1.02 | 0.92 | 0.80 | 0.76 |
| Cyan | 0.96 | 0.92 | 0.55 | 0.67 |
| Blue | 0.93 | 0.93 | 0.51 | 0.66 |
| Magenta | 0.94 | 0.85 | 0.81 | 0.70 |

- The palette is now the quietest of the V2 colour negatives, with warm hues
  no longer rotated toward orange.
- Skies keep more colour as they brighten.
- Eterna 250D remains clearly more muted (reds 0.62).

**Visual check:** the same three RAWs as for UltraMax, at desktop settings with
Auto scan on. The sheets are in `test-outputs/um250d-renders-20261204/sheets/`.

- Skies are cleaner and bluer, without the old warm tint.
- Reds are deeper.
- Foliage is quieter.
- The image remains soft and natural.

## Not Established

- "Scanned ECN-2" is a readout choice. Real scans range from flat log-like
  transfers to graded results; the profile sits at a moderate, finished-looking
  scan.
- The neutral shadows lean slightly magenta in the gallery; this is not
  authored and may be a scanner or processing effect.
- Its +1 EV red and orange (0.71/0.75) fall more than Portra 160's. Review this
  on sunlit skin.
- Tungsten use (EI 64 with an 80A filter) is not modelled; the stock stays
  daylight-balanced (5500 K default).
