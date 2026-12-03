# Kodak Gold 200: Technical Feature Axes

Date: 2026-12-03. Status: **research targets and measurement plan**, not measured film coordinates. This stock-specific specification applies the common [technical axes](stock-character-axes-v1.md) to the [Gold character guide](kodak-gold-200-character-guide.md). It does not prescribe a new solver or automatically change the stock.

## Coordinate and evidence rules

Keep separate: `p` = FilmLab profile controls; `B(p, condition)` = measured engine response; `R(condition)` = film/scan observation. A YAML value is not an axis measurement. `B` is not a measurement of physical film. An unmatched scan yields qualitative targets rather than numerical `R` values. Record profile and executable hashes, input domain, WB, placement, film EV, user controls, output/print, gamut, pixel scale and spatial effects for each measurement.

Use the common document's EV, Oklab, chroma epsilon, identity comparator and validity conditions. FilmLab's developed RAW is not automatically scene-linear: declare the actual input and use the developed-input protocol where appropriate. A display-encoded signal must be decoded before a linear-luminance calculation. Color measurement is supplementary to photographic review.

Evidence tags: **M** manufacturer, **O** observed user-supplied reference, **R** external report, **H** authored hypothesis, **U** unknown. A hypothesis is a starting direction, not a universal stock fact or a finished calibration.

## Axis target matrix

| Axis | Gold direction / evidence | Probe and acceptance question | Current certainty |
| --- | --- | --- | --- |
| `T.mid`, `T.slope(e)` | Midtone contrast with substantial color and dark anchors [O,H]. | Neutral ramp plus outdoor/portrait; does color retain body without globally hard clipping? | No numeric film target [U]. |
| `T.toe50`, `T.black` | Smooth low-end compression; deep scene shadows remain possible [O,H]. | Sweep dark ramps, low-key night and hair; check continuity and intentional shadow detail loss. | No measured toe EV or black point [U]. |
| `T.shoulder50`, `T.white`, `T.highlight-color` | Gradual bright-end compression; clean whites and saturated mid-high colors coexist [O,H]. Kodak specifies broad latitude [M]. | Neutral and colored ramps; examine cloud, pool glints and white fabric at fixed output, -1/0/+1 EV. | Physical latitude does not define display shoulder [U]. |
| `H(e,h,C)` | Distinct red/orange, greens and blue/cyan; warmth should not rotate all hues together [O,H]. | 12 hue centers, multiple chromas and EVs; compare to no-stock output, report signed angular shifts. | Direction/magnitude per family unmeasured [U]. |
| `C.ratio`, `C.slope` | Rich color and bounded vivid extremes; avoid pastelifying the palette [M,O,H]. | Sweep chroma at each exposure; report actual output chroma and slope, including gamut events. | Saturation gain is not itself compression [U]. |
| `L.delta(e,h,C)` | Reds, blues and greens can remain visually substantial [O,H]. | Equal-condition hue patches and scenes; report Oklab L change independently of chroma. | Output lightness is not dye density [U]. |
| `H.jac`, `P.pair` | Some cohesion may be desirable while red/orange, blue/cyan and neighboring greens remain separable [H]. | Adjacent hue pairs at several chromas/EVs; test continuous derivatives and distinguish perceptual convergence from gamut clipping. | Amount and source of real-film convergence unknown [U]. |
| `X.a(e)`, `X.b(e)`, `X.slope` | Warm-biased rendition is plausible; cool shadows and nearly neutral highlights can coexist [O,H]. | Declared neutral ramp with fixed output balance; plot a/b difference from identity against exposure. | No universal crossover curve or sign established [U]. |
| `C.cross(e,h,C)` | Exposure may alter hue, chroma and lightness differently across families [H]; bracket reports differ [R]. | Neutral and colored exposure sweeps, -1/0/+1 images, identical placement/readout. | Confounded with scan and light in available references [U]. |
| Grain amplitude / spectrum / correlation / tonal response | Fine, visible irregular 35 mm texture without clouds [M,O,H]. | Flat neutral patches at shadow/mid/high tones, 100% crops, fit and export; record output size and seed. | No measured Gold PSD, correlation or tonal envelope [U]. |
| Light-source threshold, spread and hue | Separate modest specular behavior from bloom [H]. | Day glints, window edges and night lamps, with halation off/on and bloom isolated. | No calibrated Gold-specific halo kernel [U]. |

