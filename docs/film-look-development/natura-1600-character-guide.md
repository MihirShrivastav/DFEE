# Fujicolor Natura 1600: Character Guide And V2 Profile

Date: 2026-12-11. Status: **V2, approved after photographic review on 2026-12-11.** This
guide applies the common [technical axes](stock-character-axes-v1.md) to Fujicolor
Natura 1600. The descriptors are evidence-led directions, and the profile values are
authored, not measurements of film.

## 1. Identity And Readout

Natura 1600 was Fujifilm's ISO 1600 colour negative for available-light snapshots. It
was sold mainly in Japan (often paired with the Natura Classica camera) and discontinued
in 2017. Superia 1600 and Press 1600 are the same emulsion family: their datasheets
give the same structure, granularity, resolution and curves.

- **Readout:** a scan of the C-41 negative at box speed.
- **Push processing:** not modelled.
- **New stock:** there was no earlier profile. The YAML was seeded from Pro 400H, the
  nearest Fuji V2 stock, and then rebuilt from the evidence below.

## 2. Evidence

Evidence tags: **M** manufacturer, **R** external report, **O** observed gallery
statistics, **F** FilmLab measurement, **H** authored hypothesis.

### Manufacturer (M)

From the [Natura 1600 bulletin 013AR313B (JP)](https://asset.fujifilm.com/www/jp/files/2024-04/96b634a89ec6a5abda6b70437f4d75a4/datasheet_natura1600_01.pdf)
and the [Superia 1600 bulletin AF3-145E](https://125px.com/docs/film/fuji/superia_1600_datasheet.pdf):

- **Structure:** a fourth, cyan-sensitive colour layer, for natural rendition under
  fluorescent light.
- **Colour claims:** vivid reds, blues and yellows; faithful violets and greens;
  neutral grey balance.
- **Granularity:** diffuse RMS 7 (Pro 400H is RMS 4 on the same scale).
- **Resolution:** 50 lines/mm at 1.6:1 contrast, 125 lines/mm at 1000:1.
- **Characteristic curves (digitised, Status M):**
  - straight-line gradients 0.71 / 0.74 / 0.79 (red / green / blue), steeper than the
    ISO 400 stocks;
  - normal exposure (red density about 0.75) at log H −2.04;
  - the toe starts about 1.5 stops under normal, the shortest of any stock profiled;
  - the records stay straight past +7.5 stops, with no shoulder plotted.

The fourth layer is a cyan-sensitive layer peaking near 500 nm. Its development
inhibitor (DIR) acts on the red record, which suppresses the green spike of discharge
lighting. See Fujifilm's [IS&T PICS 1999 paper](https://www.imaging.org/common/uploaded%20files/pdfs/Papers/1999/PICS-0-42/1024.pdf)
and patent US20040063047A1. Reala was the first stock with it.

### Reviews (R)

Six reviews were read:

- **[Casual Photophile](https://casualphotophile.com/2017/08/21/fujifilm-superia-1600-natura-1600-everything-you-need-to-know-about-this-super-fast-color-film/):**
  - "great natural skin tones and moderate saturation when exposed properly";
  - "an unmistakable green cast ... which shows prominently in shadow detail";
  - "very unforgiving film when underexposed";
  - remarkably sharp, smoother than Superia 400.
- **Richard Haw ([part 1](https://richardhaw.com/2017/05/24/review-fujifilm-natura-1600/),
  [part 2](https://richardhaw.com/2017/06/01/review-fujifilm-natura-1600-continued/)):**
  - skin "natural and not magenta like most films tend to";
  - underexposure gives "muddy" results;
  - the white balance "was formulated to look natural" under neon and mercury lighting.
- **[Photo Thinking](https://photothinking.com/2020-01-14-fujifilm-natura-1600):**
  - saturation "consistent with a slower speed film";
  - "a slight green cast ... in the darker parts";
  - blacks are "true black, but they do have some colour grain in them";
  - grain "quite significant, especially in the dark areas";
  - underexposed frames "lose the shadow detail very quickly".
- **[Neil Kashishian](https://neil-kashishian.squarespace.com/blog/2017/5/17/week-29-fuji-natura-1600-tackles-low-light-in-london):**
  colours "quite muted", plenty of grain, "death by grain" when underexposed.
- **[Fuji X Weekly](https://fujixweekly.com/2024/02/29/fujicolor-natura-1600-fujifilm-x-t5-x):**
  a camera recipe modelled on Natura scans; a commenter calls the look "a very pleasant,
  delicate pastel".

No review reports halation.

### Gallery statistics against the anchors (O)

The sample is 420 Lomography photos from the Natura 1600 pages. Pushed, expired,
simulated and mixed-stock entries were excluded. The table uses the daylight-like subset
(median L ≥ 0.40, p95 L ≥ 0.78), filtered the same way for every stock, so that Natura's
night use does not bias the comparison. The method is otherwise the same as for the other
V2 stocks: OKLab per photo, colour families by hue window, medians across photos.

| | Natura 1600 | Superia (all) | Portra 800 | Portra 400 |
|---|---|---|---|---|
| Photos | 266 | 306 | 120 | 88 |
| Mean chroma | **0.037** | 0.041 | 0.052 | 0.034 |
| p5 / p95 L | **0.200** / 0.921 | 0.222 / 0.924 | 0.209 / 0.915 | 0.211 / 0.923 |
| Neutral a/b, shadow | **−0.007** / +0.005 | −0.002 / +0.006 | −0.003 / +0.008 | −0.005 / +0.005 |
| Neutral a/b, mid | −0.003 / +0.008 | −0.001 / +0.004 | −0.006 / +0.008 | −0.004 / +0.007 |
| Neutral a/b, highlight | +0.001 / +0.004 | −0.001 / 0.000 | −0.004 / +0.004 | −0.001 / +0.005 |
| Red hue / C / L | 29.0° / 0.067 / **0.518** | 27.6° / 0.066 / 0.497 | 30.8° / 0.084 / 0.413 | 30.3° / 0.058 / 0.473 |
| Orange hue / C / L | 62.4° / 0.053 / 0.603 | 61.4° / 0.054 / 0.588 | 62.2° / 0.061 / 0.579 | 63.1° / 0.050 / 0.587 |
| Yellow hue / C | 97.3° / 0.049 | 100.2° / 0.051 | 97.5° / 0.055 | 98.1° / 0.044 |
| Green hue / C | **145.4°** / 0.044 | 139.8° / 0.047 | 140.7° / 0.045 | 141.2° / 0.040 |
| Cyan hue / C | **204.0°** / 0.041 | 210.9° / 0.042 | 208.6° / 0.043 | 210.3° / 0.040 |
| Blue hue / C | 250.7° / 0.048 | 254.5° / 0.049 | 248.5° / 0.063 | 252.6° / 0.047 |
| Magenta hue / C | **335.7°** / 0.045 | 331.2° / 0.044 | 331.1° / 0.047 | 330.4° / 0.044 |

**Fourth layer in the galleries.** Share of all gallery frames whose neutrals are
clearly green (a < −0.02):

| Natura 1600 | Superia | Portra 800 | Portra 400 | Ultramax 400 | Pro 400H | CineStill 800T |
|---|---|---|---|---|---|---|
| 8.5% | 5.5% | 3.4% | 5.0% | 4.9% | 12% | 15% |

Scanned Natura is not less green than the other stocks, and the night subset shows no
difference either. Labs and scanners correct the cast, so gallery statistics cannot show
the layer's effect. Its behaviour under green light is therefore modelled from the
manufacturer data (M), not fitted to the galleries.

## 3. Descriptors

### Tone

- Steeper than the ISO 400 stocks (M: gradients 0.71–0.79), with true blacks
  (O: p5 L 0.20, the deepest of the anchors; R: "true black").
- A short toe: shadow detail goes quickly when underexposed (M, R).
- A long straight line with highlights that hold (M).

### Neutrals and crossover

- Green shadows (O: the greenest shadow neutral of the anchors; R: three reviewers).
- Neutral highlights (O; M: "neutral grey balance").
- Faintly warm midtones (O).

### Colour families

| Family | Direction | Evidence |
|---|---|---|
| Red | Lighter; slightly crimson; saturation like Superia's | O |
| Orange, skin | Lighter; natural skin, never magenta | O, R |
| Yellow | About level with Portra; slightly orange-leaning | O |
| Green | Teal-leaning: +4.5° against the Portras | O |
| Cyan | Green-leaning: −5.5° against the Portras | O |
| Blue | Calm, close to Portra 400's | O |
| Magenta | Toward red: +5° against the Portras | O |
| Overall | Moderate saturation: below Superia's, above Portra 400's | O, R |

### Exposure behaviour

- Underexposure is unforgiving: muddy, grainy shadows (R, M).
- Overexposure holds (M), though one reviewer disliked overexposed skies.

### Light character

- Under fluorescent and mercury light the film stays much closer to neutral than other
  stocks (M, R). This is the fourth layer.

### Grain, sharpness and halation

- **Grain:** coarse colour grain, most visible in the shadows (M: RMS 7; R).
- **Sharpness:** good for the speed (R).
- **Halation:** none reported; a conventional antihalation layer (M).

## 4. Feature-Axes Targets

| Axis | Target | Evidence |
|---|---|---|
| `T.mid` | Steeper than Portra 800 | M |
| `T.toe50` | True black; toe starts ~1.5 stops under grey | M, O, R |
| `T.shoulder50` | Straight past +7 stops | M |
| `X.a / X.b` | Green shadows; neutral highlights | O, R |
| `C.ratio` | Below Superia's, above Portra 400's | O |
| `H` | Green +4.5°, cyan −5.5°, magenta +5° against the Portras | O |
| `L.delta` | Red and orange lighter | O |
| Light | Keeps ~30% of a green light's cast | M, H |
| Grain | RMS 7: coarser than Portra 800's, finer than 800T's | M |
| Halation | Faint, point lights only | M, R |

## 5. Profile

Seeded from Pro 400H, then rebuilt:

| Setting | Value | Reason |
|---|---|---|
| `adaptation.base_iso` | 1600 | Box speed |
| `adaptation.green_light_rejection` | 0.70 | Fourth layer: keeps 30% of a green light's cast |
| `negative` toe / shoulder | toe_start −1.5, span 1.7; shoulder_start 7.0, span 3.0 | Digitised datasheet curves |
| `characteristic_curve` | gamma 1.20, toe hardness 0.74, latitude 9.0 | Steeper than the ISO 400 stocks; true black |
| `crossover` | shadow a/b −0.06 / −0.06, highlight 0 / 0 | Green shadows, neutral highlights |
| `color_response` | midtone bias 0 / 0.10 / 0.45, highlight 0 / 0.05 / 0.30, shadow 0 | Faintly warm mids |
| `hue_saturation_response.saturation_boost` | 1.20 | Moderate saturation |
| `grain` | correlated, size 0.55, strength 0.28, granularity 0.144, shadow response 0.95, PGI 50 | RMS 7 = 1.75× Pro 400H's |
| `halation` | specular only, strength 0.26, threshold 0.80 | Conventional antihalation layer |
| `authored_character` | see below | Gallery hue directions |

**Authored character.** Palette edits (hue H, chroma S, depth D):

| Family | Palette | Crossover-family offset (all zones) |
|---|---|---|
| Red | H −30°, S +10%, D +0.3 | H −6° |
| Orange | H +4°, D +0.3 | H +6° |
| Yellow | H −6°, S −10% | |
| Green | H +30°, S −20% | H +20° |
| Cyan | H −30°, S +25% | H −20° |
| Blue | H +20°, S −16% | |
| Magenta | H +30°, S −10% | |

These values look large because the engine's family edits move real photos far less
than they move the probe. Each family edit is blended across 12 overlapping hue
sectors, and blended again per pixel, so neighbouring families pulling in opposite
directions (green against cyan, red against magenta) largely cancel. Low-chroma pixels
are also gated out. With the full ±30° palette alone, the real-photo green moved only
about 3°. The crossover-family offsets stack on the palette, within the engine's ±30°
bound per hue sector. The orange offset counters red's spill into skin.

## 6. Measured Result

### Review renders (F)

The 19 daylight RAWs at desktop settings (filmic_v5, analysis v2, Auto scan), measured
with the same family statistics as the gallery. The target for each family is the
anchor render plus the gallery difference (Natura − anchor), averaged over Portra 800
and Portra 400.

| Family | Natura render | Target | Off by |
|---|---|---|---|
| Red | 26.2° | 23.7° | +2.5° |
| Orange | 59.7° | 59.6° | +0.1° |
| Yellow | 96.8° | 98.8° | −2.0° |
| Green | 148.6° | 147.4° | +1.2° |
| Cyan | 206.7° | 203.4° | **+3.3°** |
| Blue | 255.5° | 256.9° | −1.4° |
| Magenta | 336.0° | 343.7° | **−7.7°** |

- **Mean chroma:** 0.045, against 0.048 for Portra 800 and 0.046 for Portra 400 on the
  same renders.
- **Neutrals:** shadow a/b −0.006 / −0.003 (green), highlight 0.000 / +0.007 (neutral).
- **Skin:** the braids portrait's face hue is 39.2°, between Portra 800's (37.3°) and
  Portra 400's (39.9°).
- **Cyan** is held short by the ±30° sector bound.
- **Magenta is short by design.** In the windowed gallery metric, "magenta up, red down"
  means reds rendered crimson enough to cross 0° into the magenta window. Pushing reds
  that far turned skin pink, and reviewers praise Natura's non-magenta skin. A direct
  magenta offset lowers the metric instead, because it pushes magenta pixels across 0°
  into the red window.

### Probe (F)

filmic_v5, effects off. Chroma ratio and hue change at EV 0, saturated patches:

| | Natura 1600 | Superia 400 | Portra 800 | Portra 400 |
|---|---|---|---|---|
| Red | 0.96 (+1°) | 1.05 (+3°) | 1.06 (+4°) | 0.96 (+4°) |
| Orange | 0.96 (+3°) | 0.98 (+6°) | 1.03 (+3°) | 0.95 (+2°) |
| Yellow | 0.99 (+8°) | 1.02 (+2°) | 1.04 (0°) | 0.97 (−1°) |
| Green | 1.09 (**+9°**) | 1.19 (+1°) | 1.09 (−4°) | 0.99 (−4°) |
| Cyan | 1.15 (**−15°**) | 1.16 (+2°) | 1.04 (−2°) | 1.07 (−2°) |
| Blue | 1.12 (−8°) | 1.17 (+1°) | 1.06 (−3°) | 1.11 (−5°) |
| Magenta | 0.94 (**+15°**) | 1.11 (+1°) | 1.04 (+4°) | 0.96 (+2°) |
| Neutral L at −4 EV | **0.211** | 0.215 | 0.215 | 0.238 |
| Neutral a/b at −4 EV | **−0.010** / −0.009 | −0.024 / −0.013 | 0.000 / −0.023 | −0.009 / −0.017 |
| Neutral a/b at +1 EV | **−0.001 / +0.003** | +0.007 / +0.017 | +0.007 / +0.017 | +0.003 / +0.010 |

The probe shows the stored rotations on fully saturated patches. Yellow's +8° is spill
from the green edit; on real photos yellow lands at −2°, so it was left.

### Green light (F)

Four RAWs with strongly green recorded light (DNG tint +31 to +45), rendered with the
film seeing the shooting light (Light character 100). Mean OKLab a over the frame:

| Photo | Portra 800 | Superia 400 | Natura 1600 |
|---|---|---|---|
| Sandwich, indoor | −0.004 | −0.013 | −0.007 |
| Truck, parking garage | −0.013 | −0.025 | −0.009 |

The other two frames are outdoor daylight with an odd camera white balance, and show no
consistent pattern. The sheet is
`test-outputs/natura-review-20261211/light/natura_1600_green_light.jpg`.

**Visual check:** 19 standard RAWs plus 5 night and indoor frames, at desktop settings,
against Superia 400, Portra 800 and CineStill 800T. The sheets are in
`test-outputs/natura-review-20261211/sheets/`, named `natura_1600_<subject>.jpg`.

## 7. Engine Changes Made For This Stock

- **`adaptation.green_light_rejection`** (0–1, validated): the share of a green light's
  cast the stock suppresses. It applies in the solver's light-character cast and in the
  app's Scene light: Keep (`shooting_light_white_balance`). Magenta light is unaffected.
- **Tint direction fixed.** DNG tint is the white-balance setting for the light, and
  raising Tint adds magenta (Adobe Camera Raw), so a green light records a positive
  tint. The engine had turned it into a magenta film cast; it now gives a green one.
- **Tint scale corrected.** The tint axis was 7× weaker than the warm/cool axis per unit
  of chromaticity. A tint unit is 1/3000 of a CIE 1960 uv offset, and the Planckian
  locus runs ~0.00035 uv per mired near daylight, so `kLightA` is now 0.0028 OKLab per
  10 tint units (was 0.0004). Fluorescent (+21) is about Tint −7.

These change Scene light: Keep for every stock under green or magenta light. Neutralize,
the default, is unchanged.

## 8. Distinctions

- **Against Superia 400:**
  - steeper, with deeper blacks;
  - coarser grain;
  - quieter colour;
  - teal greens and green-leaning cyans, where Superia's greens lean yellow;
  - stays near neutral under green light.
- **Against Portra 800:**
  - greener shadows and neutral highlights, where Portra is cool-shadow, warm-highlight;
  - less saturated, with calmer blues;
  - lighter reds;
  - coarser grain and a shorter toe.
- **Against CineStill 800T:**
  - daylight balance;
  - no halation;
  - finer grain.

## 9. Tests

`test_core.cpp` pins the directions:

- teal-leaning greens, green-leaning cyans, magentas toward red, calm blues;
- a skin sector within 2° of Portra 800's;
- green shadows; highlights more neutral than Portra 400's;
- correlated grain, coarser than Portra 800's and Superia 400's;
- a short toe and a long straight line;
- a declared green-light rejection, with out-of-range values rejected;
- the light-character tint direction, scale and fourth-layer rejection, including Scene
  light: Keep.

## 10. Not Established

- **The fourth layer's strength is authored.** Fuji says the layer "minimises" the green
  of fluorescent light but gives no number; 0.70 is a judgement. Gallery scans cannot
  show the effect, because labs correct the cast.
- **The light model is chromaticity-only.** The engine sees the camera's recorded white
  point, not the light's spectrum. Real fluorescent and mercury light have spectral
  spikes that ordinary film reads as greener than their chromaticity suggests, so the
  difference between stocks is probably understated.
- **The galleries mix labs, scanners and photographers,** and Natura's are dominated by
  Japanese labs.
- **Push processing and Superia 1600 / Press 1600** are not modelled separately; the
  datasheets show the same emulsion.
