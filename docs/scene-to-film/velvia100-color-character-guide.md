# Velvia 100 Colour Character Guide

Status: appearance goals and failure criteria for `velvia_100`, written for the 2026-12
reversal-stage fit. The data sources are Fujifilm's bulletin, a published review and forum
reports, and a measured web-scan corpus. This guide is not a measurement of the film and makes no
accuracy claim.

## The Intended Character

Fujichrome Velvia 100 (RVP100, 2005) is a landscape slide.
- It is dense and steep, and very saturated.
- Fuji's stated aim was the saturation of Velvia 50 at ISO 100, with cleaner hues.
- A Velvia 100 render should look like a well-exposed slide on a lightbox:
  - deep, clean blacks;
  - colour carried into the shadows rather than greyed out;
  - strong, separated hues that stay crisp rather than glowing.

The profile is faithful, faults included. The film's documented habits are reproduced, not
corrected:
- fair skin pushes pink-red;
- open shade and cloudy light go cool;
- twilight goes magenta;
- the deepest blacks lean slightly magenta-red.

These faults are milder than Velvia 50's. Velvia 100 does not turn every warm colour redder.

## Evidence And Limits

| Source | What it gives | Trust |
| --- | --- | --- |
| Fujifilm AF3-202E (2005) bulletin, pages 1–8 | Curves, spectral dye density, colour claims, filter and exposure advice | Manufacturer data: figures read exactly, claims are marketing-framed |
| `docs/film-look-development/velvia100-reversal-data.md` | Digitised density tables, aim and crosstalk | Derived from the bulletin's vector paths |
| EMULSIVE review of RVP100 (2015, updated 2020) | Skin, exposure practice, tungsten, cross-processing | One experienced reviewer |
| Ken Rockwell, Velvia 100 page (search excerpt; the page refuses automated fetch) | Yellows, warm colours, skin vs Velvia 50 | One reviewer; excerpt only |
| Shutterbug, *Velvia 100 Professional; Replacing The Venerable 50* (search excerpt) | Cast vs Velvia 50 | One magazine test; excerpt only |
| Forum threads (photo.net, Photrio, largeformatphotography.info, Flickr group) | Twilight magenta, shadow magenta, greens | Anecdotal and conflicting; used only where they agree with the data |
| `docs/film-look-development/velvia100-reference-metrics.json` | Family chroma and lightness, shadow depth, casts, measured on web scans | See Corpus Evidence; scans are flared and re-balanced, so deltas are directions only |

Where the reviewers disagree, this guide sides with the bulletin's data. On skin, for example,
EMULSIVE reports pink-red and Rockwell reports "people look fine". The guide takes a mild pink-red
lean, which is what the red layer's lower D-max and the warm-dye couplers suggest. It does not
take Velvia 50's orange.

## Film Behaviour From The Data

- **Steep, dense curve.**
  - The dense ends are G 3.82, B 3.69 and R 3.38, with clear film at 0.12–0.13.
  - Through the midtones the three layers fall together, within about 0.03 near log H −1.0, so
    midtone greys stay neutral by construction. They separate below about log H −1.4.
  - All three plateau near −2.5. Red's plateau is the lowest (3.38 against 3.82 and 3.69), so the
    deepest blacks pass a little more red than green: a faint magenta-red black. That matches forum reports of magenta
    shadows. This is the only cast the data supports in neutral tones.
- **Pure dyes.** Off-diagonal crosstalk is low: magenta in blue 0.040, cyan in blue 0.058, and
  yellow in green 0.044. Saturated colours stay clean, which fits Fuji's claim of a "drastic
  reduction in auxiliary absorptive components (which cause muddiness)". Cyan in green is the
  largest secondary term, at 0.115. It darkens greens slightly rather than dulling them.
- **Latitude.** Fuji gives a push/pull range of −1/2 to +1 stop. EMULSIVE rates the film at ISO
  100–125 and notes that slight underexposure gives "a more saturated look". Exposure is part of
  the character, and the reversal stage already models it.
- **Reciprocity.** No correction is needed from 1/4000 s to 1 minute. This is not modelled.

## Colour Families

The metric names (C50, L50) are those in `tools/reversal_reference_metrics.py`.

### Reds: Dense And Saturated, Crimson To Scarlet
- Reds are the film's strongest family. They are dense, with lightness held low, and very
  saturated.
- Cloth, paint and petals keep their texture and their fold shading. A red never flattens into a
  single flat value.