## Behavioral constraints

- **Color and tone ownership:** measure tone with grain/light off; isolate color response, compression, crossover and readout independently before combining. Preserve identity comparisons under identical settings.
- **Exposure ownership:** film EV affects stock response; output brightness changes readout only. Record Auto Balanced separately, and never equate user film EV directly with a matched physical exposure bracket.
- **Continuity:** ramp smoothly across hue wrap, chroma zero and tonal zones; neutrals have undefined hue. Record invalid, clipped, out-of-gamut and uncertain-highlight samples separately.
- **Local consistency:** identical input samples under the same settings have the same response regardless of unrelated image content. Global image statistics may inform explicit assistance, not silently retune Gold's color character.
- **Cast:** grade neutrals and off-neutral color families independently. Avoid a universal warm overlay, arbitrary tungsten inference or semantic object masks. Investigate illumination and scan as possible causes of a reference's cast.
- **Negative readout:** distinguish film response from print/inversion, gamut mapping and display encoding. Protect highlights through the full chain; RAW clipping remains missing input information.
- **Texture:** compare equal image scale and output dimensions; keep grain strength, particle size and tonal distribution separate. Confirm preview/export consistency before accepting defaults.

## Test matrix and expected discussion

| Scene | Primary axes and visual question |
| --- | --- |
| Sunny water/sky | `H`, `C.ratio`, `C.slope`, `T.shoulder50`: is turquoise substantial and differentiated with clean glints? |
| Flowers and colorful objects | Red/orange/yellow `H`, `L.delta`, `P.pair`: are warm hues rich and distinct without clipping or turning pastel? |
| Foliage with earth/sky | Green `H.jac`, `P.pair`, shadows: do green families, earth and blue remain distinct and coherent? |
| Portraits in daylight and shade | Orange/neutral trajectories, toe and highlights: are skin hues plausible under their illumination while white clothing stays believable? |
| Mixed-light night | `X`, color-family separation, toe and local lights: do amber and green sources remain distinct against substantial shadows? |
| Under/normal/over, same scenes | `T.slope`, `C.cross`, `X.slope`, highlight clipping: is exposure behavior smooth without forcing one scan's color changes? |
| Neutral and saturated ramps | All local axes, hue wrap, gamut and finite output: are apparent color differences produced by the intended stage? |
| 100% smooth-area and detail crops | Grain spectrum, visibility and texture retention: does the texture read as fine film at matching scale? |

Review every photo against its baseline and declared lighting: report tonal contrast and toe/shoulder, family-specific hue/saturation/lightness, compression and separation, then cast/crossover and grain. Give a concrete next adjustment for the responsible stage. Log contradictory examples and subjective disagreement rather than averaging them into unsupported coefficients.

## Implementation sequence after review

1. Reproduce current FilmLab Gold across the matrix with fixed controls and isolate its active stages. Trace all profile fields to actual consumers, including whether highlight desaturation, hue compression and readout stack.
2. Establish one coherent tone-and-color candidate with explicit hypotheses. Use the shared V2 contract and existing feature implementations; do not assume the earlier experimental Gold pipeline is the application path.
3. Compare against independently sourced and user-supplied film examples across conditions; iterate on named issues and stop after two failed attempts at one issue to investigate.
4. Tune stock grain and light against equal-scale crops; verify preview/export and other-stock regressions. Obtain user review before promotion; document saved-edit impact.

No measurements or renders were generated in this documentation phase. Numerical target ranges remain deliberately unassigned until valid reference or engine probes exist.
