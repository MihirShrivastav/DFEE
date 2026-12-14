# Astia 100F Colour Character Guide

Status: appearance goals and failure criteria for `astia_100`, written for the 2026-12
reversal-stage fit. The sources are:
- Fujifilm's bulletin AF3-149E;
- a measured set of web scans;
- a few user reviews.

This guide is not a measurement of the film and makes no accuracy claim. It replaces
the targets in `docs/film-look-development/astia-100f-behavior.md` for the reversal stage.

## The Intended Character

Fujichrome Astia 100F (RAP100F, 2003) is Fujifilm's portrait and fashion slide. Fuji describes
it as having the "softest tones and subdued colors among FUJICHROME films", skin "reproduced
with smooth and naturally continuous gradation from the highlights to the shadows", and "the
world's highest level of color fidelity in the reproduction of costumes, accessories and other
subtly colored subjects". Users agree on:
- natural, not extreme, saturation;
- fine grain;
- skin tones as its strength;
- low contrast for a slide.

An Astia render should look like a slide shot for a fashion catalogue:
- skin with smooth, continuous gradation;
- highlights that are creamy rather than chromatic;
- colours that are clean but quiet;
- still a slide: real blacks, not a negative-film look.

Astia is **not** "Provia with less saturation". Its dyes are the purer, Velvia-generation dyes,
so its colours are clean, not muddy. The quietness comes from the gentler curve and the
subdued highlights.

## Evidence And Limits

| Source | What it gives | Trust |
| --- | --- | --- |
| Fujifilm AF3-149E bulletin (2003) | Curves, spectral dye density, granularity, push/pull, technology notes | Manufacturer data; vector figures |
| `docs/film-look-development/astia100f-reversal-data.md` | Digitised density tables, aim and crosstalk | Derived from the bulletin, with an overlay check |
| `docs/film-look-development/astia100f-reference-metrics.json` | Family chroma and lightness, casts, shadow depth, highlight chroma from 247 web scans | Flared and re-balanced scans; deltas are directions only |
| Canon Classics user review (2024) | "Low grain, natural colors", "won't have extreme color saturation", "decent latitude" | One user |
| Photo.net and Photrio threads, seen only as search snippets | "very low contrast for a color transparency film", skin praised; one report of a slight warm/yellow cast | Not read in full (the sites refuse automated reading); weak |
| Alex Burke (2013), ShootTokyo | Real-film landscape and street examples; Burke reports warm/yellow tendencies | Filters, scans and edits confound them |

Fujifilm's X-series "ASTIA/Soft" film simulation is a digital look with the same name. It is
not evidence about the film, and the corpus filter removes it.

## Film Behaviour From The Data

- **The gentlest curve of the Fuji slides.** The mid-scale slope from D 2.5 to 0.5 is 1.64,
  against 1.73 for Provia 100F and 2.06 for Velvia 100. That range spans 1.22 log H. This is
  the data behind "softest tones". Midtones step more gently and skin gradations stay long.
- **Even D-max, blue highest.** The dense ends are B 3.50, G 3.43 and R 3.30, with clear film
  at 0.14.
  - The layers spread over 0.20 D, between Provia (0.14) and Velvia (0.44).
  - Red is the lowest and blue the highest, so the deepest blacks pass a little more red and
    the least blue: a very faint warm black, not Provia's faint magenta.
  - Below about D 2.0 the three curves coincide, so midtones and highlights are neutral by
    construction.
- **Pure dyes.** The dye figure is Velvia 100's, reused point for point. That fits the
  bulletin's statement about the same X, V and S couplers with "drastic reduction in auxiliary
  absorptive components (which cause muddiness)". Crosstalk is low, at Velvia's level. Colours
  separate cleanly. The fit must not mute them with broad desaturation that makes them muddy.
- **Densest clear film.** Clear film is 0.14, against Provia's 0.09. The brightest highlight is a
  touch lower. That is a little of the "creamy" highlight.
- **Latitude.** The bulletin allows push or pull from −1/2 to +2 stops "with minimal changes in
  color balance and gradation". Users call it forgiving of slight overexposure and unforgiving
  of underexposure. The reversal stage models exposure; it is not softened further.

## Colour Families

Hue words follow the OKLCH sectors used by `tools/reversal_reference_metrics.py`.

### Skin: The Reference Family
- Corpus skin C50 is 0.057, a touch below Provia's 0.060.
- Gradation from highlight to shadow is smooth and continuous. There are no tonal steps across
  a cheek, and no orange or pink push.
- Skin chroma stays below the red family's chroma peak.

### Reds: Natural, Present
- C50 0.041, a little above Provia (0.037) and below Velvia (0.052). Costume reds stay red and
  keep their folds. They are not dulled to brick.

### Oranges And Warm Tones: Quiet
- C50 0.028, like Provia's, far below Velvia's 0.092.

### Yellows: Clean
- C50 0.047, at Provia's and Velvia's level. Not ochre, not neon.

### Greens: Natural, Softer Than Provia
- C50 0.037, below Provia (0.045) and level with Velvia (0.036). Foliage is natural and quiet.
  It is not olive or grey.

