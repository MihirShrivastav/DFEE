# Kodak Vision3 500T: Character Guide And V2 Profile

Date: 2026-12-09. Status: **V2, approved after photographic review on 2026-12-09.** This
guide applies the common [technical axes](stock-character-axes-v1.md) to
Vision3 500T (5219/7219). Values in the targets are directions to tune toward,
not measurements of film.

## Intent And Readout

Vision3 500T is Kodak's fast tungsten-balanced cinema negative. Still
photographers use it developed in ECN-2 and scanned.

- **Default readout:** the scanned ECN-2 negative, as for
  [Vision3 250D](vision3-250d-character-guide.md). The cinema print look stays
  on the Print tab (`kodak_2383`).
- **Light:** balanced for 3200 K (`design_illuminant_k: 3200`, already set).
  Its cool look in daylight comes from Scene light, not from a cast baked into
  the stock.

The target look:

- Soft, low-contrast tone, with a true black and highlights that roll off
  gently.
- Restrained colour, quieter than CineStill 800T, especially in the reds.
- Cyan and teal that stay prominent and keep their colour as they brighten.
- Near-neutral greys when the light matches the film.
- Finer grain than 800T, coarser than 250D.
- Practically no halation.

It must stay distinct from two neighbours:

- **CineStill 800T:** the same emulsion with its anti-halation layer removed,
  processed in C-41. It has red halos, more contrast and saturation, and
  coarser grain.
- **Vision3 250D:** the daylight sibling. It is finer-grained, and its colour
  is just a little quieter.

## Evidence

Evidence tags: **M** manufacturer, **R** external report, **O** observed gallery
statistics, **F** FilmLab measurement, **H** authored hypothesis.