- Reds lean neither orange nor magenta as a family.
- Sources: the bulletin ("world's highest level of colour saturation"); the data, where the red
  layer is the lowest D-max but the cleanest cyan dye.

### Oranges And Warm Tones: Rich, Not Pushed Redder
- Oranges stay orange. Velvia 50's habit of reddening every warm colour is not reproduced.
  Rockwell: Velvia 100 "doesn't turn warm colors redder as Velvia does".
- Critics noted Velvia 100 "lost the old Velvia's ability to capture warm tones" (EMULSIVE). Warm
  light is rendered fully, not exaggerated.

### Yellows: Clean And Slightly Cool
- Yellows are lemon-to-gold, never ochre or brown.
- Rockwell: Velvia 100 keeps "the cooler (more accurate) yellows" of 100F.

### Greens: Saturated And Deep, Leaning Blue Rather Than Olive
- Foliage is rich, with living variation between leaf greens.
- Greens are never neon yellow-green and never olive. Olive is the 100F complaint.
- One review describes a "slight bluish cast" in Velvia 100 greens against Velvia 50, and a
  photo.net comparison found its greens "slightly lighter" than Velvia 50's. Fuji credits the
  colour-extension layer with greenery "beyond that normally perceived by the human eye".

### Cyans: Distinct, Not Absorbed Into Blue Or Green
- Water and glass keep a cyan identity that is separate from sky blue.

### Blues And Skies: Deep Blue, Not Cyan, Not Purple
- Clear sky goes deep and saturated toward the zenith. It must not turn cyan, must not tip into
  purple, and must not posterise into a flat block.
- Shutterbug found Velvia 100 has "a bit more blue cast" than Velvia 50. Fuji recommends an 81A
  warming filter for "cloudy weather landscapes or portraits in open shade". So cool light is
  rendered cool, faithfully.

### Violets, Purples And Magentas: Kept Separate
- Violet flowers stay violet, distinct from both blue and magenta. Magentas and pinks keep their
  different strengths.

### Earth, Wood And Stone: Body Without Sepia
- Browns have material density without a sepia or orange wash.

### Skin: Mildly Pink-Red, Never Orange
- Fair skin leans pink-red: "White skin tones will shift a little pink or red" (EMULSIVE).
- Darker skin wants slight overexposure (EMULSIVE). At normal exposure it goes dense rather than
  muddy.
- Skin must not go orange (Velvia 50) or sunburn-magenta, and its chroma stays below that of
  saturated reds.

### Whites, Greys And Blacks
- Clear film, speculars and white objects in daylight render neutral white, because the aim is
  set on clear film.
- Mid-grey in sun stays neutral.
- The deepest blacks may lean faintly magenta-red (the data) but never green or cyan, and they
  are never lifted. There is no milky or fogged black.

## Exposure And Lighting

- **Daylight:** the reference rendering.
- **Cloudy or open shade:** cool, and the 81A is Fuji's own remedy.
- **Twilight:** forum reports agree on "a strong magenta color cast" before sunrise and after
  sunset. Fuji recommends 82A/82C for "morning and evening twilight". The profile does not add a
  scene-dependent cast. It relies on the white balance context and the reversal stage, and
  records twilight as a known limit.
- **Tungsten:** needs more correction than Velvia 50 (EMULSIVE). This is not modelled.
- **Underexposure:** denser and more saturated. **Overexposure:** clears quickly. This is the
  slide behaviour of the reversal stage.

## Corpus Evidence

`velvia100-reference-metrics.json`: 400 measured web scans (no failures), drawn from the 691-item
register: 19 from Commons and 672 Creative Commons Flickr photos via Openverse. Digital film
emulations (DxO, presets, RawTherapee) are excluded. The sample
is subject-balanced, with landscapes capped at 40%. Values are OKLCH medians. The Kodachrome 64
corpus is shown beside it as a second slide film measured the same way.

| Family | C50 all | C50 Commons | C50 Openverse | C50 K64 corpus | L50 all |
| --- | --- | --- | --- | --- | --- |
| red | 0.052 | 0.044 | 0.053 | 0.038 | 0.386 |
| orange | 0.092 | 0.120 | 0.091 | 0.026 | 0.659 |
| yellow | 0.049 | 0.055 | 0.048 | 0.041 | 0.760 |
| green | 0.036 | 0.060 | 0.035 | 0.035 | 0.531 |
| blue | 0.048 | 0.052 | 0.048 | 0.044 | 0.517 |
| purple | 0.037 | 0.031 | 0.037 | 0.030 | 0.402 |
| skin | 0.067 | 0.055 | 0.067 | 0.053 | 0.626 |
| earth | 0.040 | 0.042 | 0.040 | 0.033 | 0.308 |