### Cyans: Restrained
- C50 0.028, below Provia (0.039).

### Blues And Skies: Clear, Soft
- C50 0.043, between Provia and Velvia. Skies are blue but soft, not dense or cyan.

### Violets And Purples: Kept Separate
- C50 0.030. They are not merged into blue or pink.

### Highlights: Creamy
- This is the clearest corpus difference. Chroma at L 0.75 is 0.042, against Provia's 0.061
  and Velvia's 0.053. At L 0.85 it is 0.031, against 0.041 and 0.038. Bright colours fade
  gently toward white rather than staying saturated.

### Whites, Greys And Blacks
- Clear film and speculars render white, and midtone greys neutral. The corpus mid cast is
  a +0.003, b +0.001: negligible. The reported warm or yellow tendency is not authored.
- Blacks are deep, with at most a barely visible warm lean.
- Shadows are more open than Provia's in the corpus (shadow depth 0.161, against 0.130). That
  comes from the gentler curve and from scanning. Blacks are never lifted toward grey or milk.

## Corpus Evidence

**Openverse** (`astia100f-reference-metrics.json`): 247 web scans measured with no failures,
from a register of 247 Creative Commons Flickr photos. The filter removes the following:
- Fuji digital cameras and their ASTIA/Soft simulation;
- other Fuji slides;
- cross-processing;
- emulations.

Wikimedia Commons contributed nothing that passed the filter. A few photographers dominate the
set (the largest has 53 photos). Many photos are medium format, shot in Japan.

| Family | C50 Astia | C50 Provia 100F corpus | C50 Velvia 100 corpus |
| --- | --- | --- | --- |
| red | 0.041 | 0.037 | 0.052 |
| orange | 0.028 | 0.029 | 0.092 |
| yellow | 0.047 | 0.051 | 0.049 |
| green | 0.037 | 0.045 | 0.036 |
| cyan | 0.028 | 0.039 | 0.028 |
| blue | 0.043 | 0.041 | 0.048 |
| purple | 0.030 | 0.032 | 0.037 |
| skin | 0.057 | 0.060 | 0.067 |
| earth | 0.036 | 0.035 | 0.040 |

| | Astia | Provia | Velvia |
| --- | --- | --- | --- |
| Neutral share | 0.27 | 0.26 | 0.18 |
| Shadow depth (L of darkest 5%) | 0.161 | 0.130 | 0.134 |
| Highlight chroma at L 0.75 | 0.042 | 0.061 | 0.053 |

The deltas are directions to check, not targets.

## Failure Criteria

A render fails the Astia 100F character if any of these holds on the 19-photo review sheet,
compared with the fitted Provia 100F render of the same photo:

1. Clear film, speculars or white objects in sun render tinted, or the mid-zone neutral cast
   exceeds |a| or |b| of 0.01. This includes an authored warm or yellow cast.
2. Blacks are lifted or milky (shadow depth L above the corpus median, 0.161), or they lean
   green, cyan or blue.
3. It reads as Provia: the median highlight chroma at L 0.75 or above is at or above the Provia
   render's, or green is at or above the Provia render's.
4. It reads as muddy or grey: any colour family other than skin falls below 0.75× the Provia
   render's, or foliage turns olive.
5. Skin shows tonal steps, goes pink or orange, or its chroma exceeds the red family's C90
   (portrait_indoor, portrait_market, portrait_street, portrait_window).
6. Reds lose their folds or turn brick (car_a, car_b, portrait_street, red_food_board).
7. Clear sky turns cyan or posterises (skyline_b, skyline_c, skyline_d).
8. Pastels collapse to grey or are boosted to candy (flowers_c, flowers_d).
9. Highlights clip harder than the curve allows.

## Implementation State

- Reversal density from AF3-149E: done (`astia100f-reversal-data.md`).
- References: Openverse register and metrics.
- Colour fit: done in 1 round (`astia100f-reversal-review-01.md`). The authored warm casts were
  removed and yellow muting and red-orange compression eased. One tied flag was accepted.

## Source Register

- Fujifilm, *FUJICHROME ASTIA 100F Professional [RAP100F] Product Information Bulletin*,
  AF3-149E (2003), filmcolors.org mirror:
  <https://filmcolors.org/wp-content/uploads/2025/12/Fujichrome-Astia-100F-Professional-RAP100F_AF3-149E.pdf>.
- Canon Classics, *Fujichrome Astia 100F* user review (2024):
  <https://canonclassics.com/fujichrome-astia-100f/40-58>.
- Photo.net, *Fuji Astia 100F* thread: <https://www.photo.net/forums/topic/340608-fuji-astia-100f/>
  (search snippets only; the page refused automated reading).
- Photrio, *Starting with slides (Fuji Astia questions)*:
  <https://www.photrio.com/forum/threads/starting-with-slides-fuji-astia-questions.46186>
  (search snippets only).
- Alex Burke, *Color film choices for landscapes* (2013):
  <https://www.alexburkephoto.com/blog/2013/02/25/color-film-choices-for-landscapes>.
- ShootTokyo, *Shooting film: Fuji Astia 100F*: <https://shoottokyo.com/blog/shooting-film-fuji-astia-100f>.
