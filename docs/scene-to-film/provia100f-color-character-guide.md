# Provia 100F Colour Character Guide

Status: appearance goals and failure criteria for `provia_100f`, written for the 2026-12
reversal-stage fit. The sources are:
- Fujifilm's bulletin and product page;
- published reviews, including one controlled comparison;
- two measured sets of web scans.

This guide is not a measurement of the film and makes no accuracy claim.

## The Intended Character

Fujichrome Provia 100F (RDP III, 2000) is Fujifilm's neutral, general-purpose slide. Fuji
describes it as having "medium color-saturation and contrast", "the most brilliant primaries
without sacrificing the delicate pastels", and "excellent highlight-to-shadow gradation
linearity". Reviewers agree on the shape of it:
- balanced, true-to-life colour with no hyper-real push;
- rich greens and blue skies;
- good skin, "without making your subjects look like boiled prawns";
- less saturation and slightly less contrast than Velvia.

A Provia 100F render should look like a well-exposed slide on a lightbox:
- clean, deep blacks;
- neutrals that stay neutral;
- primaries that are clear but not loud;
- pastels kept as colour rather than greyed out.

Provia is **not** "Velvia with the saturation turned down". Its warm colours are clearly calmer
than Velvia's, but its greens and cyans are not.

The profile is faithful, faults included. The film's documented habits are kept:
- narrow latitude (highlight detail suffers from about +1 EV, shadow detail from about −1 EV);
- slightly bluer skies in bright light;
- loss of saturation when overexposed.

## Evidence And Limits

| Source | What it gives | Trust |
| --- | --- | --- |
| Fujifilm 163AR0129B bulletin (2017, Japanese) | Curves, spectral dye density, granularity, resolution | Manufacturer data; the figures are raster images, read by guided tracing |
| `docs/film-look-development/provia100f-reversal-data.md` | Digitised density tables, aim and crosstalk | Derived from the bulletin, with an overlay check |
| Fujifilm US product page | Colour and latitude claims | Marketing-framed manufacturer claims |
| Luminous Landscape, Jonathan Sachs, *Velvia vs Provia 100F* (2009) | Side-by-side test: saturation, neutrals, skies, contrast | The only controlled comparison; one batch, one chemistry |
| EMULSIVE review (2015, updated 2020) | Balance, skies in bright light, skin, greens, overexposure | One experienced reviewer |
| Casual Photophile (2017) | Colour balance, bracketed latitude | One reviewer, bracketed tests |
| Richard Haw (2020) | Neutral but rich colour, skin, overexposure, metering | One reviewer |
| `provia100f-reference-metrics.json` | Family chroma and lightness, casts, shadow depth from 400 web scans | Flared and re-balanced scans; deltas are directions only |
| The Darkroom lab's Provia 100F gallery (30 user photos, measured locally, not committed) | The same metrics on one lab's scans | One lab's scanning; a check on the Flickr set |

Three review pages refused automated reading (analog.cafe, Shutterbug, Photrio). They are not
used.

## Film Behaviour From The Data

- **Low, even D-max.** The dense ends are G 3.42, B 3.33 and R 3.28, with clear film at 0.09.
  - The layers spread over only 0.14 D, against 0.44 D for Velvia 100.
  - As with Velvia, red is the lowest, so the deepest blacks pass a little more red: a very
    faint magenta-red black, about a third of Velvia's.
- **One shared curve.** All three channels are a single curve from D 1.9 down to clear film.
  Midtones and highlights are neutral by construction. This matches Fuji's "bias-free"
  highlights and the near-zero casts in both scan sets. G separates above it through the
  shoulder (log H −2.4 to −1.3), up to 0.13 D above R and B. So dense shadows carry slightly
  more green density than red or blue: a faint magenta lean in deep shade, not a green one.
- **Less pure dyes than Velvia 100.** Off-diagonal crosstalk:
  - cyan in green 0.238 and magenta in red 0.233;
  - cyan and magenta in blue 0.224 and 0.223.
  Velvia 100's are 0.115, 0.160, 0.058 and 0.040. Each colour drags its neighbours' channels
  along more, so saturated colours come out less loud. That is the data behind "medium
  saturation", and the reason the fit should not add chroma back in.
