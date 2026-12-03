# Kodak Portra 800: Technical Feature Axes

Date: 2026-12-03. Status: **measurement plan and authored visual targets, not calibrated film coordinates**. Uses the shared [stock-character axes](stock-character-axes-v1.md) and the [Portra 800 character guide](portra-800-character-guide.md). Values in the existing app YAML are control-space parameters, not measurements of film.

## Measurement Contract

Keep `p` (authored engine controls), `B(p, condition)` (engine output) and `R(stock, condition)` (actual film/reference interpretation) distinct. Record profile/executable hashes, RAW identity and camera development, WB, scene placement, film EV, exposure adjustment, active analysis/version, stock strength, print/readout and output gamut, grain/light controls, scale and source image. Report unknown scanner and processing choices. A developed RAW is not automatically scene-linear. Synthetic developed-TIFF probes must be labeled separately from RAW tests, and rendered output is not a measured negative density.

Use the common axis document's log exposure and Oklab definitions, hue-wrap handling, chroma epsilon, no-stock comparator and clipping validity. Capture both absolute outputs and relative differences. Negative and nonfinite input and out-of-gamut values require explicit counts; never silently interpret clipped output as recovered highlight information. Interpret results with photographs and declared references.

## Stock-Specific Axis Targets

| Axis | Target to evaluate | Conditions and failure checks | Evidence |
| --- | --- | --- | --- |
| `T.mid`, `T.slope(e)` | Moderate tonal body with clear dimensional midtones. | Neutral sweep and face/fabric/foliage at consistent output; avoid flat gray or excessive hard contrast. | Authored target; Kodak claims extended latitude, not exact output slope. |
| `T.toe50`, `T.black` | Smooth shadow compression with plausible dark anchors and useful differentiation when available. | Dark neutral ramp, multiple complexions, hair and night; report censored floor and input clipping. | Kodak describes underexposure latitude; numerical toe is unknown. |
| `T.shoulder50`, `T.white`, `T.highlight-color` | Graduated highlight response with colored and neutral detail where input supports it. | Neutral/colored ramps, cloud, white fabric and lamps; distinguish film stage, readout and gamut. | Highlight latitude is manufacturer-described; screen rolloff remains authored. |
| `H(e,h,C)` | Coherent color families across exposure; blue/cyan, red/orange and greens remain distinct. | 12 hue centers, several valid chromas and EVs against no-stock output; use circular differences. | Exact direction and magnitude unmeasured. |
| `C.ratio`, `C.slope` | Balanced but meaningful chroma; strong colors retain presence while outliers compress smoothly. | Sweep chroma for red, orange, yellow, green, cyan, blue and purple; report output C, local slope and clipping. | Kodak says balanced saturation; saturation and compression are different axes. |
| `L.delta(e,h,C)` | Color weight and depth remain believable as exposure changes. | Track color lightness separately from chroma, especially blue cloth, red fabric and orange/brown complexion patches. | An appearance metric, not chemical dye density. |
| `H.jac`, `P.pair` | Cohesive color without collapsing neighboring hues. | Pair sweeps around red/orange, green/yellow-green, cyan/blue; include Oklab distance, hue and gamut status. | Compression and convergence are hypotheses, not measured coefficients. |
| `X.a`, `X.b`, `X.slope` | Neutral drift varies smoothly and can stay near neutral; respect illumination. | Neutral samples across stops against identical no-stock/readout; report vectors and output clipping. | No universal cool-magenta-shadow trajectory established. |
| `C.cross(e,h,C)` | Hue, chroma and lightness may vary independently with exposure. | Compare RAW film EV -1/0/+1 with fixed output, then a separately labeled output-balanced view; use chart exposure sweep only as a developed-input diagnostic. | Scanning and illumination confound reference trajectories. |
| `G.amplitude`, `G.spectrum`, `G.correlation`, `G.tonal` | Fine, irregular and present high-speed 35 mm texture, with meaningful tonal variation. | Flat patches and real sky/skin/shadows at identical pixel scale, fit, 100% and export; test seed determinism and grain-off. | Kodak says very fine for speed; exact PSD, amplitude and envelope unknown. |
| Halation / bloom onset, spread, energy, hue | Restrained stock light effect with separately adjustable bloom. | Night point lights, window edges and daylight speculars, each effect off/on; test scale/preview/export. | No qualified Portra-specific kernel in available sources. |

## Experiments

1. **Neutral response:** sample -6 through +6 relative EV where the input/output pipeline supports it, in quarter-stop increments. Measure linear output luminance, finite differences, Oklab neutral a/b and clipped channels. Report endpoints and censored results.
2. **Color atlas:** hue centers every 30 degrees, multiple chroma levels and exposures. Measure output hue, chroma and L relative to no-stock at matched readout. Include pair separation and gamut events; avoid interpreting Oklab `L` as physical density.
3. **Exposure ownership:** RAW scenes at film EV -1/0/+1 with output fixed; separately record output-balanced comparisons and never call them matched camera/film exposures. Include 0 EV baseline unchanged across iterations. Push development is a distinct future model.
4. **Stage isolation:** baseline, stock tone, color response, density, saturation, compression, crossover, readout and material effects. Record which shared controls are active; detect stacked effects without assuming parameters map one-to-one to visual impact.
5. **Consistency:** test continuity across exposure zones, hue wrap and near-neutral thresholds; same local input produces the same stock response when unrelated image content changes. Include nonfinite inputs, signed/HDR handling where supported, and RAW clipping warnings.
6. **Texture and light:** compare deterministic grain on/off, separate size/strength/tonal response, 35 mm equivalent image scale and full export. Isolate bloom/halation; retain native crops rather than only reduced previews.

## Photographic Review Matrix

| Scene | Specific checks |
| --- | --- |
| Portraits, several complexions, daylight and shade | Orange/red hue, skin lightness and chroma, hair/shadow toe, bright fabric shoulder; apply the same response to comparable non-skin hues. |
| Colorful fabric and flowers | Red/orange/pink separation, strong-color restraint, density and highlight texture; avoid dullness and neon clipping. |
| Landscape and foliage | Green families, yellow-green transitions, deep foliage, sky contrast and neutral cast; inspect color separation at distance. |
| Sea, sky and blue clothing | Cyan/blue hue, lightness and color retention at 0/+1, smooth highlight and gamut behavior. |
| Daylight architecture | Neutral whites, varied shadow depths, highlight rolloff and unintentional blanket warmth. |
| Night / mixed light | Amber, white, red, green and blue light separation; shadow toe, grain visibility and distinct halation/bloom; avoid semantic selection. |
| Exposure bracket | Color-family and neutral trajectories, tone slope and clipping, with fixed and separately output-balanced views. |

Every review should state the observed result, comparison baseline, intended film characteristic, concrete departure, suspected responsible stage and next action. Record disagreements, scene lighting and scan uncertainty; unmatched reference scans do not certify accuracy. No renders, measurements, profile edits or shipping changes were produced for this documentation phase.