- **Darker shadows, more colour.** Shadow depth (median L of the darkest 5%) is 0.134, against
  0.158 for K64, and the neutral share is 0.181 against 0.305. The Velvia scans are denser and
  carry colour in more of the frame. Both are consistent with the curve data.
- **Neutral casts are ~0 in every zone** (|a|, |b| < 0.005). The corpus does not show a global
  cast, so none is authored.
- **Commons and Openverse mostly agree.** The largest gaps are greens, where Commons is higher but
  rests on few frames, and cyan lightness. Openverse dominates the totals.
- **Limit:** these are web scans, mostly flared and re-balanced, of mixed subjects. The deltas are
  directions to check, not targets. Renders are expected to be denser than the corpus (darker
  shadows, higher red and green chroma). That gap is not closed with a shadow lift.

## Failure Criteria

A render fails the Velvia 100 character if any of these holds on the 19-photo review sheet:

1. Clear film, speculars or white objects in sun render tinted, or the mid-zone neutral cast
   exceeds |a| or |b| of 0.01.
2. Blacks are lifted or milky. Shadow depth L is above the corpus median, or blacks lean green
   or cyan.
3. Reds go orange as a family, or a red fold flattens into a single value (car_a, car_b,
   portrait_street, red_food_board).
4. Yellows go ochre, brown or orange (car_e, flowers_c).
5. Greens go olive or neon yellow-green, or foliage loses its leaf-to-leaf variation (flowers_a,
   flowers_b, car_d).
6. Clear sky turns cyan or purple, or posterises (skyline_b, skyline_c, skyline_d).
7. Fair skin goes orange or magenta, or skin chroma exceeds the red family's (portrait_market,
   portrait_street).
8. Violets merge into blue or magenta (flowers_d).
9. The profile reads as "Provia with more saturation": hue separation between neighbouring
   families collapses as chroma rises.

## Implementation State

- The reversal density comes from AF3-202E (Task 1 of
  `docs/superpowers/plans/2026-12-13-velvia100-profile.md`).
- Colour fit (2026-12-13): one authored round (r1) against the corpus. Red and green chroma gain
  were trimmed and yellow-green muting raised. All nine failure criteria pass on the review sheet.
  See `docs/film-look-development/velvia100-reversal-review-01.md`.
- Later: Velvia 50 on the same route; twilight and tungsten behaviour; reciprocity.

## Source Register

- Fujifilm, *FUJICHROME Velvia 100 Professional [RVP100] Product Information Bulletin*, AF3-202E
  (2005): <https://archive.org/download/manualsonline-id-8a2be063-a576-9414-fd21-a085127eed70/8a2be063-a576-9414-fd21-a085127eed70.pdf>.
  Features (p1); filters for high and low colour temperature (p2); reciprocity (p2); Technologies
  incorporated (p7); figures (p8).
- EMULSIVE, *Film stock review: Fujifilm FUJICHROME Velvia 100 (RVP 100)*:
  <https://emulsive.org/reviews/film-review-fuji-velvia-100-rvp>. Skin, exposure practice,
  tungsten and comparisons.
- Ken Rockwell, *Fuji Velvia 100*: <https://www.kenrockwell.com/fuji/velvia100.htm>. Cooler
  yellows; warm colours not pushed redder (search excerpt).
- Shutterbug, *Fujifilm's Velvia 100 Professional; Replacing The Venerable 50*:
  <https://www.shutterbug.com/content/fujifilm%E2%80%99s-velvia-100-professional-replacing-venerable-50-page-2>.
  Slightly more blue than Velvia 50 (search excerpt).
- photo.net, *Velvia 100 vs Velvia 50 Comparison*:
  <https://www.photo.net/discuss/threads/velvia-100-vs-velvia-50-comparison-help-needed.198754/>.
  Greens slightly lighter.
- largeformatphotography.info, *Velvia 100 vs Velvia 50*:
  <https://www.largeformatphotography.info/forum/printthread.php?t=130425&pp=10>. Magenta in
  shadows (disputed).
- Photrio, *Fuji Velvia 100*: <https://www.photrio.com/forum/threads/fuji-velvia-100.90317>.
  Twilight magenta.
- Wikipedia, *Velvia*: <https://en.wikipedia.org/wiki/Velvia>. Release history and reciprocity.
