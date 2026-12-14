# Velvia 50 Colour Character Guide

Status: appearance goals and failure criteria for `velvia_50`, written for the 2026-12
reversal-stage fit. The sources are Fujifilm's RVP 50 bulletin, a measured set of web scans,
and review snippets. This guide is not a measurement of the film and makes no accuracy claim.

## The Intended Character

Fujichrome Velvia 50 (RVP 50, 2007; the original RVP from 1990) is the landscape slide that
defined "Velvia". Its bulletin calls it "nearly identical in performance" to the original
Velvia. A Velvia 50 render should look like a landscape slide on a lightbox:
- dense, deep blacks;
- saturated, deep greens and blues;
- strong colour contrast;
- skin that is not its strength.

Velvia 50 is **not** Velvia 100 at a lower ISO. In the measured scans, the two differ in where
the saturation sits:
- Velvia 50 is stronger in greens, cyans and blues;
- Velvia 100 is stronger in oranges and reds.

## Evidence And Limits

| Source | What it gives | Trust |
| --- | --- | --- |
| Fujifilm RVP 50 bulletin (Japanese, and the English AF3-0221E2) | Curves, spectral dye density | Manufacturer data; scanned raster figures, read by guided tracing |
| `docs/film-look-development/velvia50-reversal-data.md` | Digitised density tables, aim and crosstalk | Derived from the bulletin, with an overlay check |
| `docs/film-look-development/velvia50-reference-metrics.json` | Family chroma, casts, shadow depth, highlight chroma from 400 web scans | Flared and re-balanced scans; deltas are directions only |
| Ken Rockwell, Shutterbug, Photrio (2005–2006), seen as search snippets only | Velvia 50 against 100: warm tones, yellows, contrast, shadows | Not read in full (the sites refuse automated reading); personal impressions; weak |

**What the snippets say:**
- **Rockwell:** Velvia 50's "euphoric reddening of warm tones" makes skin "way too red"; he
  prefers its "warmer yellows" to Velvia 100's "cooler yellows".
- **Shutterbug:** in one comparison, Velvia 100 "looks a tad contrastier", with "a bit more
  open shadows and more color contrast" than the 50.
- **One review:** the two look "almost identical" on a light table "except for yellows".

**Where the corpus disagrees.** It does not show Velvia 50 warmer than Velvia 100: orange C50
is 0.042 against 0.092, red 0.037 against 0.052. The fit follows the corpus and the dyes. Warm
tones are not pushed above the Velvia 100 render's. The reviews' "warmer yellows" are kept as
a guard: yellows must not be cooler than Velvia 100's.

## Film Behaviour From The Data

- **Velvia's dense end.** D-max is G 3.79, B 3.69 and R 3.34, with clear film at 0.15. The
  layers spread over 0.45 D, as in Velvia 100 (3.82/3.69/3.39). The deepest blacks pass more
  red than green, so they lean faintly magenta-red.
- **A hard shoulder, a moderate mid-curve.** All three channels are one curve below D 3.0. Its
  mid-scale slope (D 2.5 to 0.5) is 1.73: Provia's, below Velvia 100's 2.06. This matches the
  report that Velvia 100 is the contrastier of the two. The shoulder is abrupt: density falls
  from 3.3 to 2.9 within about 0.2 log H. Shadows go to black fast rather than holding a long
  toe.
- **Older dyes, more unwanted absorption.** Yellow keeps 0.45–0.55 D in the near UV.
  Magenta has a secondary hump of about 0.2 in the blue. The crosstalk sits between Velvia
  100's and Provia's:
  - red row (C, M, Y) 1.000, 0.204, 0.035;
  - green row 0.215, 1.000, 0.153;
  - blue row 0.103, 0.194, 1.000.

  Coupled dyes darken and deepen saturated greens and blues rather than brightening them. That
  is the deep "Velvia green".
- **Latitude.** It is narrow, as for any Velvia. The reversal stage models exposure and is not
  softened.

## Colour Families (corpus C50; Velvia 100 corpus in brackets)

- **Greens: the signature.** 0.044 (0.036). Deep, saturated foliage that keeps leaf-to-leaf
  separation. Not yellow-green neon, not olive.
- **Blues and skies: deep.** 0.051 (0.048), the highest of the Fuji slides. Deep blue skies
  that do not tip cyan or purple.
- **Cyans: present.** 0.037 (0.028). Water stays cyan-blue rather than grey.
- **Yellows: warm, clean.** 0.048 (0.049). Not cooler than Velvia 100's.
- **Reds and oranges: strong but not Velvia 100's.** Red 0.037 (0.052), orange 0.042 (0.092).
  Red stays red and orange stays orange, without a magenta-red push.
- **Skin: rich, a known weakness.** 0.065 (0.067). Skin may run warm, but stays below the red
  family's chroma peak.
- **Purples and earth.** 0.031 (0.037) and 0.037 (0.040).
- **Highlights.** Chroma at L 0.75 is 0.060 (0.053). Bright colours stay saturated toward white.
- **Neutrals and blacks.**
  - Midtone cast is a 0.000, b +0.0016: none. No cast is authored.
  - Shadow depth is 0.153 (Velvia 100 0.134). Blacks are deep, and are never lifted.

## Failure Criteria

A render fails the Velvia 50 character if any of these holds on the 19-photo review sheet,
compared with the Velvia 100 render of the same photo:

1. Clear film, speculars or white objects in sun render tinted, or the mid-zone neutral cast
   exceeds |a| or |b| of 0.01 and Velvia 100's by more than 0.005.
2. Blacks are lifted or milky (shadow depth above the corpus median, 0.153), or they lean
   green or cyan.
3. It reads as Velvia 100: green, cyan or blue chroma below 0.95× the Velvia 100 render's.
4. It reads as Provia: red or orange chroma below 0.75× the Velvia 100 render's.
5. Warm tones out-push Velvia 100: orange chroma above the Velvia 100 render's.
6. Skin chroma exceeds the red family's C90 (portraits).
7. Foliage goes neon or yellow-green, or skies tip cyan or purple, or posterise.
8. Yellows go cooler or greyer than Velvia 100's (car_e, flowers_c).
9. Highlights clip harder than the curve allows.

## Implementation State

- Reversal density from the RVP 50 bulletin: done (`velvia50-reversal-data.md`).
- References: Openverse register and metrics.
- Colour fit: done, r1 kept after 3 rounds (`velvia50-reversal-review-01.md`). Cool families
  were raised and warm ones lowered. Yellow and orange flags are ruled on there.

## Source Register

- Fujifilm, *フジクローム Velvia 50 プロフェッショナル [RVP 50] Product Information Bulletin*:
  <https://asset.fujifilm.com/www/jp/files/2024-04/7d7888aab11c548b2acd50f0fee9e504/datasheet_velvia50_01.pdf>.
- Fujifilm, *FUJICHROME Velvia 50 Professional [RVP 50]*, AF3-0221E2 (dealer mirror):
  <https://www.macodirect.de/media/pdf/25/a7/d2/FV504P_Datenblatt_e.pdf>.
- Ken Rockwell, *Fuji Velvia 50*: <https://www.kenrockwell.com/fuji/velvia-50.htm>, and
  *Velvia 100*: <https://www.kenrockwell.com/fuji/velvia100.htm> (search snippets only).
- Shutterbug, *Fujifilm's Velvia 100 Professional; Replacing The Venerable 50*:
  <https://shutterbug.com/node/372730> (search snippets only).
- Large Format Photography forum, *Fuji Velvia 50 vs. Velvia 100*:
  <https://www.largeformatphotography.info/forum/archive/index.php/t-16869.html> (search snippets only).
