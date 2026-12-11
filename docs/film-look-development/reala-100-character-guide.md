# Fujicolor Superia Reala 100: Character Guide And V2 Profile

Date: 2026-12-11. Status: **V2, approved after photographic review on 2026-12-11.** This
guide applies the common [technical axes](stock-character-axes-v1.md) to Fujicolor
Superia Reala 100. The descriptors are evidence-led directions, and the profile values are
authored, not measurements of film.

## 1. Identity And Readout

Reala (1989) was Fujifilm's ISO 100 colour negative built for accurate colour. It was the
first film with the fourth, cyan-sensitive colour layer. It was later sold as Superia
Reala and discontinued in 2017.

- **Readout:** a scan of the C-41 negative at box speed.
- **New stock:** there was no earlier profile. The YAML was seeded from Pro 400H, the
  nearest Fuji V2 stock, and then rebuilt from the evidence below.

## 2. Evidence

Evidence tags: **M** manufacturer, **R** external report, **O** observed gallery
statistics, **F** FilmLab measurement, **H** authored hypothesis.

### Manufacturer (M)

From the [Superia Reala bulletin AF3-967E](https://juneleung.github.io/filmdoc/fuji/superia_reala_datasheet.pdf):

- **Structure:** a fourth colour layer for natural rendition under fluorescent light;
  "soft gradations"; "greater underexposure latitude".
- **Granularity:** diffuse RMS 4, the same figure as Pro 400H.
- **Resolution:** 63 lines/mm at 1.6:1 contrast, 125 lines/mm at 1000:1.
- **Characteristic curves (digitised, Status M):**
  - straight-line gradient about 0.70 in all three records (parallel records);
  - 18% grey at red density 1.02–1.20, at log H about −0.95;
  - the toe slope is 77% of the straight line 3.5 stops under grey, 34% at 5.1 stops
    and 20% at 6.8 stops;
  - the records are straight to the end of the plot, 4.5 stops over grey.
- **Filters for fluorescent and mercury light,** against Kodak's
  [Portra 800 bulletin E-4040](https://www.freestylephoto.com/static/pdf/product_pdf/kodak/e4040_Kodak_Portra_800.pdf):

  | Lamp | Reala | Portra 800 |
  |---|---|---|
  | Cool White | none | 30M |
  | White | 20C | 20C+30M |
  | Daylight fluorescent | 10M+10Y | 40R |
  | Warm White | 40C+30M | 40B |
  | Mercury with phosphor | 10C | 20R+20M |
  | Clear mercury | 30M+30Y | 80R |

  Reala needs 25–100% less green (magenta-filter) correction, about 77% less on average
  and nearly none for the common lamps.

### Reviews (R)

- **[50mmf2](https://50mmf2.com/writings/fujifilm-superia-reala-100-film-review):**
  - neutral, "boringly accurate" colour;
  - accurate skin;
  - highlights hard to blow;
  - shadow detail kept.
- **[Quirky Guy With A Camera](https://quirkyguywithacamera.blogspot.com/2017/05/fun-with-film-fujicolor-reala-100.html):**
  - vivid, slide-like colour;
  - greens and purples praised;
  - earth tones lean yellow in flat light;
  - shadows keep detail.
- **[Emulsive, Tim Dobbs](https://emulsive.org/articles/fuji-reala-100-ei-100-120-6x4-5-mamiya-645-1000s-by-tim-dobbs):**
  "lovely warm" greens, wide latitude, extremely fine grain.
- **Forums.** These were read from search results only; the threads themselves refused
  automated reads.
  - [Photrio, "The bold experiment"](https://www.photrio.com/forum/threads/the-bold-experiment.133205/):
    +1 stop mutes reds and skin; shadows drop in harsh light.
  - [photo.net](https://www.photo.net/discuss/posts/4008810/): printable 4–5 stops over.
  - [Photrio, "Much happier with Reala"](https://www.photrio.com/forum/threads/much-happier-with-reala.94343/):
    a blue tint, against Ektar's red.

No review reports halation.

### Gallery statistics against the anchors (O)

The sample is 898 Lomography photos from the Reala pages. Pushed, expired, simulated and
mixed-stock entries were excluded. The table uses the daylight-like subset (median
L ≥ 0.40, p95 L ≥ 0.78), filtered the same way for every stock. The method is the same as
for the other V2 stocks: OKLab per photo, colour families by hue window, medians across
photos. Each family cell gives hue / chroma.

| | Reala 100 | Portra 160 | Portra 400 (35 mm) | Pro 400H |
|---|---|---|---|---|
| Photos | 642 | 124 | 200 | 462 |
| Mean chroma | 0.037 | 0.034 | 0.037 | 0.036 |
| p5 / p95 L | 0.223 / 0.921 | 0.209 / 0.928 | 0.221 / 0.902 | 0.235 / 0.912 |
| Neutral a/b, shadow | −0.002 / **+0.003** | +0.001 / +0.006 | −0.004 / +0.008 | −0.006 / +0.003 |
| Neutral a/b, mid | −0.002 / **+0.002** | −0.006 / +0.005 | −0.003 / +0.007 | −0.005 / +0.002 |
| Neutral a/b, highlight | 0.000 / 0.000 | −0.005 / −0.002 | −0.001 / +0.001 | −0.001 / −0.001 |
| Red | **25.4°** / 0.059 | 28.4° / 0.053 | 29.7° / 0.060 | 26.5° / 0.062 |
| Orange | 62.2° / 0.051 | 62.3° / 0.053 | 62.7° / 0.052 | 61.6° / 0.050 |
| Yellow | **102.4°** / 0.052 | 98.0° / 0.049 | 99.2° / 0.050 | 101.5° / 0.049 |
| Green | 140.7° / **0.050** | 144.1° / 0.044 | 139.5° / 0.045 | 144.7° / 0.049 |
| Cyan | 208.1° / 0.041 | 210.9° / 0.042 | 210.9° / 0.042 | 204.8° / 0.041 |
| Blue | **258.0°** / 0.049 | 245.4° / 0.045 | 246.2° / 0.049 | 252.8° / 0.048 |
| Magenta | 330.0° / 0.047 | 339.1° / 0.044 | 331.6° / 0.042 | 331.7° / 0.047 |

The darkest gallery frames keep more colour than Pro 400H's (mean chroma 0.036 against
0.028), which supports "greater underexposure latitude".

## 3. Descriptors

### Tone

- Soft, parallel gradations (M: gradient about 0.70 in every record).
- A long toe: detail holds about 3 stops under grey and fades beyond (M, R).
- A long straight line: hard to blow highlights (M, R).

### Neutrals and crossover

- Neutrals less yellow than the Portras' (O; R: "blue tint").
- Faintly green shadows, much less than Pro 400H's (O).
- Neutral highlights (O).

### Colour families

| Family | Direction | Evidence |
|---|---|---|
| Red | Crimson-leaning, deeper | O |
| Orange, skin | Accurate; a touch cooler than Portra | O, R |
| Yellow | Greener than the Portras | O, R |
| Green | Richer than the Portras | O, R |
| Cyan | Close to the Portras | O |
| Blue | Violet-leaning: about +12° against the Portras | O |
| Magenta | Rich, toward violet | O, R |
| Overall | Moderate saturation, level with Portra 400 | O |

### Exposure behaviour

- Underexposure: shadows hold for about 3 stops, then lift, cool and lose colour, with
  coarser grain (M, R).
- Overexposure: printable 4–5 stops over; reds and skin mute slightly (R).

### Light character

- Under fluorescent and mercury light the film stays closer to neutral than any other
  stock profiled (M: the filter table).

### Grain, sharpness and halation

- **Grain:** extremely fine (M: RMS 4; R).
- **Sharpness:** high (M: 125 lines/mm).
- **Halation:** none reported; a conventional antihalation layer (M).

## 4. Feature-Axes Targets

| Axis | Target | Evidence |
|---|---|---|
| `T.mid` | Soft, parallel records | M |
| `T.toe50` | Toe starts ~3 stops under grey | M |
| `T.shoulder50` | Straight to at least +4.5 stops | M, R |
| `X.a / X.b` | Faintly green shadows; neutrals less yellow than Portra | O |
| `C.ratio` | Level with Portra 400 | O |
| `H` | Red −4°, yellow +3°, blue +12° against the Portras | O |
| Light | Keeps ~20% of a green light's cast | M |
| Grain | RMS 4, finer-looking than Pro 400H | M, R |
| Halation | Faint, point lights only | M, R |

## 5. Profile

Seeded from Pro 400H, then rebuilt:

| Setting | Value | Reason |
|---|---|---|
| `adaptation.base_iso` | 100 | Box speed |
| `adaptation.green_light_rejection` | 0.80 | Filter table: keeps 20% of a green light's cast |
| `negative` toe / shoulder | toe_start −2.9, span 2.2; shoulder_start 5.0, span 2.5 | Digitised datasheet curves; 4–5 stops over reported |
| `characteristic_curve` | gamma 1.15, latitude 10, toe hardness 0.66, parallel records | Gradient 0.70; "soft gradations" |
| `crossover` | shadow a/b −0.03 / −0.10, highlight 0 / 0, exposure sensitivity 0.30 | Faintly green shadows, neutral highlights |
| `color_response` | shadow bias 0 / −0.1 / −0.2, mid 0 / 0.05 / 0.15, highlight 0 / 0.08 / 0.20 | Neutrals less yellow than Portra |
| `hue_saturation_response` | saturation_boost 1.14, highlight_desaturation 0.34 | Moderate saturation |
| `grain` | correlated, size 0.28, strength 0.20, granularity 0.082, PGI 30, underexposure coarsening 0.14 | RMS 4 = Pro 400H's, smaller grain |
| `halation` | specular only, strength 0.24, threshold 0.82 | Conventional antihalation layer |
| `authored_character` | see below | Gallery hue directions |

**Authored character.** Palette edits (hue H, chroma S, depth D):

| Family | Palette | Crossover-family offset |
|---|---|---|
| Red | H −25°, D +0.4 | highlights S −20% |
| Orange | H −4°, S −8% | highlights S −15% |
| Yellow | H +12°, S +10% | |
| Green | S +12%, D +0.3 | |
| Cyan | H −8° | |
| Blue | H +30° | H +10° (all zones) |
| Magenta | H −28°, S +15% | |

Neutral crossover: shadows a −0.004, b −0.012; midtones b −0.004.

The red and orange highlight offsets carry the reported muting of overexposed reds and
skin. As with Natura, family edits move real photos much less than they move the probe,
so the values were tuned on the review renders, within the engine's ±30° bound per hue
sector.

## 6. Measured Result

### Review renders (F)

The 19 daylight RAWs at desktop settings (filmic_v5, analysis v2, Auto scan), measured
with the same family statistics as the gallery. The target for each family is the
anchor render plus the gallery difference (Reala − anchor), averaged over Portra 400 and
Portra 160.

| Family | Reala render | Target | Off by |
|---|---|---|---|
| Red | 21.1° | 22.5° | −1.4° |
| Orange | 59.3° | 60.0° | −0.7° |
| Yellow | 100.4° | 103.3° | −2.9° |
| Green | 144.9° | 141.8° | +3.1° |
| Cyan | 204.8° | 207.6° | −2.8° |
| Blue | 264.0° | 264.7° | −0.7° |
| Magenta | 337.8° | 335.2° | +2.6° |

- **Mean chroma:** 0.0475, on its target of about 0.047.
- **Neutrals:** shadow a/b 0.000 / −0.008, midtone +0.001 / −0.001, highlight
  0.000 / +0.006. The anchors' highlights are warmer (b about +0.010).
- **Skin** renders a little pinker and cooler than Portra's.

### Exposure bracket (F)

Two RAWs (braids portrait, dahlias), −3 to +3 EV of film exposure with Auto scan, against
Portra 400:

| Portrait | −3 | −2 | −1 | 0 | +1 | +3 |
|---|---|---|---|---|---|---|
| Reala chroma | 0.054 | 0.060 | 0.065 | 0.073 | 0.076 | 0.078 |
| Portra 400 chroma | 0.061 | 0.065 | 0.069 | 0.077 | 0.079 | 0.081 |
| Reala p5 L | 0.171 | 0.155 | 0.114 | 0.102 | 0.100 | 0.096 |
| Reala neutral b | −0.007 | −0.007 | −0.002 | +0.003 | +0.007 | +0.008 |

- **Underexposure:** blacks lift, colour drops and shadows cool. Grain is visibly
  coarser at −3 than at 0 (crop check). Reala loses colour slightly faster than
  Portra 400 because its toe starts nearer grey (−2.9 stops against −4.0).
- **Overexposure:** +1 to +3 render almost identically. Auto scan recentres the
  negative, and the line is straight to +5 stops. The highlight p95 falls slightly at +1
  (0.797 → 0.766).

The sheet is `test-outputs/reala-bracket-20261211/reala_100_exposure_bracket.jpg`.

### Green light (F)

Four RAWs with strongly green recorded light, rendered with the film seeing the shooting
light (Light character 100). Mean OKLab a over the frame:

| Photo | Camera WB | Portra 800 | Superia 400 | Reala 100 |
|---|---|---|---|---|
| Sandwich, indoor | +0.002 | −0.004 | −0.013 | −0.003 |
| Truck, parking garage | −0.002 | −0.013 | −0.025 | −0.006 |

The sheet is `test-outputs/reala-review-20261211/reala_100_green_light.jpg`.

**Visual check:** the 19 standard RAWs at desktop settings, against Pro 400H, Portra 160
and Portra 400. The sheets are in `test-outputs/reala-review-20261211/sheets/`, named
`reala_100_<subject>.jpg`.

## 7. Engine Changes

None. Reala uses `adaptation.green_light_rejection`, which was added for
[Natura 1600](natura-1600-character-guide.md).

## 8. Distinctions

- **Against Pro 400H:**
  - neutral, less mint-green shadows;
  - richer greens and violet blues;
  - deeper reds;
  - smaller grain;
  - stays near neutral under green light.
- **Against Portra 160 and 400:**
  - neutrals and highlights less warm;
  - crimson reds and greener yellows;
  - violet-leaning blues;
  - a shorter toe.
- **Against Natura 1600:**
  - finer grain;
  - a longer toe;
  - neutral shadows instead of green ones;
  - more green-light rejection (0.80 against 0.70).

## 9. Tests

`test_core.cpp` pins the directions:

- crimson-leaning reds, rich greens, violet-leaning blues;
- reds that mute in the highlights;
- highlights more neutral than Portra 400's;
- correlated grain no coarser than Pro 400H's, with a smaller grain size;
- a toe about 3 stops under grey and a straight line to at least +5 stops;
- more green-light rejection than Natura 1600.

## 10. Not Established

- **The overexposure muting is barely visible at desktop settings.** Auto scan recentres
  overexposed frames, so the authored highlight mute on reds and skin acts on bright
  tones only. It is not a separate +1 EV effect.
- **The fourth layer's strength is derived from filter tables,** not from a spectral
  model. The engine's light model is chromaticity-only (see Natura's guide).
- **The forum reports were read only through search results.** The threads refused
  automated reads.
- **The galleries mix labs, scanners and photographers.**