- **Latitude.** Fuji: "within −1/2 stop to +2 stops, resulting in minimal variations in colour
  balance and gradation". Reviewers report less in practice:
  - Casual Photophile: highlight detail "suffers somewhat at +1 EV" and blows out at +2; shadow
    detail suffers at −1 EV and is gone by −2;
  - Haw: get exposure "within a stop's difference or even less".
  The reversal stage already models exposure. It must not be softened to flatter the film.
- **Reciprocity.** No correction is needed up to 128 s. This is not modelled.

## Colour Families

Hue words follow the OKLCH sectors used by `tools/reversal_reference_metrics.py`.

### Reds: Clear, Not Dense
- Fully red, but clearly less chromatic than Velvia 100. Corpus C50 is 0.037; Velvia's is 0.052.
- Reds stay red; they do not drift orange or crimson.
- Folds in red fabric and car paint keep their tonal steps.

### Oranges And Warm Tones: Calm
- Oranges sit far below Velvia (C50 0.029–0.049 against 0.092). Golden-hour light still reads
  "gold and amber" (EMULSIVE), from the light itself rather than any push from the film.

### Yellows: Clean And Light
- Light (L50 0.70) and clean, at about Velvia's chroma. Not ochre, not lemon-neon.

### Greens: Rich And Natural
- "Lovely, rich greens" (EMULSIVE). Corpus C50 is 0.045, at or above Velvia's 0.036.
- Foliage keeps leaf-to-leaf variation. It is not muted to olive and not pushed to
  yellow-green neon.

### Cyans: Present, Not Absorbed
- Cyan is somewhat more chromatic than in Velvia (C50 0.039 against 0.028). Water and glass
  keep a cyan identity rather than collapsing into blue or green.

### Blues And Skies: Clean Blue, Smooth
- Skies are blue, lighter and less dense than Velvia's, and smooth: Sachs found Provia gave a
  "smoother scan of blue skies".
- In bright sun the film leans a little bluer (EMULSIVE). Skies must not go cyan or purple.

### Violets And Purples: Separate, Restrained
- Lower than Velvia (C50 0.032). Violet flowers stay violet rather than turning blue.

### Earth, Wood And Stone: Natural
- Brown, not sepia or orange. C50 is about 0.035, the same as Velvia.

### Skin: Natural, Never Pink Or Orange
- Corpus skin C50 is 0.060, a touch below Velvia, at L50 0.62.
- Skin stays below the red family's chroma peak and shows no pink-red push.
- Astia is the softer portrait film. Provia's skin is natural but firmer.

### Pastels: Kept As Colour
- Fuji's "delicate pastels": light, low-chroma colours (blossom, pale paint, morning sky) keep
  their hue. They are not bleached to grey, and they are not boosted into candy.

### Whites, Greys And Blacks
- Clear film and speculars render white, and midtone greys neutral.
- Blacks are deep, with at most a barely visible magenta-red lean.
- Sachs saw "a slight yellow cast" in his one test, but neither scan set shows a global cast.
  Midtones measure a −0.003 a (very slightly green) on Openverse, against Velvia's +0.0045
  (magenta). No cast is authored.

## Exposure And Lighting

- **Overexposure.** Overexposure loses saturation and richness (Haw), and reds go "almost
  pink" (EMULSIVE). Driven by the curve, highlight chroma should fall as the slide thins.
- **Underexposure.** Underexposure deepens and dulls quickly. Shadows go black, not grey.
- **Even, diffuse light** gives the best tonality, at lower saturation (Haw). Hard sun gives
  more punch and bluer skies.
- **Tungsten, twilight and long exposures** are not modelled specifically. Daylight balance is
  kept.

## Corpus Evidence

**Openverse** (`provia100f-reference-metrics.json`): 400 web scans measured with no failures,
from a register of 1,054 Creative Commons Flickr photos.
- **Filter.** It removes Fuji digital cameras, whose default film simulation is called
  "Provia". It also removes Provia 400, RDP II, cross-processing and emulations.
- **Commons.** It contributed nothing that passed the filter.
- **Darkroom.** The gallery is 30 user photos, scanned by that lab. The 26 daylight frames are
  aggregated here; four flash or dusk frames are left out.

Values are OKLCH medians (C50 chroma, L50 lightness).