- **M:** [Kodak H-1-5219](https://www.kodak.com/content/products-brochures/motion-picture/KODAK-VISION3-5219-7219-technical-information.pdf)
  (revised March 2026).
  - **Colour:** "outstanding skin tones and color reproduction".
  - **Grain and latitude:** "noticeably reduced grain in shadows"; "2 stops of
    extended highlight latitude".
  - **Base and halation:** "An Anti-halation undercoat replaces the traditional
    remjet backing layer." The current generation therefore has no rem-jet, but
    it still has anti-halation protection.
  - **Balance:**
    - EI 500 under 3200 K tungsten.
    - EI 320 in daylight with a WRATTEN 2 Optical 85 filter.
    - ±200 K needs no filter, "since final color balancing can be done in
      post-production".
  - **Curves** (3200 K, ECN-2; read from the chart):
    - R, G and B run **parallel**.
    - The toe ends near −4 camera stops, and the curves stay straight to about
      +7.
    - Only the blue and green curves bend slightly at the very top.
  - **Grain:** diffuse rms σD (read from the chart) is about 0.007 for red,
    0.009 for green and 0.012–0.02 for blue. That is roughly twice 250D's
    0.004–0.006.
  - **Sharpness:** MTF falls to about 30–35 % at 100 cycles/mm.
- **R:**
  - Concrete observations from photographers who developed it in ECN-2:
    - "These typical red glows are all but absent in Vision 3 film."
    - Compared with 800T: "higher dynamic range, tonal range, no halos and way
      more pleasing colors", while 800T has "higher contrast".
    - "cleaner shadows with less color crossover"; colours "more neutral";
      grain "finer and more uniform" than 800T.
  - These are impressions from small samples.
  - Sources:
    [Invernodreaming review](https://invernodreaming.squarespace.com/last-roll/shooting-kodak-vision-3-500t-review),
    [Phillip Reeve, 800T vs Silbersalz 500T](https://phillipreeve.net/blog/?p=32406),
    [Markus Hagner, 800T vs 500T](https://markus-hagner-photography.com/cinestill-800t-vs-kodak-vision3-500t/).
- **O:** the Lomography gallery for
  [Kodak Vision3 500T](https://www.lomography.com/films/871932805-kodak-vision3-500t/photos),
  using the same method and anchors as the 250D and UltraMax guides.
  - 300 thumbnails were fetched and 292 were usable.
  - Process, lab and lighting vary, and many frames are daylight shots with no
    85 filter. Only the differences between stocks are used.

### Gallery statistics against the anchors

| Stock | Mean C | p5 L | Red C / L | Yellow C | Green hue / C | Cyan C / share | Blue C / L | Magenta C | Neutral a/b mid |
|---|---|---|---|---|---|---|---|---|---|
| **Vision3 500T** | **0.037** | **0.20** | **0.056 / 0.42** | **0.051** | **145° / 0.047** | **0.044 / 0.14** | **0.044 / 0.40** | **0.041** | **−0.005 / +0.002** |
| CineStill 800T | 0.042 | 0.17 | 0.082 / 0.46 | 0.054 | 147° / 0.047 | 0.048 / 0.15 | 0.053 / 0.39 | 0.048 | −0.008 / +0.001 |
| Vision3 250D | 0.033 | 0.20 | 0.053 / 0.38 | 0.050 | 139° / 0.041 | 0.039 / 0.04 | 0.046 / 0.54 | 0.038 | +0.002 / +0.006 |
| Portra 400 | 0.036 | 0.19 | 0.063 / 0.45 | 0.045 | 141° / 0.040 | 0.040 / 0.04 | 0.048 / 0.46 | 0.047 | −0.004 / +0.008 |

What the galleries support:

- **Saturation:** below 800T, between 250D and Portra 400.
- **Reds:** much quieter than 800T's (0.056 against 0.082), close to 250D's.
  800T's vivid reds belong to 800T, not to the emulsion.
- **Cyan and teal:** cyan takes 14 % of the coloured pixels, as in 800T, against
  4 % for the daylight stocks. Blues are dark.
- **Greens:** lean toward teal (145°, against 139–141° for the daylight stocks),
  like 800T.
- **Neutrals:** close to neutral in every zone, with a faint green lean in the
  midtones. There is **no teal shadow or orange highlight cast**. Scanner
  balancing contributes to this.
- **Blacks:** p5 L 0.20, the same as 250D and lighter than 800T's 0.17: a softer
  scan, consistent with lower contrast.

The contact sheet reads as cool, soft and quiet:

- cyan-green fluorescent interiors and cool, uncorrected daylight;
- warm practicals that do not bloom;
- night lights with no red halos.

## Baseline Measurement (profile before V2)

**Conditions:** filmic_v4 with analysis v2; adaptive off; grain, halation and
bloom off. Input chroma is 0.08.

| Neutral | Vision3 500T | CineStill 800T | Vision3 250D | Portra 400 |
|---|---|---|---|---|
| L at −4 EV (none 0.222) | **0.263** | 0.247 | 0.244 | 0.238 |
| a/b at −4 EV | **−0.021 / −0.059** | −0.010 / −0.027 | −0.005 / −0.009 | −0.009 / −0.017 |
| a/b at +1 EV | **+0.027 / +0.043** | +0.000 / +0.003 | +0.003 / +0.010 | +0.003 / +0.010 |

Colour response of the current 500T, as chroma ratio and hue change:

| Family | −2 EV | EV 0 | +1 EV |
|---|---|---|---|
| Red | 0.61 (−30°) | 0.89 (+9°) | 1.04 (+14°) |
| Orange | **0.36** | 0.89 | 1.09 |
| Yellow | 0.46 (+33°) | 0.91 | 1.01 (−12°) |
| Green | 1.15 (+37°) | 0.90 | 0.78 (−28°) |
| Cyan | 1.50 | 0.84 | **0.32** (−33°) |
| Blue | 1.79 | 0.79 | **0.20** |
| Magenta | 1.25 (−29°) | 0.85 (+11°) | 0.83 (+33°) |

What the baseline shows:

- **A teal-and-orange grade:** the profile still authors it (crossover shadow
  −0.10/−0.32, highlight +0.18/+0.26).
  - Shadow greys turn blue and highlight greys turn orange, two to six times as
    strongly as in any anchor.
  - Under that cast, dark warm colours lose up to 64 % of their chroma, while
    dark cyan and blue gain up to 79 %.
  - Colours rotate by up to 37° with exposure.
  - The datasheet's parallel curves and the gallery's neutral greys both
    contradict this. It is the generic grade the
    [800T guide](cinestill-800t-character-guide.md) warned against.
- **Lifted shadows:** −4 EV grey is the most lifted of the four (0.263), which
  risks milky blacks.
- **Pale skies:** at +1 EV, cyan and blue keep only 32 % and 20 % of their
  colour. The warm highlight cast cancels them, which is the "peach sky"
  problem. The gallery shows cyan as a defining colour, so skies should hold.
- **Midtone saturation:** about right at EV 0 (0.79–0.91), which already sits
  between 250D and 800T.

## Feature-Axes Targets

| Axis | Vision3 500T target | Evidence |
|---|---|---|
| `T.mid`, `T.slope` | Low contrast, about the same as 250D and below 800T | M, R, O |
| `T.toe50`, `T.black` | Long toe, but a true black: −4 EV grey no lighter than 250D's 0.244 | M, O, H |
| `T.shoulder50`, `T.white` | Long, soft shoulder | M |
| `X.a/X.b` | Near neutral at every exposure; at most a faint cool-green lean in the shadows (|b| ≤ 0.015 at −4 EV, not the current −0.059) | M, O, R |
| `C.ratio` | Quieter than 800T at every exposure; reds near 250D's | O, R |
| `H` | No exposure-dependent hue twists beyond about ±10° | M (parallel curves) |
| `C.cross` | Cyan and blue keep colour as they brighten (+1 EV ≥ 0.65, as for 250D) | O, H |
| `L.delta` | Blues dark; yellows and greens light | O |
| Grain | Correlated model; coarser than 250D, finer than 800T | M, R |
| Halation | Near zero: the anti-halation undercoat | M, R |
| Illumination | 3200 K design light (kept); the daylight cool look comes from Scene light | M |

## Profile Changes

| Setting | Before | After | Reason |
|---|---|---|---|
| `crossover.shadow_cast_a/b` | −0.10 / −0.32 | −0.03 / −0.06 | Parallel curves; neutral gallery greys |
| `crossover.highlight_cast_a/b` | +0.18 / +0.26 | +0.02 / +0.03 | Same reason; the cause of the peach skies |
| `crossover.exposure_sensitivity` | 0.46 | 0.30 | As for 250D |
| `tone_response.channel_*_mult` | blue shoulder 1.22 | blue shoulder 1.04, other channels near 1 | The blue shoulder pushed highlights orange |
| `color_response` biases | shadow b −1.6, highlight b +0.65 | shadow b −0.5, highlight b +0.2 | A faint cool-green shadow lean only |
| `characteristic_curve.gamma` | 1.04 | 1.08 | Contrast about level with 250D (M, O) |
| `characteristic_curve.toe_hardness` | 0.46 | 0.72 | A true black at −4 EV |
| `negative.*` | latitude-derived | toe_start −4.0, toe_span 2.5, shoulder_start 7.0, shoulder_span 3.0 | H-1-5219 curve (filmic_v5) |
| `hue_saturation_response.saturation_boost` | 1.04 | 1.12 | Gallery chroma a little above 250D's |
| `hue_saturation_response.cyan_blue_highlight_compression` | 0.42 | 0.26 | Skies hold their colour as they brighten |
| `hue_chroma_gain` | red 0.06, cyan 0.03 | red 0.02, cyan 0.06 | Quiet reds; prominent cyan |
| `authored_character` | none | see below | Gallery directions |
| `grain` | strength 0.28, model unset | `correlated`, strength 0.19, size 0.44, granularity 0.09 | About twice 250D's rms, near Portra 800 |
| `halation` | strength 0.04, old fields | strength 0.02, scene-referred, threshold 0.85 | Anti-halation undercoat |

Stored authored character (damping applied):

| Family | Stored edit |
|---|---|
| Red | S −4%, D −0.026 |
| Yellow | D +0.026 |
| Green | H +4.5°, S +5% |
| Cyan | S +5% |
| Blue | S −10%, D −0.078 |
| Magenta | S −5% |
| Highlight zone | cyan S +24%, blue S +24% |

The legacy `tone_response` toe and midtone keys were tried and left unchanged:
they do not affect the characteristic-curve pipelines (filmic_v4 and v5).

## Measured Result

The conditions are as in the baseline, on filmic_v5 (the desktop pipeline).
filmic_v4 gives the same figures within 0.005.

| Neutral | Before | After | Vision3 250D | CineStill 800T |
|---|---|---|---|---|
| L at −4 EV (none 0.222) | 0.263 | **0.245** | 0.244 | 0.247 |
| a/b at −4 EV | −0.021 / −0.059 | **−0.009 / −0.009** | −0.005 / −0.009 | −0.010 / −0.027 |
| a/b at +1 EV | +0.027 / +0.043 | **−0.001 / +0.007** | +0.003 / +0.010 | +0.000 / +0.003 |

Colour response, as chroma ratio:

| Family | −2 EV before | −2 EV after | EV 0 before | EV 0 after | +1 EV before | +1 EV after | EV 0 800T / 250D |
|---|---|---|---|---|---|---|---|
| Red | 0.61 (−30°) | 0.83 (+5°) | 0.89 | 0.76 | 1.04 | 0.66 | 0.97 / 0.79 |
| Orange | 0.36 | 0.93 | 0.89 | 0.79 | 1.09 | 0.71 | 0.88 / 0.80 |
| Yellow | 0.46 (+33°) | 0.97 (+11°) | 0.91 | 0.87 | 1.01 | 0.74 | 0.87 / 0.88 |
| Green | 1.15 (+37°) | 1.19 (+8°) | 0.90 | 1.02 | 0.78 | 0.81 | 1.04 / 0.92 |
| Cyan | 1.50 | 1.28 | 0.84 | 1.08 | 0.32 | 0.79 | 1.11 / 0.92 |
| Blue | 1.79 | 1.28 | 0.79 | 0.98 | 0.20 | 0.72 | 1.25 / 0.93 |
| Magenta | 1.25 (−29°) | 1.05 (−8°) | 0.85 | 0.88 | 0.83 | 0.71 | 1.05 / 0.85 |

- Greys stay neutral at every exposure, and the exposure-dependent hue twists
  are gone.
- Reds are now well below 800T's; cyan and green sit above 250D's, matching the
  gallery.
- Skies keep their colour as they brighten.

**Visual check:** six RAWs at desktop settings (filmic_v5, Auto scan, Scene
light Neutralize), compared with the old profile, 800T and 250D. There is also
a daylight Scene light "Keep" sheet. Sheets are in
`test-outputs/v500t-review-20261209/sheets/`.

- **Van:** the peach sky is gone.
- **Canopy and lamp:** no red halos around the lights, unlike 800T.
- **Daylight with Keep:** the cool cyan-blue of uncorrected tungsten film, as in
  the gallery's daylight frames.
- **With Neutralize:** in daylight, 500T sits close to 250D, with richer cyan
  and green and coarser grain.

## Not Established

- The gallery mixes ECN-2 and C-41 processing and daylight without filters.
  The scanner's colour balance hides any real cast, so "near neutral" is
  supported, but its exact size is not.
- The curve and granularity figures are read by eye from Kodak's charts.
- Push processing is not modelled.
- With Scene light set to Neutralize, a daylight frame on 500T looks close to
  250D. The two stocks differ most in grain, in cyan and green, and under
  their design light.
