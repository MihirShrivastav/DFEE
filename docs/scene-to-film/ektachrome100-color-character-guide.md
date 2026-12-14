# Ektachrome E100 Colour Character Guide

Status: appearance goals and failure criteria for `ektachrome_100`, written for the 2026-12
reversal-stage fit. The sources are Kodak Alaris's E-4000 publication, two measured sets of
web scans (Openverse and Lomography), and reviews. This guide is not a measurement of the film
and makes no accuracy claim.

## The Intended Character

Kodak Professional Ektachrome E100 (2018 reintroduction, process E-6) is a modern, neutral
slide film. An E100 render should read as a clean slide on a lightbox:
- neutral greys and clean, white whites;
- deep blue skies;
- natural, unexaggerated skin;
- moderate saturation: richer than a colour negative, well short of Velvia.

Its nearest neighbour is Provia 100F. E100 differs from Provia in *temperature and cleanliness*,
not in punch:
- it is a little cooler, with deeper blues;
- its cyans, yellows and greens sit at or below Provia's;
- its highlights carry less colour.

## Evidence And Limits

| Source | What it gives | Trust |
| --- | --- | --- |
| Kodak Alaris E-4000 (August 2018) | Curves, spectral dye density, rms granularity 8; stated aims | Manufacturer data; vector figures, traced |
| `docs/film-look-development/ektachrome100-reversal-data.md` | Digitised density tables, aim and crosstalk | Derived from E-4000, with an overlay check |
| `docs/film-look-development/ektachrome100-reference-metrics.json` | Family chroma, casts, shadow depth, highlight chroma from 246 Openverse/Commons scans | Many scanners and edits; directions only |
| `docs/film-look-development/ektachrome100-lomography-metrics.json` | The same metrics from 111 Lomography scans by 56 photographers | Not Creative Commons, measured only; the "Recent" stream, not the curated set; directions only |
| Reviews (listed below) | E100 against Provia 100F: balance, contrast, colour emphasis | Personal impressions; partly read in full |

**What Kodak says (E-4000 and its product page).**
- extremely fine grain (rms 8);
- low D-min "for whiter, brighter whites";
- matched colour records for a neutral tone scale;
- natural skin tones;
- moderately enhanced saturation;
- a low-contrast tone scale.

**What the reviews say.**
- **Mark Darragh, 4×5 against Provia 100F (View Camera Australia):** "neutral to cool colour
  balance whereas Provia is warmer"; "cooler across the spectrum but also more neutral"; "quite
  neutral greys". In one scene, E100 emphasised the yellows and Provia the reds. E100 showed
  "a touch more contrast" and "greater shadow density".
- **Casual Photophile (six months):** "a slight emphasis towards blue". Skin is "perfect,
  true-to-life". It is less neutral than Provia, and it "doesn't hesitate to blow highlights
  and crush shadows" when misexposed.
- **mrleica, portraits against Provia:** the author finds Kodak more yellow and Provia's skies
  and skin cooler. This is the only dissenting account; others call E100 the cooler film.
- PetaPixel, Analog.cafe and B&H refused automated reading and are not used.

**Ruling on the conflicts.** The two corpora and most of the reviews agree that E100 is
cooler, with deeper blues, than Provia. That is the target. The 4×5 review's "yellows" is a
single scene, and both corpora show yellows *below* Provia's (C50 0.045/0.038 against
0.051). The fit keeps yellows a little under Provia's and never cooler or greyer than
natural.

## Film Behaviour From The Data

- **A blue-heavy dense end.** D-max is B 3.75, G 3.60, R 3.24, with clear film at
  0.15–0.16. Deep shadows pass a little more red than blue, so blacks are neutral to faintly
  warm, never blue.
- **Low D-min.** Clear film projects white. Highlights end clean, without a tint.
- **Crosstalk.** It sits between Provia's and Velvia's:
  - red row (C, M, Y) 1, 0.243, 0.008;
  - green row 0.176, 1, 0.076;
  - blue row 0.104, 0.163, 1.
- **Grain.** rms 8, the finest of the profiled slides.

## Colour Families (corpus C50 Openverse / Lomography; Provia corpus in brackets)

- **Blues and skies: the signature.** 0.050 / 0.044 (0.041). Deep, clean blue skies that do
  not tip cyan or purple.
- **Cyans and water: blue rather than teal.** 0.031 / 0.030 (0.039).
- **Greens: natural.** 0.041 / 0.042 (0.045). True green, a touch quieter than Provia's and
  less teal.
- **Yellows: clean, not pushed.** 0.045 / 0.038 (0.051).
- **Reds.** 0.045 / 0.040 (0.037). Clean and at least Provia's, not orange-shifted.
- **Skin: natural.** 0.062 / 0.057 (0.060). Within about 8% of Provia's, never warmer
  than it.
- **Highlights: clean.** Chroma at L 0.75 is 0.050 / 0.038 (0.061), at L 0.85 0.032 / 0.026
  (0.041).
- **Neutrals and blacks.**
  - Mid casts are zero in both corpora; no cast is authored.
  - Shadow depth is 0.143 / 0.175 (0.130). Blacks are never lifted.

## Failure Criteria

A render fails the E100 character if any of these holds on the 19-photo review sheet,
compared with the Provia 100F render of the same photo (families covering at least 1% of
both frames):

1. A mid-zone neutral cast beyond |a| or |b| of 0.01 and Provia's by 0.005, or neutrals
   warmer than Provia's (b more than 0.004 above).
2. Lifted shadows: shadow depth above both corpus medians and Provia's render by 0.005.
3. Blues below Provia's.
4. Cyans above 1.05× Provia's (water turning teal).
5. Yellows outside 0.85–1.02× Provia's, or greens above 1.05×.
6. Portrait skin outside 0.92–1.08× Provia's.
7. Highlight chroma at L 0.75 above 1.02× Provia's.
8. Reds below 0.95× Provia's.

## Implementation State

- Reversal density from E-4000: done (`ektachrome100-reversal-data.md`).
- References: Openverse and Lomography registers and metrics.
- Colour fit: done, r4 kept after 4 rounds (`ektachrome100-reversal-review-01.md`).

## Source Register

- Kodak Alaris, *KODAK PROFESSIONAL EKTACHROME Film E100*, E-4000, August 2018:
  <https://cdn.shopify.com/s/files/1/0339/5113/files/e4000_ektachrome_100.pdf>.
- Kodak, *KODAK EKTACHROME E100 Color Reversal Film* (product page):
  <https://www.kodak.com/en/still-film/product/professional/ektachrome-e100-film/>.
- Mark Darragh, *Review of Kodak Ektachrome E100 4×5 sheet film*, View Camera Australia, 2020:
  <https://viewcameraaustralia.org/2020/07/30/review-of-kodak-ektachrome-e100-4x5-sheet-film-by-mark-darragh/>.
- Casual Photophile, *Six Months with Kodak's New Ektachrome*, 2019:
  <https://casualphotophile.com/2019/03/27/kodak-professional-ektachrome-e100/>.
- mrleica, *New Kodak Ektachrome vs Fuji Provia 100F, Ektar, Velvia – Portraits*:
  <https://mrleica.com/kodak-ektachrome-vs-fuji-provia/>.
- Lomography, *Kodak Ektachrome E100* photos:
  <https://www.lomography.com/films/871911977-kodak-ektachrome-e100/photos>.
