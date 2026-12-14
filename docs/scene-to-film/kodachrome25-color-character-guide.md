# Kodachrome 25 Colour Character Guide

Status: appearance goals and failure criteria for `kodachrome_25`, written for the 2026-12
reversal-stage fit. The sources are Kodak's E-55 publication, a measured set of web scans, and
review snippets. This guide is not a measurement of the film and makes no accuracy claim.

## The Intended Character

Kodachrome 25 (KM, PKM; 1974 to 2002, process K-14) is the slowest and finest-grained
Kodachrome. It shares Kodachrome 64's dyes and process, so a Kodachrome 25 render should read
as Kodachrome first:
- dense, deep reds;
- deep blue skies;
- clean neutrals;
- graded blacks that are never milky.

Kodachrome 25 is **not** a different palette. It is the same family with finer grain and,
in the measured scans, slightly richer reds, blues and greens. The difference from Kodachrome
64 is small and should stay small.

**Mood reference.** The user supplied a 1950s mounted slide of race cars and spectators. It
is probably early Kodachrome or Ektachrome, not K25, which dates from 1974. It is used only as
a qualitative reference for the warmth, density and deep reds and blues the user likes. No
number is taken from it.

## Evidence And Limits

| Source | What it gives | Trust |
| --- | --- | --- |
| Kodak E-55 (2009), page 3 | Curves, spectral dye density, rms granularity 9 | Manufacturer data; vector figures, traced |
| `docs/film-look-development/kodachrome25-reversal-data.md` | Digitised density tables, aim and crosstalk | Derived from E-55, with an overlay check |
| `docs/film-look-development/kodachrome25-reference-metrics.json` | Family chroma, casts, shadow depth, highlight chroma from 76 web scans | Small set; at most 20 frames per photographer; aged slides, varied scanners; directions only |
| 35mmc, Fuji X Weekly, a photo.net thread (search snippets only) | Kodachrome 25 against 64: contrast and saturation | Personal impressions; conflicting; weak |

**What the snippets say.**
- **Most accounts:** Kodachrome 64 is the punchier film, with a little more contrast and
  saturation. Kodachrome 25 is described as true to life, Kodak-warm and, for a slide film,
  lower in contrast.
- **One forum user** says the opposite on saturation: K25 slightly more saturated and
  slightly lower in contrast than K64, with a small gap.
- **No source** compares the reds of the two films directly.

**What the data says.**
- **Contrast.** Kodak's own curves do not show K25 as the softer film. The mid-scale slope
  (D 2.5 to 0.5) is R 1.87, G 1.80, B 1.68, against K64's 1.79, 1.75 and 1.64. Contrast is
  therefore left to the datasheet curves and is not authored either way.
- **Saturation (corpus, K64 corpus in brackets).**
  - red C90 0.092 (0.078), with reds darker: L50 0.41 (0.53);
  - blue C50 0.051 (0.044);
  - green C50 0.037 (0.035);
  - cyan C50 0.032 (0.027).

The fit follows the corpus direction, but only modestly, because the sources disagree and
the corpus is small. Kodachrome 25 may be a little richer than Kodachrome 64 in reds, blues
and greens. It must never be thinner, and never neon.

## Film Behaviour From The Data

- **Same dyes as Kodachrome 64.** The crosstalk is within 0.004 of K64's:
  - red row (C, M, Y) 1.000, 0.208, 0.001;
  - green row 0.051, 1.000, 0.066;
  - blue row 0.119, 0.275, 1.000.

  The low yellow-into-red and cyan-into-green absorption keeps reds and greens clean.
- **A red-heavy dense end.** D-max is R 3.74, G 3.41, B 3.31, with clear film at about 0.20.
  Deep shadows pass the least red, so they lean faintly cool, as K64's do.
- **Speed.** The curves sit 0.41 log H to the right of K64's, which is exactly the ISO
  difference. Auto scan normalises exposure, so speed alone does not change the render.
- **Grain.** rms granularity is 9, against K64's 10. The profile's grain is finer to match.

## Colour Families (corpus C50; K64 corpus in brackets)

- **Reds: the signature.** 0.042 (0.038), C90 0.092 (0.078). Dense, deep reds: paint,
  cloth and petals. At least K64's chroma, never lighter, never magenta or orange-shifted.
- **Blues and skies: deep.** 0.051 (0.044). Deep blue skies that do not tip cyan or purple.
- **Greens: present, not the point.** 0.037 (0.035). Natural foliage, a little richer than
  K64's, never neon.
- **Yellows: clean.** 0.044 (0.041). Not cooler or greyer than K64's.
- **Oranges.** 0.049 (0.026) on a small sample (22 frames). Not pushed beyond the red push.
- **Skin: warm, Kodak.** 0.060 (0.053). Warm but below the red family's chroma peak.
- **Highlights.** Chroma at L 0.75 is 0.040 (0.036). Bright colours hold toward white.
- **Neutrals and blacks.**
  - Midtone cast is a +0.0009, b 0.000: none. No cast is authored.
  - Shadow depth is 0.148 (K64 0.158). Blacks are never lifted.

## Failure Criteria

A render fails the Kodachrome 25 character if any of these holds on the 19-photo review
sheet, compared with the Kodachrome 64 render of the same photo:

1. Clear film, speculars or white objects render tinted, or the mid-zone neutral cast exceeds
   |a| or |b| of 0.01 and K64's by more than 0.005.
2. Blacks are lifted or milky: shadow depth above both the corpus median (0.148) and K64's
   render by more than 0.005.
3. It reads thinner than Kodachrome 64: red, green, blue or yellow chroma below 0.95× the K64
   render's.
4. It reads as a push, not Kodachrome: any family's chroma above 1.25× the K64 render's.
5. Reds go lighter than K64's (red L50 more than 0.02 above).
6. Skin chroma exceeds the red family's C90 (portraits).
7. Skies tip cyan or purple, foliage goes neon, or saturated areas posterise.

Criteria 4 and 5 are read against the share of the frame. A family covering 1–2% of a frame
moves with the hue-sector boundary, and a flag there is ruled on, not fixed by tuning.

## Implementation State

- Reversal density from E-55: done (`kodachrome25-reversal-data.md`).
- References: Commons and Openverse register and metrics.
- Colour fit: done, r2 kept after 2 rounds (`kodachrome25-reversal-review-01.md`).

## Source Register

- Kodak, *KODACHROME 25, 64, and 200 Professional Film*, E-55, June 2009:
  <https://125px.com/docs/film/kodak/e55-2009_06.pdf>.
- Simon Foale, *5 Frames of Kodachrome 25 and 64 – an unromantic retrospective*, 35mmc,
  2023: <https://www.35mmc.com/01/09/2023/5-frames-of-kodachrome-25-and-64-an-unromantic-retrospective-by-simon-foale/>
  (search snippets only).
- Fuji X Weekly, *Kodachrome Compared*: <https://fujixweekly.com/2019/08/03/kodachrome-compared/>,
  and *History & Poetry of Kodachrome*: <https://fujixweekly.com/2021/10/12/history-poetry-of-kodachrome/>
  (search snippets only; the site's subject is digital simulation, so only its film history
  is used).
- photo.net discussion: <https://www.photo.net/discuss/posts/4008810/> (search snippets only).