| Family | C50 Openverse | C50 Darkroom | C50 Velvia 100 corpus | L50 Openverse |
| --- | --- | --- | --- | --- |
| red | 0.037 | 0.039 | 0.052 | 0.344 |
| orange | 0.029 | 0.049 | 0.092 | 0.636 |
| yellow | 0.051 | 0.042 | 0.049 | 0.704 |
| green | 0.045 | 0.042 | 0.036 | 0.499 |
| cyan | 0.039 | 0.030 | 0.028 | 0.524 |
| blue | 0.041 | 0.036 | 0.048 | 0.527 |
| purple | 0.032 | 0.028 | 0.037 | 0.360 |
| skin | 0.060 | 0.059 | 0.067 | 0.622 |
| earth | 0.035 | 0.036 | 0.040 | 0.316 |

- **The two Provia sets agree** within about 0.01 C on every family except orange, where the
  Darkroom set is small (n = 9).
- **More neutral content.** The neutral share is 0.26 on Openverse (0.38 Darkroom) against
  Velvia's 0.18.
- **Shadow depth.** The median L of the darkest 5% is 0.130 on Openverse, the same as Velvia.
  The Darkroom set is 0.196; that lab scans its shadows lighter. Renders follow the curve, not
  the lighter scans: blacks are not lifted to match.
- **Limit.** These are web scans, flared and re-balanced, of mixed subjects. The deltas are
  directions to check, not targets.

## Failure Criteria

A render fails the Provia 100F character if any of these holds on the 19-photo review sheet:

1. Clear film, speculars or white objects in sun render tinted, or the mid-zone neutral cast
   exceeds |a| or |b| of 0.01. This includes an authored yellow or blue cast.
2. Blacks are lifted or milky: shadow depth L is above the Openverse median, or blacks lean
   green or cyan.
3. It reads as Velvia: on the same photo, red or orange chroma at or above the Velvia 100
   render's.
4. It reads as "Velvia turned down": greens or cyans clearly below the Velvia 100 render's, or
   foliage muted to olive.
5. Reds go orange or crimson as a family, or a red fold flattens into a single value (car_a,
   car_b, portrait_street, red_food_board).
6. Skin goes pink-red ("boiled prawn") or orange, or skin chroma exceeds the red family's
   (portrait_market, portrait_street).
7. Clear sky turns cyan or purple, or posterises (skyline_b, skyline_c, skyline_d).
8. Pastels collapse to grey or are boosted to candy (flowers_c, flowers_d).
9. Highlights clip harder than the curve allows, or midtone gradation is visibly compressed.

## Implementation State

- Reversal density from 163AR0129B: done (`provia100f-reversal-data.md`).
- References: Openverse register and metrics, and the Darkroom gallery measured locally.
- Colour fit: done in 4 rounds, r3 kept (`provia100f-reversal-review-01.md`). Greens up,
  orange and red-orange held back for natural skin, four marginal flags accepted.

## Source Register

- Fujifilm, *フジクローム PROVIA100F プロフェッショナル [RDP III] Product Information Bulletin*,
  163AR0129B (2017):
  <https://asset.fujifilm.com/www/jp/files/2025-09/4fc51a5c0951d8692af25e0792e464de/datasheet_provia100f_01.pdf>.
- Fujifilm, *PROVIA 100F* product page:
  <https://fujifilm.com/us/en/business/professional-photography/film/provia-100f>.
- Jonathan Sachs, *Velvia vs Provia 100F*, Luminous Landscape (2009):
  <https://luminous-landscape.com/velvia-vs-provia-100f>.
- EMULSIVE, *Fuji Provia 100F (RDP III) in 120 format*:
  <https://emulsive.org/reviews/fuji-provia-100f-rdp-iii-in-120-format>.
- Josh Solomon, *Fujifilm Provia 100F Slide Film Profile*, Casual Photophile (2017):
  <https://casualphotophile.com/2017/08/28/fujifilm-provia-100f-slide-film-profile/>.
- Richard Haw, *Review: Fujifilm Provia 100* (2020):
  <https://richardhaw.com/2020/12/02/review-fujifilm-provia-100/>.
- The Darkroom, *Provia 100F photo gallery*:
  <https://thedarkroom.com/film/provia-100f/photo-gallery/>. Saved by the user and measured
  locally. The images are not committed.
