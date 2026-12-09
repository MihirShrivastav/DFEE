# Fuji Eterna 250D: Character Guide And V2 Profile

Date: 2026-12-09. Status: **V2, approved after photographic review on 2026-12-09.** This
guide applies the common [technical axes](stock-character-axes-v1.md) to
Fujifilm ETERNA 250D (35 mm 8563 / 16 mm 8663). The descriptors are evidence-led
directions, and the profile values are authored, not measurements of film.

## 1. Identity And Readout

ETERNA 250D is Fujifilm's daylight-balanced, medium-speed motion picture
camera negative. It belongs to the ETERNA family (250T, 500T, Vivid), which
shares one palette and gradation so that the stocks intercut. It is not ETERNA
Vivid. Fujifilm ended motion picture film production in 2013, so every roll
shot today is expired.

- **Readout:** a scan of the fresh ECN-2 negative, as the stock was designed to
  be used. The effects of expired film (fog, heavier grain, colour shifts) are
  not baked in; see section 10.
- **Print look:** a cinema print belongs on the Print tab, as for the Vision3
  stocks.

## 2. Evidence

Evidence tags: **M** manufacturer, **R** external report, **O** observed gallery
statistics, **F** FilmLab measurement, **H** authored hypothesis.

- **M:** the [Fujifilm Motion Picture Film Manual](https://www.theodoropoulos.info/attachments/076_fujifilm_motion_picture_film_manual.pdf),
  pages 30–33.
  - **Features:** "Enhanced latitude", "Enhanced gradation balance",
    "Improved intercuttability", "Exceptional grain", "Superb sharpness".
  - **Balance:**
    - EI 250 in daylight.
    - EI 64 under 3200 K with a Kodak 80A filter.
    - EI 250 under HMI, daylight fluorescent and three-band fluorescent light
      with no filter.
  - **Characteristic curves** (5400 K, 1/50 s, SC-41 UV filter, Status M; read
    from the chart):
    - The curves are flat below about −4.5 camera stops, with the toe running
      from about −4 to −2. They are straight from about −2 to the edge of the
      plot at +5.5, with **no shoulder** in the plotted range.
    - Approximate slopes are 0.45 for red, 0.50 for green and 0.55 for blue:
      **the red record is the flattest**.
    - D-min is about 0.24 for red, 0.57 for green and 0.70 for blue.
  - **No rms granularity** is published for 250D.
- **M:** the [ETERNA 250 (tungsten, 8553) product sheet](https://cinematography.net/Files-2/ETERNA250_product_info.pdf).
  - It applies to the family, because 250D shares its palette.
  - **Colour:** "subtle palette with restrained saturation"; "attractive smooth,
    natural skin tones"; "Warm colors and smooth, consistent gradation produce
    extremely natural facial tones".
  - **Grain:** "Super Nano-structured Σ Grain" reduces grain volume to "about 1/3"
    of earlier films of the same speed.
- **M (design intent, not film data):**
  [Fujifilm's ETERNA film simulation](https://www.fujifilm-x.com/en-gb/products/film-simulation/eterna/)
  describes a cinema look with "relatively flat tonal gradation and muted
  colors".
- **R:**
  - A 2024 test of a roll that expired in 2013, shot at EI 200, reports:
    - "overall lack of contrast"; shadows thin under overcast light;
    - "popping greens"; colours "like Portra";
    - grain "quite prominent";
    - a commenter notes "a green cast which might be processing, scanning, or
      expired".
  - Commenters say Fuji negatives were grainier than Kodak's.
  - A retailer notes the carbon rem-jet backing, and expired-stock base fog.
  - Sources: [35mmc](https://35mmc.com/12/10/2024/fuji-eterna-250d-my-first-step-into-cine-film-stock),
    [re-voir](https://re-voir.com/en/products/35mm-fuji-eterna-250-pellicule-couleur-negative).
- **O:** Flickr photos tagged `eterna250d`.
  - Lomography has no Eterna gallery.
  - 286 photos were found. Each photographer was capped at 12 frames, leaving
    155 frames from 39 photographers.
  - Frames were measured from the browser's own thumbnails, so the compression
    differs slightly from the Lomography anchors.
  - The set mixes fresh (2011–2014) and expired rolls.

### Gallery statistics against the anchors

| Stock | Mean C | p5 L | p95 L | Red hue / C / L | Orange C / L | Yellow C / L | Green hue / C / L | Cyan hue / C / L | Blue C / L | Magenta C | Neutral a/b shadow · highlight |
|---|---|---|---|---|---|---|---|---|---|---|---|
| **Eterna 250D** | **0.033** | **0.24** | **0.89** | **25.7° / 0.057 / 0.43** | **0.051 / 0.49** | **0.050 / 0.59** | **145.5° / 0.051 / 0.64** | **203° / 0.041 / 0.68** | **0.050 / 0.57** | **0.046** | **+0.001/+0.010 · −0.005/+0.004** |
| Vision3 250D | 0.033 | 0.20 | 0.92 | 29.3° / 0.053 / 0.38 | 0.051 / 0.54 | 0.050 / 0.66 | 139.4° / 0.041 / 0.52 | 210° / 0.039 / 0.66 | 0.046 / 0.54 | 0.038 | +0.008/+0.004 · −0.004/+0.006 |
| Vision3 500T | 0.037 | 0.20 | 0.89 | 27.3° / 0.056 / 0.42 | 0.052 / 0.58 | 0.051 / 0.67 | 145.0° / 0.047 / 0.54 | 204° / 0.044 / 0.56 | 0.044 / 0.40 | 0.041 | +0.001/−0.002 · −0.005/+0.006 |
| Portra 160 | 0.034 | 0.20 | 0.92 | 27.8° / 0.054 / 0.43 | 0.052 / 0.51 | 0.048 / 0.55 | 143.6° / 0.044 / 0.50 | 210° / 0.043 / 0.66 | 0.046 / 0.62 | — | −0.000/+0.006 · −0.004/−0.000 |

The contact sheet is soft, airy and pastel. It shows:

- a frequent pale mint-teal tint;
- fresh greens;
- pale cyan skies;
- crimson-to-pink reds;
- lifted, low-contrast shadows;
- some strongly green frames, which are likely from expired rolls.

## 3. Descriptors

### Tone

| Aspect | Descriptor | Evidence |
|---|---|---|
| Overall contrast | The flattest of the V2 colour negatives: soft and low-contrast, with no punch | M (curve, design intent), R, O (p5–p95 L range 0.65, the narrowest measured) |
| Toe | Starts high: the straight line begins only about 2 stops under grey, so deep shadows compress earlier than on Vision3 (about 4 stops) and lose separation | M |
| Black | Galleries look lifted (p5 L 0.24). The profile keeps a **true black** and expresses the flat look through low contrast and the early toe, not a fog lift; scan choices and expired-stock fog explain much of the lift | O, H |
| Midtones | Smooth, gentle gradation ("smooth, consistent gradation") | M |
| Shoulder | Long; straight past +5.5 stops, so highlights roll off softly | M |

### Neutrals and crossover

| Aspect | Descriptor | Evidence |
|---|---|---|
| Shadows | Faintly warm-yellow, not cool | M (flatter red record), O (b +0.010) |
| Highlights | Faintly mint, cyan-green | M, O (a −0.005), R ("green cast") |
| Size | Subtle: a tint, never a grade | O |

### Colour families

| Family | Descriptor | Evidence |
|---|---|---|
| Red | Restrained chroma, leaning crimson-pink (3–4° more magenta than Vision3), slightly lighter | O, M ("restrained saturation") |
| Orange and skin | Natural, gently warm skin with no orange push; oranges a little deeper | M ("natural facial tones"), O |
| Yellow | Deeper, less luminous yellows | O (L 0.59 against 0.66) |
| Green | The defining colour: fresh, light and teal-leaning, the richest greens of the stocks measured | O (C 0.051, L 0.64, 145.5°), R ("popping greens") |
| Cyan | Leans green (mint-aqua), slightly quieter | O (203° against 210°) |
| Blue | Pale, airy skies with moderate chroma; slightly lighter | O |
| Magenta | Livelier than the Kodak cine stocks | O (C 0.046 against 0.038) |

### Exposure behaviour

| Aspect | Descriptor | Evidence |
|---|---|---|
| Over | Wide highlight latitude with no shoulder in the data; colour holds as it brightens, warm colours included | M, H |
| Under | Shadows thin and flatten early (high toe); "muddier" when pulled up | M, R |

### Grain, sharpness and halation

| Aspect | Descriptor | Evidence |
|---|---|---|
| Grain | Fine when fresh, by Fujifilm's claim; reported as heavier than Kodak's cine stocks in still use (often expired). Set just coarser than Vision3 250D | M, R |
| Sharpness | "Superb sharpness" (DIR coupler); no MTF published for 250D | M |
| Halation | Near zero: rem-jet backing | R |
| Illumination | Daylight-balanced (5500 K default); unfiltered tungsten reads warm, through Scene light | M |

## 4. Feature-Axes Targets

| Axis | Eterna 250D target |
|---|---|
| `T.mid`, `T.slope` | The lowest of the V2 negatives (gamma below Vision3 250D's) |
| `T.toe50`, `T.black` | High toe (negative stage `toe_start` about −2); −4 EV grey no lighter than Vision3 250D's |
| `T.shoulder50` | Long, soft |
| `X.a/X.b` | Shadows b slightly positive; highlights a slightly negative; both below 0.01 |
| `C.ratio` (EV 0) | Warm colours near Vision3 250D's; greens and magentas above; cyan near 1 |
| `H` | Red −3 to −4°; green +3 to +6°; cyan −2 to −6° relative to Vision3 250D |
| `L.delta` | Yellows and oranges deeper |
| `C.cross` | Warm colours, cyan and blue keep colour into the highlights; dark warm colours calm |
| Grain | Correlated model; granularity between Vision3 250D's and 500T's |
| Halation | Near zero |

## 5. Baseline Measurement (profile before V2)

**Conditions:** filmic_v5 with analysis v2; adaptive off; grain, halation and
bloom off. Input chroma is 0.08.

| | Eterna before | Vision3 250D | Portra 160 |
|---|---|---|---|
| Neutral L at −4 EV (none 0.222) | **0.262** | 0.244 | 0.239 |
| Neutral a/b at −4 EV | −0.005 / **−0.021** | −0.005 / −0.009 | −0.007 / −0.014 |
| Red / orange / yellow at EV 0 | **0.62 / 0.62 / 0.69** | 0.79 / 0.80 / 0.88 | 0.91 / 0.88 / 0.91 |
| Green / cyan / blue / magenta at EV 0 | 0.89 / 0.97 / 0.94 / 0.84 | 0.92 / 0.92 / 0.93 / 0.85 | 0.97 / 0.93 / 0.90 / 0.88 |

The old profile had three problems:

- **Muted the wrong colours:** warm colours were far below the gallery's level,
  while the gallery's distinctive greens and magentas were ordinary.
- **Cool shadows:** a cool-blue shadow cast, the reverse of the evidence.
- **Lifted black:** the most lifted −4 EV black of the three.

## 6. Profile Changes

| Setting | Before | After | Reason |
|---|---|---|---|
| `crossover` shadow a/b | −0.02 / −0.14 | 0.0 / 0.0 | Cool cast removed; the warm shadow comes from `shadow_bias_lab` (a +0.03 b cast turned reds orange on real photos) |
| `crossover` highlight a/b | +0.03 / +0.04 | −0.03 / 0.0 | Mint highlights |
| `color_response.shadow_bias_lab` | 0 / −0.2 / −0.4 | 0 / 0 / +0.2 | Same reason |
| `characteristic_curve.channel_gamma_mult` | [1, 1, 1] | [0.97, 1, 1] | Red slope about 0.45 against 0.50/0.55 |
| `characteristic_curve.gamma` | 1.02 | 1.05 | True black; still the flattest V2 negative |
| `characteristic_curve.toe_hardness` | 0.46 | 0.80 | True black |
| `negative.*` | latitude-derived | toe_start −2.0, toe_span 2.5, shoulder_start 6.0, shoulder_span 3.0 | 8563 curve |
| `hue_saturation_response` | saturation 1.07, red/orange compression 0.45, yellow/green muting 0.30 | 1.10, 0.30, 0.14 | Warm colours and greens were over-muted |
| `authored_character` | none | see below | Gallery directions |
| `grain` | strength 0.18, model unset | `correlated`, strength 0.15, size 0.30, granularity 0.055 | Just coarser than Vision3 250D |
| `halation` | strength 0.03, old fields | 0.02, scene-referred, threshold 0.85 | Rem-jet |

Stored authored character (damping applied):

| Family | Stored edit |
|---|---|
| Red | H −9°, S +5%, D +0.026 |
| Orange | S +3%, D −0.026 |
| Yellow | D −0.065 |
| Green | H +6°, S +10%, D +0.065 |
| Cyan | H −6°, S −6% |
| Blue | D +0.026 |
| Magenta | H −4.5°, S +12% |
| Highlight zone | red S +15%, orange S +10%, cyan S +10%, blue S +10% |
| Shadow zone | red, orange, yellow S −25% |

## 7. Measured Result

The conditions are as in the baseline.

| Neutral | Before | After | Vision3 250D |
|---|---|---|---|
| L at −4 EV | 0.262 | **0.243** | 0.244 |
| a/b at −4 EV | −0.005 / −0.021 | **0.000 / +0.004** | −0.005 / −0.009 |
| a/b at +1 EV | +0.001 / +0.008 | **−0.003 / +0.001** | +0.003 / +0.010 |
| a/b at +2 EV | +0.004 / +0.007 | **−0.007 / +0.004** | +0.001 / +0.008 |

Colour response, as chroma ratio (hue change):

| Family | −2 EV before | −2 EV after | EV 0 before | EV 0 after | +1 EV before | +1 EV after | EV 0 Vision3 250D |
|---|---|---|---|---|---|---|---|
| Red | 0.78 | 0.95 | 0.62 (+4°) | 0.78 (0°) | 0.60 | 0.67 | 0.79 (+2°) |
| Orange | 0.69 | 1.01 | 0.62 | 0.80 | 0.62 | 0.69 | 0.80 |
| Yellow | 0.76 | 1.06 | 0.69 | 0.90 | 0.65 | 0.77 | 0.88 |
| Green | 1.07 | 1.12 | 0.89 (−1°) | 1.05 (+1°) | 0.74 | 0.85 | 0.92 (−2°) |
| Cyan | 1.32 | 1.14 | 0.97 (−1°) | 1.01 (−4°) | 0.67 | 0.77 | 0.92 (−2°) |
| Blue | 1.38 | 1.12 | 0.94 | 0.99 | 0.64 | 0.74 | 0.93 |
| Magenta | 1.19 | 1.11 | 0.84 | 0.93 | 0.70 | 0.78 | 0.85 |

What changed:

- Greys now carry Eterna's own faint warm-shadow, mint-highlight split, and the
  black is true.
- Warm colours match Vision3 250D's level, as in the gallery.
- Greens and magentas are livelier, and cyans lean green.
- Colours hold better as they brighten.

**Visual check:** six RAWs at desktop settings (filmic_v5, Auto scan), against
the old profile, Vision3 250D and Portra 160. Sheets are in
`test-outputs/eterna-review-20261209/sheets/`.

- Eterna V2 is the softest and airiest of the three, with a pale mint-cyan sky,
  fresh greens and calm brick reds.

**Second visual check, broader set** (the first six frames were not
representative): 19 RAWs from `E:/new_raws`, covering four portraits, a red food
board, four flower frames, four skylines and six cars. Sheets are in
`test-outputs/eterna-review2-20261209/sheets/`, named
`fuji_eterna_250d_<subject>.jpg`.

- **Reds leaned the wrong way.** On saturated reds (car paint, the food board,
  a red shirt), the first V2 moved red hue 1–2° *toward orange* compared with
  Vision3 250D. The gallery says the opposite: Eterna's reds sit about 3.6°
  more crimson. The synthetic probe did not show it.
- **The cause:** the +0.03 b shadow cast (about 0.8° of it) plus too little
  red hue in the palette.
- **The fix:** shadow cast b set to 0 and palette red hue moved from −4.5° to
  −9°, with orange left alone so skin keeps its hue. Measured median red hue,
  V2 against 250D:
  - food board 25.5° against 25.8°;
  - Healey 25.0° against 26.9°;
  - Volvo 18.8° against 19.5°;
  - skin within about 1° of 250D.
- **Elsewhere,** across all 19 frames:
  - Mean chroma is 0.044, against 0.043 for 250D.
  - Greens and magentas run 5–10% richer than 250D, as the gallery shows.
  - Blacks are true: p5 L is 0.10, about the same as 250D.
  - Skies and blues are unchanged from 250D within measurement.

## 8. Distinctions

- **Against Vision3 250D:**
  - flatter;
  - greens fresher and teal;
  - a mint rather than neutral highlight;
  - warm rather than neutral shadows;
  - crimson reds;
  - slightly coarser grain.
- **Against Portra 160:**
  - softer and paler;
  - warm colours quieter;
  - greens fresher;
  - no warm highlight.
- **Against Vision3 500T:**
  - daylight-balanced;
  - softer;
  - finer grain;
  - warm, not cool-green, shadow lean.

## 9. Tests

`test_core.cpp` pins the directions:

- fresh teal-leaning greens, crimson reds, livelier magentas and deeper yellows;
- the flatter red record (cyan-leaning highlights, warmer shadows);
- the flattest V2 gamma and a higher negative toe than Vision3's;
- correlated grain, with granularity between Vision3 250D's and 500T's;
- near-zero halation.

## 10. Not Established

- **The galleries mix fresh and expired rolls.** Expired Eterna adds base fog,
  heavier grain and green or magenta casts. These are not modelled. The
  gallery's lifted blacks (p5 L 0.24) and some of the mint tint may come from
  expiry or scanning rather than the fresh stock.
- **No rms granularity is published for 250D.** The grain level is a judgement
  from claims and reports.
- **The slopes and D-min values are read by eye** from Fujifilm's chart.
- **The gallery was measured from browser thumbnails,** which may compress
  differently from the Lomography sets.
