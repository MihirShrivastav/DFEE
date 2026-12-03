# CineStill 800T: Character And Profiling Guide

2026-12-02. This guide defines the intended photographic character of FilmLab's
`cinestill_800t` and a technical framework for developing it. The guide covers
tone, hue, chroma, compression, crossover, illumination, grain and light. It
also records measurements of the current FilmLab profile. It does not change
rendering or assert that the current profile matches film.

## 1. Identity And Evidence

**Target:** CineStill 800Tungsten, 35 mm still photography, normal C-41
processing, tungsten-balanced exposure, a conventional color-negative scan
and display-referred output. Review daylight, mixed light, alternative exposure
and other formats as separate conditions. Record film generation when known.

Evidence labels used throughout:

- **M:** manufacturer statement or published data, with the stated conditions.
- **V:** photographer or lab observation from a scan; lighting, exposure,
  development and scan contribute to the appearance.
- **F:** measurement of the current FilmLab implementation.
- **A:** authored design target or hypothesis to validate in FilmLab.
- **?:** insufficient evidence for a direction or numerical target.

CineStill describes 800T as tungsten-balanced color negative film intended for
C-41 and recommends EI 800 under tungsten. Its guidance discusses a denser
negative and slight gamma increase from C-41 processing. The recommendation
is a photographic exposure index; it does not specify FilmLab tone coefficients
or make the underlying camera RAW brighter. [CineStill exposure guidance](https://cinestill.film/blogs/news/cinestill-800t-in-your-toolbox)

The film's motion-picture origin provides useful context. CineStill discusses
the original 500-speed tungsten stock and its own C-41 preparation. Kodak's
[March 2026 VISION3 500T sheet](https://www.kodak.com/content/products-brochures/motion-picture/KODAK-VISION3-5219-7219-technical-information.pdf)
describes a current anti-halation undercoat replacing traditional remjet.
Generation, construction and processing matter. VISION3's ECN-2 curves are
evidence for that declared product and process; they do not supply measured
800T C-41 curves, a shared 800T halo radius, or a direct conversion formula.

## 2. The Overall Look

The recognizable 800T photograph often combines cool environmental colors,
bright luminous practicals, warm reds or ambers, localized red halation and
visible texture. The balance changes substantially with illumination and scan.
An indoor tungsten scene can have relatively neutral whites; unfiltered
daylight can look distinctly blue or cyan. A negative can produce restrained,
soft scans or punchier, denser prints. [M/V]

The target is a cohesive negative-film image with a convincing tonal scale,
distinctive color behavior and luminous highlights. The cool ambient palette,
warm sources and red halo should coexist naturally in mixed light. A global
teal wash or red haze would obscure the differences between colors and light
sources. The stock is usable for portraits and daylight as well as night. [A]

**Evidence limits:** existing online examples rarely supply a matched digital
capture, RAW, film exposure, scan settings and color target. Their colors are
qualitative reference ranges. Grain, cast and contrast vary with the scan,
exposure, output size, processing, light and creative editing. [V/?]

## 3. Illumination, White Balance And Exposure

### Tungsten, daylight and mixed light

| Condition | Expected visual behavior | Profiling requirement |
| --- | --- | --- |
| Tungsten, around 3200 K | Film balance is intended for warm incandescent illumination; neutrals can appear close to neutral after an appropriate scan. Warm practicals may remain warm. [M/V] | Test neutral, skin, blue and red together. Preserve differences between a white surface and a glowing lamp. |
| Daylight, uncorrected | A cool blue/cyan rendering is common because the film is tungsten-balanced. Scanning and grading can moderate or alter the apparent cast. [M/V] | Review both a deliberately cool rendering and a color-corrected rendering. Avoid treating every daylight pixel as the same cyan. |
| Daylight with warming filter or color correction | The corrected result can be much less blue; exposure/filter compensation and scan affect the outcome. [M/V] | Treat filter/white-balance choice as an explicit condition. Do not claim that a digital adjustment reproduces all filter effects. |
| Mixed tungsten and daylight | Warm practicals and cooler ambient light can coexist in one frame. Source spectra vary across the scene. [V] | Preserve local source color; do not infer a physical illuminant spectrum from camera white balance. |
| LEDs, neon and fluorescent | Source spectrum can produce strong individual colors or green/magenta shifts. [V] | Test representative mixed-color scenes. A color temperature alone cannot describe spiky light spectra. |

[CineStill's guidance](https://cinestill.film/blogs/news/cinestill-800t-in-your-toolbox)
describes use under tungsten and correction for mixed/daylight. A
[photographer's daylight example](https://www.analog.cafe/r/cinestill-800t-film-review-dske)
illustrates an uncorrected cool rendition and discusses an 85C filter. The
photographer's scan and correction remain part of that example.

### Exposure behavior

- **Underexposure:** thin negative regions can have weaker color separation and
  more visible grain after scanning or brightening. Dark scenes can retain deep
  blacks; forcing all night shadows to gray would change the photograph. The
  amount of usable detail depends on the exposure and scan. [V/A]
- **Normal exposure:** seek readable midtone color and controlled practicals,
  with deep surroundings where the scene supports them. [A]
- **Overexposure:** negative film may retain highlight information across a
  useful range, while scans can compress bright colors and practicals. FilmLab
  cannot restore RAW data already clipped by the camera or its input pipeline.
  Determine the shape using controlled brackets and matched output settings. [M/A]
- **Push/pull:** exposure index, development time and scan compensation are
  separate variables. A `+1 EV` FilmLab exposure adjustment is not a chemical
  push process. Defer any push/pull preset until its behavior is specified. [A]

A [night-photography account](https://www.35mmc.com/31/03/2019/my-dark-side-night-photography-with-cinestill-800t-film-by-christian-schroeder/)
describes muddy underexposure and later exposures at EI 400 with long shutter
times. It demonstrates exposure dependence in that workflow, not a universal
brightness curve for every roll or scan. [V]

## 4. Tone, Toe, Shoulder And Contrast

**Visual target [A]:** moderate overall negative-film contrast with solid,
scene-appropriate shadow depth; midtones retain subject separation; highlights
roll into brightness smoothly while keeping color and structure when the source
contains them. A high-contrast scan is a valid separate readout. The film look
should preserve night atmosphere instead of automatically lifting every dark
area. Source highlight clipping remains visible as an input limitation.

| Axis | Target to review | Probe and evidence gap |
| --- | --- | --- |
| `T.mid`, `T.slope(e)` | Midtone separation without a blanket flat/log appearance. Contrast can be adapted through the scan/readout. | Neutral ramp and low/normal/high-exposure photographs. CineStill C-41 sensitometric values are not established here. |
| `T.toe50`, `T.black` | A smooth transition into dark densities; retain or lose shadow separation according to exposure and scan. | Controlled underexposure and fixed readout. Record grain visibility separately. |
| `T.shoulder50`, `T.white` | A gradual highlight transition for information present in the input. Source cores may reach display white. | Neutral ramp, bright windows, reflective metal and lamp cores; report sensor/processing clipping separately. |
| `T.dynamic`, `T.highlight-color` | Coherent highlight color and exposure response without abrupt desaturation or non-monotonic changes. | Exposure sweeps and channel-clipping report. Rendered-probe range is not film latitude. |

An [Analog Cafe review](https://www.analog.cafe/r/cinestill-800t-film-review-dske)
describes medium-low contrast and fine grain in its scans, while noting that
scan contrast can be adjusted. Treat that as a workflow observation rather
than a requirement that every 800T image be flat. [V]

## 5. Color Families

The table expresses photographic hypotheses for review. Color appearance
depends on illumination and scanning. `H`, `C.ratio`, `C.slope`, `H.jac`,
`P.pair` and `L.delta` follow [technical axes V1](stock-character-axes-v1.md).
Hue directions and magnitudes below are intentionally qualitative until
matched measurements exist. Film responds to color and exposure continuously.

| Family | Character to investigate | Exposure and separation checks |
| --- | --- | --- |
| Reds | Luminous, rich reds can coexist with deep crimson and orange-red lights. The red halo has its own spatial response. [V/A] | Preserve distinguishable red, orange and pink material colors. Avoid treating every red surface as an emitter. Measure `H`, `C.ratio` and `P.pair` across exposure. |
| Orange and amber | Incandescent sources can look golden or amber even when nearby tungsten-lit neutrals are balanced. Skin can occupy the same hue range. [V/A] | Retain warm source richness and gradation in orange fabric, hair and skin. Apply a shared hue response across all subjects. |
| Yellows | Warm bulbs, signage and yellow paint span pale cream to saturated yellow. [A] | Distinguish pale highlights from saturated yellow surfaces; avoid converting all yellow to orange or white. |
| Greens | Fluorescent and mixed light can introduce green while foliage varies with exposure and scan. [V/?] | Compare foliage, painted surfaces and neutral patches. Keep a green cast condition-specific; inspect green/cyan and green/yellow separation. |
| Cyans and aquas | Cool ambient light and reflective surfaces can produce strong cyan/teal regions in night and uncorrected daylight examples. [V] | Track cyan hue, density and chroma in shadow and midtone sweeps; retain separation from blue and green. Avoid forcing all dark neutrals into teal. [A] |
| Blues | Daylight or blue-hour illumination can render conspicuously cool on tungsten-balanced film. Blue skies, shadows and signage can have different brightness and saturation. [M/V] | Inspect deep blue, pale sky blue and saturated blue separately. Test daylight correction and tungsten conditions. Prevent blue channel clipping from creating flat cyan or purple. [A] |
| Magenta and violet | Neon, signage and some flowers may occupy these colors; their direction is scan and illumination dependent. [V/?] | Preserve distinct magenta, violet and red where the source supports them. Measure hue and compression before assigning a fixed shift. |
| Whites and neutrals | Tungsten-balanced whites can look neutral in tungsten; daylight can shift them cool without correction. Practical-light cores can be pale, surrounded by colored transition and halo. [M/V] | Track `X.a(e)`, `X.b(e)`, `T.highlight-color`, channel ceilings and white/cream separation. Preserve clipped-white uncertainty. |

**Color compression [A]:** choose a bounded response that gives bright colors
cohesion while retaining distinguishable hues and internal gradients. Measure
chroma slope and neighboring-hue separation separately. Avoid deriving the
target from a single saturated light, flower or sign. Display-gamut compression
has its own stage and measurements.

### Initial Tone And Color Brackets, 2026-12-02

The current `filmic_v4` profile was rendered at -1, 0 and +1 film EV with
grain, halation and bloom disabled, using 1024-pixel previews and fixed output
settings. This is a FilmLab control sweep, not a matched film exposure bracket.
The backlit portrait is mixed artificial light; its precise illuminants are
unknown. Results and reports are in `test-outputs/800t-tone-{canopy,rink,
highway,garden,portrait}-20261202/`.

The garden was also rendered without a stock, in
`test-outputs/800t-tone-garden-control-20261202/`. At zero EV the 800T version
looks warmer and yellower than that no-stock view, with less separation among
some greens and pale flowers. At +1 EV the garden brightens substantially and
highlight color becomes paler. The ice-rink +1 EV retains its strong blue sky
while its ice becomes very bright. The backlit portrait already contains
near-white light sources at zero EV. Source clipping and the existing RAW
rendering can contribute to these results; the comparisons do not isolate the
responsible film stage or measure film latitude.

The warm daylight result warrants investigation against the intended tungsten
balance. Camera white balance, scene light and scan/readout interact, and this
one image does not establish a universal daylight cast. Next trace the stock's
tone, crossover and compression stages with identical settings, then test a
focused candidate across daylight, mixed light and night before altering the
profile. No 800T settings were changed in this initial audit.

### Daylight Evidence And Decision, 2026-12-02

CineStill recommends an 85-series warming filter when using 800T in daylight:
https://cinestill.film/blogs/news/cinestill-800t-in-your-toolbox. In a
photographer's filtered/unfiltered comparison, an uncorrected daylight scan
appears blue/teal, while filtering or scan correction changes that appearance:
https://www.analog.cafe/r/how-to-shoot-cinestill-800t-in-daylight-4n1v.
These observations establish an expected direction under declared conditions,
not a universal numerical cast or a target for every corrected scan.

The daylight garden comparison is warmer than its no-stock rendering. That
does not match the *uncorrected daylight* presentation we intend to evaluate;
it can still resemble a deliberately corrected or warm scan. The garden alone
does not establish a profile defect or prove the illuminant, filter and scan
conditions. The earlier observation should be interpreted in that context.

The application RAW decode requests camera white balance in `raw_decode.cpp`.
The solver can calculate scene-dependent blue normalization when color-cast
handling is Auto, and pre-film normalization applies it in the shadows.
The stock also authors warm highlight biases. These are candidate contributors,
not an attribution of this particular garden result: their actual resolved
values and stage contributions have not yet been isolated.

Next run controlled pre-film, tone, color, compression and crossover stage
comparisons on the garden and a daylight neutral reference, then inspect an
artificial-light portrait and mixed-light night scene with the same settings.
Define explicit unfiltered and corrected presentations before selecting any
default. Do not infer a spectral illuminant from camera white balance or add a
blanket blue cast to all scenes. No profile or app defaults were changed.

### Stage Isolation, 2026-12-02

Used `dfee_grain_structure_assay --stage-compare` at 0 film EV, `filmic_v4`,
with grain, halation and bloom off. This uses the full preview path and saves
JPEG snapshots; it is a qualitative stage trace, not a measurement of RAW
white balance or calibrated film. Garden and night canopy outputs are in
`test-outputs/800t-stage-crossdefault-garden-20261202/`,
`test-outputs/800t-stage-crosszero-garden-20261202/`,
`test-outputs/800t-stage-canopy-20261202/`, and
`test-outputs/800t-stage-crosszero-canopy-20261202/`.

For the garden, the default crossover's `35b_curves_hsl.jpg` is relatively
neutral; `36_color_grading.jpg` shows the prominent warm/yellow shift. With
`DFEE_RESEARCH_CROSSOVER=0`, the 35b and 36 JPEGs are byte-identical. The
late grading stage applies the profile's shadow and highlight OKLab crossover;
the highlight bias points warm (`a=0.15, b=0.22`), the shadow bias cool
(`a=-0.07, b=-0.20`), and exposure-referenced gains modulate them. In this
garden, the combined result includes a pronounced warm image-wide impression.
The canopy's appearance also changes with crossover zero, including its blues.

Changing crossover to zero additionally unifies channel tone multipliers in
the solver, so the *final-image* comparison includes both changes. The within-
run 35b-to-36 comparison isolates the late grading contribution. It does not
measure the separate influence of input white balance, pre-film normalization,
earlier tone or color stages. No validated neutral daylight chart was used.

Decision: the late crossover is a confirmed contributor to the garden's warm
appearance. It is an authored profile effect, not proof of unfiltered 800T's
daylight behavior. Compare targeted stock-specific crossover values with a
daylight neutral target, mixed-light portrait and multiple night scenes before
choosing a profile. Preserve the channel-curve behavior independently during
that experiment. No renderer or profile defaults changed in this diagnostic.

### Restrained Crossover Candidate, 2026-12-02

An isolated profile candidate changes only the late authored crossover:
shadow `(a=-0.04, b=-0.12)` and highlight `(a=0.02, b=0.03)`, retaining
the existing exposure sensitivity and channel curves. These are authored trial
parameters, not measured film data. Run with the guarded
`dfee_grain_structure_assay --profile-isolate ROOT RAW OUTPUT cinestill_800t
800t_crossover_restrained` command; grain, halation and bloom are disabled.

- Garden: `test-outputs/800t-cross-candidate-garden-20261202/stages/v2/40_final.jpg`;
  current: `test-outputs/800t-stage-crossdefault-garden-20261202/v2/40_final.jpg`.
  The candidate reduces the yellow cast and retains a warm daylight appearance,
  closer to a corrected scan than an unfiltered blue-daylight presentation.
  The two `35b_curves_hsl.jpg` files are byte-identical, confirming earlier
  stages match in this comparison.
- Night canopy: `test-outputs/800t-cross-candidate-canopy-20261202/stages/v2/40_final.jpg`;
  current: `test-outputs/800t-stage-canopy-20261202/v2/40_final.jpg`. The blue
  environment remains saturated while neutral structures appear less warm.
- Mixed-light portrait: `test-outputs/800t-cross-candidate-portrait-20261202/stages/v2/40_final.jpg`;
  current: `test-outputs/800t-stage-default-portrait-20261202/v2/40_final.jpg`.
  Warm practicals remain, with a less warm overall treatment.

`dfee_character_cast_tests` passed. This is a first candidate, not a calibrated
or final 800T crossover: daylight neutral references, controlled exposure
brackets, a wider subject range and preview/export validation remain. The
unfiltered-versus-corrected daylight choice remains open. Shipping profile and
app defaults were not changed.

### 800T Look Prototype V1, 2026-12-02

The isolated `800t_look_v1` profile combines the restrained crossover with
authored color trials: saturation boost 1.16, red/orange compression 0.22,
neon compression 0.50, highlight desaturation 0.38, red/cyan/blue chroma gains
0.08/0.07/0.06, and palette crosstalk 0.24. The existing stock tone curve,
grain and spatial effect settings are unchanged. These are hypotheses, not
measured 800T parameters. The stage-comparison renders disable grain, halation
and bloom and use the existing FilmLab RAW rendering path.

Outputs, each under `stages/v2/40_final.jpg`:

- `test-outputs/800t-look-v1-garden-20261202/` and its `garden-minus` and
  `garden-plus` counterparts: daylight, -1/0/+1 film EV.
- `test-outputs/800t-look-v1-canopy-20261202/`: blue-hour canopy.
- `test-outputs/800t-look-v1-portrait-20261202/`: mixed-light portrait.

The garden is less yellow than the original stock and retains separated pink,
red and green colors, but still resembles a corrected daylight scan more than
unfiltered 800T. Its +1 EV highlights become pale. The canopy remains deeply
blue; this alone does not establish a film-specific blue shift because the
input is already blue. Warm light remains distinct in the mixed-light portrait.
There is no matched-film measurement, neutral daylight reference, tungsten
chart, complete tone-curve audit or full-resolution output review. No claim of
authentic calibration or promotion is supported by these comparisons.

Reproduce using the guarded `dfee_grain_structure_assay --profile-isolate ROOT
RAW OUTPUT cinestill_800t 800t_look_v1 [FILM_EV]` command. The shipping stock
and app defaults remain unchanged.

## 6. Neutral Cast And Crossover

### App Integration Prerequisites, 2026-12-03

The native profile contract now accepts the optional string field
`authored_character.default_edit_json` for a version-2 character edit and the
numeric opt-in `halation.reference_v2`. With scene analysis v2, the authored
character is applied before a user's separate character edit and is scaled by
profile strength. The opt-in halation uses the research luminance source,
gain and early tight spread in preview and export. Other stocks remain on
their existing paths when these fields are absent. This is an integration
capability, not a claim that the experimental halation is calibrated.

The desktop now stores `grain_model` as stock, classic or correlated. Existing
saved boolean values migrate to the corresponding explicit model when present;
old sparse edits without a value adopt the stock default. The 800T profile now
selects correlated grain, the fine-shadow values, authored character and
reference halation, and is marked V2. Existing saved 800T edits may therefore
look different. An app-shaped native preview matched the earlier research
canopy and waterfront JPEGs exactly when their bloom setting was matched at 15;
the app's default bloom control is 0, so its default is not claimed identical.

The desktop build and grain-selector persistence/reset UI test pass. Native
core and spatial tests pass, but `dfee_session_tests` fails its exposure-driven
red-spill check: 0/+1/+2 EV produce sums of 38513, 38098 and 36422 rather than increasing. These
are display-domain differences. A separate synthetic spatial test confirms that
the reference emitter increases with source intensity before film development;
the contributions of film response and display clipping remain unisolated.
Do not rebaseline or call the build release-ready. The known daylight pink wash
and full-resolution 800T preview/export validation also remain open.

### Reduced Halation Gain Check, 2026-12-03

Follow-up isolation with the fine-shadow grain candidate: halation-only and
bloom-only previews for waterfront and flower are retained under
`test-outputs/800t-fine-day-{waterfront,flower}-{halation,bloom}-20261203/`.
The waterfront's broad pink area is visible in halation-only and absent in
bloom-only. The experimental halation path is therefore responsible for that
visible wash in this comparison. Preserve the stronger 4x-source-gain canopy
render as a night reference; a daytime correction must keep its strong rings
and allow subtle tint around extreme highlights. The 4x setting is an authored
experiment, not calibrated recovered light. No candidate correction is adopted.

Using the fine-shadow research grain candidate, rendered four daylight RAWs
and the canopy night control with the experimental halation source gain at
1x instead of 4x. Tone, color, spread and bloom remain the same. Finished
previews are in `test-outputs/800t-gentle-halo-{waterfront,flower,garden,building,canopy}-20261203/`.
The daylight pink is less intense but remains broad over the waterfront and
clouds; the canopy's previously prominent red light fringes are weaker. This
global gain tradeoff is not approved as a general default. No shipping stock or
app behavior changed. The images are 1024px previews, not export validation.

CineStill describes red glow around bright points against darker tones:
https://cinestillfilm.com/blogs/news/cinestill-800t-in-your-toolbox. A pink
highlight in an unmatched reference can arise from lighting, exposure, film
and scan choices; it does not establish that every bright surface should turn
pink. Further work should separate source and receiver response and test
daylight and night together without introducing per-image semantic selection.

### Grain Distribution Candidate, 2026-12-03

Research-only `DFEE_RESEARCH_GRAIN_PROFILE=800t_fine_shadow_v1` retains the
correlated grain model and adjusts the scratch stock profile: strength 0.38,
size 0.48, shadow response 1.30, midtone response 0.72 and highlight response
0.28. Previous trial values were strength 0.30, size 0.68, shadow 0.78 and
midtone 1.02. Existing density and blocked-shadow tapers remain unchanged;
therefore this is not a change to the taper function itself.

1024px previews: `test-outputs/800t-grain-fine-{waterfront,canopy,sign,garden}-20261203/`.
Waterfront and garden have the experimental light effects off because of the
known pink wash; canopy and sign have the existing experimental lights on.
Against the matching grain-zero renders, mean absolute RGB JPEG change in a
waterfront sky sample falls from 3.42 to 2.94 code values compared with the
previous 0.30 strength trial; in a dark canopy sample it rises from 0.97 to
1.06. These are unmatched subject regions, not physical grain measurements;
JPEG, content and resolution affect them. The canopy grain still reads subtle
at fit size. The candidate needs full-resolution and preview/export review;
do not call the night visibility or stock calibration complete. App defaults
and the shipping stock profile are unchanged.

### Daylight Finished-Render Check, 2026-12-03

Rendered the V3 research candidate at film EV 0 with correlated grain,
experimental tight halation and bloom on four daylight scenes: person in a
flower garden (`P1011077.RW2`), coastal flower (`9503186366.rw2`), brick
building (`1959333264.arw`) and waterfront (`9344998941.rw2`). Outputs are in
`test-outputs/800t-daylight-{garden,flower,building,waterfront}-20261203/`.
These are 1024-pixel previews with the existing Adobe-compatible input, not
matched film captures or proof of the stock's spectral behavior.

CineStill describes unfiltered daylight as cool and an 85 filter or scan
balancing as ways to warm it: https://help.cinestillfilm.com/hc/en-us/articles/360029186431-Should-I-use-a-filter-on-800Tungsten-in-daylight
and https://cinestillfilm.com/blogs/news/cinestill-800t-in-your-toolbox.
Those references do not establish fixed crossover values or an obligation
for all highlights to be pink. White balance, exposure and scanning matter.

The finished garden retains warm hair, skin and pink flowers, and green
foliage; it does not present a strong global cyan cast. The coastal flower has
deep blue water and a vivid red-orange flower. Brick stays warm against blue
trim and shadow. Waterfront shadows and water read cool blue. These scenes
alone cannot establish a measured or universal 800T crossover, and their input
lighting and prior RAW rendering contribute to the result.

The combined experimental light effects produce broad pink contamination on
white clouds and around the waterfront building. Matched grain-on renders with
both light effects off (`test-outputs/800t-daylight-no-lights-flower-20261203/`
and `test-outputs/800t-daylight-no-lights-waterfront-20261203/`) do not show
those pink areas. This isolates the failure to the combined light stage, but
does not distinguish halation from bloom in this comparison. Hold the current
experimental light defaults for general daylight use; do not conflate this
failure with the stock's crossover. Preview/export and stock fidelity remain
unverified, and no shipping profile or defaults changed.

### Reference-Led Prototype V3

Goal: an authored 800T-style negative presentation with cooler ambient color,
rich red and amber practicals, coherent foliage and preserved neighboring color
separation. The targets are qualitative references, including CineStill's
tungsten/daylight guidance and the photographic examples already linked in
sections 1-5. No matched capture or scan calibration is available.

`800t_reference_v3` uses the V1 candidate's stock tone and palette, a restrained
stock crossover, and the shared V2 character controls. Its authored cool
neutral offsets lessen toward highlights, blue and cyan are shifted and made
denser, reds gain chroma and depth, and greens/yellows are gently restrained.
This is applied to all qualifying colors, without semantic masks or inferred
illuminant. The prior aggressive toe and shoulder alternatives were not adopted.

Preview outputs: `test-outputs/800t-reference-v3-garden-20261202/`,
`test-outputs/800t-reference-v3-highway-20261202/`, and
`test-outputs/800t-reference-v3-portrait-20261202/`, each at
`stages/v2/40_final.jpg`. Grain, bloom and halation are off. The garden keeps
red/pink flowers distinct from foliage, but its overall daylight balance is
restrained rather than strongly blue. The highway retains a cool sky and warm
horizon, but the source already supplies much of that contrast. The portrait
retains warm practicals against blue light. These observations support a first
cohesive candidate, not an authenticated stock match or final curve choice.

The shared K64 tone and character-cast regression tests pass. Exposure sweeps,
additional lighting, reference comparison, and grain/light export review remain
before promotion. The shipping profile and app defaults were not changed.

### Tone And Hue Trial V2, 2026-12-02

Research variant `800t_look_v2` extends look V1 with trial characteristic
gamma 1.16, shoulder onset 4.8 and shoulder hardness 0.50 (previous values
1.10, 5.3 and 0.44). It leaves the existing toe settings in place. The shared
V2 character stage adds authored hue-specific offsets: red chroma +0.06 and
lightness -0.06 EV, cyan hue -2 degrees and lightness -0.06 EV, blue hue -4
degrees and lightness -0.12 EV, with reduced blue chroma in shadows and
highlights and red chroma in highlights. These are experimental design
parameters, not measured film responses. The existing V1 candidate retains its
earlier density and compression edits.

Grain, halation and bloom are off. Rendered comparisons are in
`test-outputs/800t-look-v2-highway-20261202/`,
`test-outputs/800t-look-v2-garden-20261202/`,
`test-outputs/800t-look-v2-garden-plus-20261202/`, and
`test-outputs/800t-look-v2-portrait-20261202/`, under `stages/v2/40_final.jpg`.
The garden 20_tone JPEG differs from V1, confirming the tone trial is active.
The highway remains dark and the portrait retains warm lights. The garden +1 EV
still has pale bright flowers. Visual differences remain relatively subtle;
no matched reference, measured neutral ramp, toe-specific sweep or full-size
render establishes fidelity. Do not promote this candidate. More work is
needed on daylight balance, curve isolation and hue-family sweeps.

The existing K64 tone and character-cast tests pass; they are shared-behavior
regressions, not proof of this 800T trial's accuracy. Run with guarded
`dfee_grain_structure_assay --profile-isolate ROOT RAW OUTPUT cinestill_800t
800t_look_v2 [FILM_EV]`. The shipping profile is unchanged.

### Tone And Hue Isolation Decision

`800t_tone_trial` applies the V2 curve changes without the V2 character edit;
`800t_hue_trial` applies the V2 character edit with the V1 curve. Both retain
the V1 palette and restrained crossover. Outputs are in
`test-outputs/800t-isolate-{tone,hue}-{garden,highway}-20261202/`; the tone
arm also has `800t-isolate-tone-garden-plus-20261202/`. Each directory stores
`stages/v2/40_final.jpg`. Grain, halation and bloom are off.

Decision: retain restrained crossover as a working correction, and do not
promote the combined V2 trial. In the garden, pinks and greens remain distinct,
but the hue-only arm still reads as a warm/corrected daylight scan. In the
highway, the hue-only and tone-only arms make only modest visible changes to the
blue-to-warm horizon and dark road; they do not demonstrate an independently
established 800T color or toe response. The +1 tone-only garden still shows
pale highlights. These observations support a more explicit daylight-balance
experiment and a separate toe/shoulder sweep; they do not establish numeric
film response from unmatched scenes. The current V2 trial is not an app-ready
profile.

### Iterative Balance And Curve Study

The following research-only arms use the V1 palette and restrained crossover.
The cool arms also use the V2 hue character and introduce a uniform neutral
OKLab cast as an explicit authored presentation, with `b=-0.012` (mild) or
`b=-0.030` (strong) and `a` one quarter of `b`. This is not an illuminant
estimate or an automatic daylight detector. The toe arms use onset/hardness
3.2/0.8 and 2.0/1.3; the shoulder arms use 3.0/0.7 and 1.5/0.9. All are
creative tests, not measured 800T curves. Grain and light effects are off.

Outputs are under `test-outputs/800t-study-...-20261202/stages/v2/40_final.jpg`:
`cool-mild-garden`, `cool-strong-garden`, `cool-mild-night`,
`cool-strong-night`, `cool-mild-portrait`, `cool-strong-portrait`, `toe-night`,
`toe-strong-night`, `shoulder-garden-plus` and `shoulder-early-garden-plus`.
V1 controls are in `800t-look-v1-highway-20261202` and
`800t-look-v1-garden-plus-20261202`.

The mild cool arm moves neutral balance toward the unfiltered-daylight visual
direction while keeping pink/red flowers separate from green foliage; the
stronger cast cools the portrait as well. Select the mild arm as the *working
research presentation*, not a stock default or a recovered illuminant. The
toe and shoulder controls are active: at 1024-pixel JPEG output the stronger
toe and earlier shoulder differ from their V1 controls by mean absolute channel
differences of 4.88 and 2.86/255 respectively. These JPEG metrics show output
change, not fidelity. The stronger toe deepens shadows and the early shoulder
compresses highlights, but neither can restore clipped source color; choose
neither aggressive curve as a default from these two scenes.

This finite set does not exhaust possible film looks or establish calibrated
curves. A neutral target under declared illumination, more exposure brackets,
and the combined grain/light and full-resolution reviews are still required
before promotion. Reproduce using guarded `dfee_grain_structure_assay
--profile-isolate ROOT RAW OUTPUT cinestill_800t VARIANT [FILM_EV]`; variants
are `800t_cool_mild`, `800t_cool_strong`, `800t_toe_trial`,
`800t_toe_strong`, `800t_shoulder_trial`, and `800t_shoulder_early`.

The desired result must be described as a **curve across exposure**, with
separate curves for neutral colors and each hue family. A fixed global tint
cannot capture a cool shadow, neutral midtone and warm source relationship.
The input color balance and viewing choices must be declared. [A]

- Measure neutral `X.a(e)` and `X.b(e)` relative to a fixed no-film readout.
- Measure `H(e,h,C)`, `C.ratio(e,h,C)` and `L.delta(e,h,C)` for colored
  samples. Compare their exposure trajectories with the neutral crossover.
- Inspect whether the observed blue/cyan comes from tungsten/daylight mismatch,
  local illumination, the stock's authored response or the scan. Mixed light
  can produce warm and cool parts in the same tonal range. [A/?]
- Skin is an important visual check and shares the same continuous color
  response as other oranges and reds. Review a range of complexions under both
  tungsten and daylight without semantic recoloring. [A]

There is no supported universal numerical 800T shadow/highlight `a,b` target
in the available evidence. Treat numerical settings as authored until matched
reference material supports a tighter target. [?]

## 7. Grain And Image Structure

### Correlated-Grain Highway Trial, 2026-12-02

The manufacturer describes fine grain under substantial overexposure:
https://help.cinestillfilm.com/hc/en-us/articles/360028874632-How-do-I-rate-CineStill-800Tungsten.
Published 35 mm results vary: one photographer reports unexpectedly visible
grain (https://www.myfavouritelens.com/cinestill-800t-35mm-film-review/),
while another describes fine grain
(https://richardhaw.com/2019/07/07/review-cinestill-800t/). Exposure,
development, scanning and output size all affect these observations. Kodak's
published VISION3 500T granularity curves concern that specified stock and
process, and are not a measurement of CineStill C-41 or this implementation:
https://www.kodak.com/content/pdfs/motion/KODAK-VISION3-500T-5219-7219-technical-information.pdf.
Research on film texture describes spatial and inter-channel grain correlation:
https://www.ens-louis-lumiere.fr/wp-content/uploads/2024/02/ENSLL_PHOTO_MONTMEA_2023-English-Fev.pdf.

For a visible 35 mm-style starting point, `800t_look_texture_v1` combines the
existing experimental color candidate with the correlated grain prototype,
authored grain strength 0.55 and size 0.68, stock-default halation control and
bloom control 15. It uses the experimental luminance-source, early-additive,
source-gain-4 and tight-radius halation switches. These parameters are authored
and are not measured 800T grain or calibrated light transport.

Highway output: `test-outputs/800t-highway-texture-v1-20261202/stages/v2/40_final.jpg`.
Grain-only comparison: `test-outputs/800t-highway-grain-v1-20261202/stages/v2/40_final.jpg`.
All three effects off: `test-outputs/800t-look-v1-highway-20261202/stages/v2/40_final.jpg`.
The grain-only and off files have different hashes; that alone does not assess
grain quality. At this 1024-pixel overview the structure is too small to judge
reliably. Full-resolution crops, grain response across tones, preview/export
consistency and a broader photo review remain. Neither the stock nor the app
defaults changed.

**Requested aesthetic:** visible, varied 800-speed color-film texture that
contributes to the whole photograph, especially where night-scene shadows or
enlargement reveal it. [A] Grain should feel integrated with the image, with
different density across tones and subtle channel variation. It must retain
fine detail and avoid broad cloudy patches, repeating patterns and detached
colored speckles. Assess it at Fit, 100% and final output size. [A]

Reference variation is substantial. The Analog Cafe reviewer describes their
800T scans as fine-grained, while night examples, push processing, enlargement
and scan brightness can show much more texture. [V] A prominent grain look can
therefore be an appropriate authored presentation, but its amount is not an
established universal stock constant. Kodak's current 500T ECN-2 description
of shadow grain concerns that specific product and process; it does not measure
CineStill's C-41 scans. [M]

| Axis | Required observation |
| --- | --- |
| `G.rms(e)` | Grain-on minus grain-off luminance variation across shadows, midtones and highlights, with multiple seeds. |
| `G.psd(e,f)` | Fine and broader spatial structure, frequency units and anisotropy at declared output resolution. |
| `G.rgb(e)` | Luminance versus chroma texture and inter-channel correlation. |
| `G.scale` | Film format, output dimensions, preview sampling and zoom. No direct conversion from a profile strength or ISO to measured particle size. |
| Detail retention | Skin, hair, foliage and lettering under texture; controlled grain-off comparison. |

Assess FilmLab's existing and correlated grain options independently. The
current profile's `grain.strength=0.40`, `size=0.52` and `chroma_strength=0.20`
are renderer controls, not measured 800T granularity. The correlated option's
selection and default need explicit app-level validation. [F/?]

## 8. Halation And Bloom

Strong, localized red/orange halos around very bright practicals are a defining
800T reference feature. CineStill describes red glow around strong highlights
against darker tones, including windows and backlit scenes. The company notes
that visible behavior changes with format and lens conditions. [M]

**Photographic target [A]:** a bright source retains its own pale or colored
core, transitions through a warm area and can produce a distinct red fringe
in the neighboring darker region. Shape follows the source and local contrast;
its width and visibility vary with source extent, exposure and output scale.
The halo should remain continuous and localized. Do not manufacture dark rims,
detached outlines, a frame-wide purple wash, or red glows around ordinary
red/orange surfaces. A bright white lamp must be eligible for the effect.

The references supplied by the user show saturated red halos around lamps and
signs in night scenes. They are qualitative scan references, with unverified
capture and processing. The [Analog Cafe sample](https://www.analog.cafe/r/cinestill-800t-film-review-dske)
also labels an example of red rings around point lights. [V]

| Axis | Required measurement |
| --- | --- |
| `S.return(r)` | Spatial response from bright sources and edges at multiple source sizes and intensities, normalized to output/frame scale. |
| Hue/chroma versus `r` | Core-to-fringe hue and chroma, under the declared display pipeline. |
| Source dependence | Equal-intensity white, warm and red sources; saturated non-emissive color controls; highlight reliability. |
| `S.bloom(r)` | Bloom-only response, recorded separately from red halation. |
| Preview/export | Same source location, spread and color across geometry and resolution. |

The existing profile declares a strong red-oriented effect, including
`halation.strength=0.40`, `scene_response=1`, `exposure_gain=3`,
`core_weight=0.65` and `fringe_weight=1.70`. These are authored controls, not
measured film parameters. The user's earlier FilmLab screenshot showed little
visible 800T halation; another earlier experiment produced unwanted red blur on
surfaces while missing the brightest lamp. Both observations require tracing
the actual app's source selection and rendering path. The current YAML alone
does not prove either behavior is fixed. [F/V]

## 9. Current FilmLab Profile: Measured Coordinates

The [stock-character probe](../../tools/stock_character_probe.py) was run for
`cinestill_800t` and `none` using the same controlled chart and conditions as
[measurements 01](stock-character-measurements-01.md): developed 16-bit sRGB
TIFF input, `filmic_v4`, V2 analysis, adaptive off, rendered-input 80, film
exposure 0, 8-bit JPEG preview, grain/halation/bloom off. The report contains
profile and executable hashes and 170 valid of 185 attempted samples. This
is a measurement of FilmLab's current profile, not a measurement of 800T film.

### Neutral output

`Y` is linear output sRGB luminance. `da,db` are Oklab stock-minus-no-film.

| Input EV | No-film Y | 800T Y | 800T da / db |
| ---: | ---: | ---: | ---: |
| -4 | 0.011 | 0.015 | -0.014 / -0.033 |
| -2 | 0.044 | 0.051 | -0.007 / -0.018 |
| 0 | 0.178 | 0.191 | +0.004 / +0.008 |
| +1 | 0.356 | 0.333 | +0.019 / +0.033 |
| +2 | 0.716 | 0.591 | +0.018 / +0.026 |

This probe shows a cool green-blue shadow displacement and warmer highlights
relative to the no-film output. It also shows highlight luminance compression
at +2 in this chart. It does not establish whether those directions or amounts
match film under tungsten or daylight.

### Color response, EV 0 and input chroma 0.08

Hue is the Oklab input angle. `dh` is stock-minus-no-film output hue in degrees;
`C ratio` is output chroma relative to no film; `dL` is Oklab lightness change.

| Hue | dh | C ratio | dL |
| ---: | ---: | ---: | ---: |
| 0° | +3.6° | 0.85 | -0.023 |
| 60° | +3.9° | 0.80 | -0.023 |
| 120° | -3.7° | 0.94 | -0.033 |
| 180° | -4.1° | 1.06 | -0.033 |
| 240° | -4.5° | 0.98 | -0.031 |
| 300° | +0.6° | 0.98 | -0.035 |

At these points the current profile reduces chroma in the 0° and 60° samples
and modestly increases it at 180°. Whether this is appropriate for reds,
warm light and cyan requires the full hue/chroma sweep, photographic context
and real-film evidence. Oklab hue angles are not exact named color categories.
The preview's JPEG quantization and viewing stages are part of these values.

`test-outputs/cinestill-character-probe-20261202/report.json` holds the full
regenerable measurements and validity flags. Use a fresh output directory:

```powershell
cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe tools/research_storage.py status
cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe tools/research_storage.py run --output test-outputs/800t-character-new --limit-mib 24 -- cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe tools/stock_character_probe.py test-outputs/800t-character-new --stocks cinestill_800t
cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe tools/research_storage.py status
```

## 10. Review And Implementation Gate

Review the stock in these controlled sets:

1. Tungsten interior with skin, fabric, neutral walls and a bright bulb.
2. Uncorrected daylight and a separately corrected daylight version with blue
   sky, green foliage, red/yellow objects and neutral surfaces.
3. Mixed-light street/night with white, amber, red, green and blue practicals,
   dark surroundings, reflective metal and a clipped-source reliability check.
4. Portraits across complexions and lighting, including warm hair or fabric.
5. Bright windows, reflective chrome and backlit edges for highlight response.
6. Under/normal/over film-exposure comparisons with constant readout and a
   separate output-brightness adjustment.
7. Grain-off/on Fit and 100% crops on sky, skin, shadows and fine detail.
8. Halation-only, bloom-only and combined light controls; vary source area,
   source color, exposure and output resolution.

First assess the current look against the axes and identify specific failures.
Then adjust the responsible existing profile controls or propose necessary
shared engine changes. Keep camera white balance, film exposure, tonal readout,
grain, halation and bloom distinguishable. Re-run the same scenes after each
focused change. Two failed attempts at one issue trigger reassessment.

### Open questions

- Which 800T product generation, processing and scan conditions best represent
  the intended baseline? How much cool bias remains after declared balancing?
- How do red, cyan and blue trajectories differ across exposure and chroma in
  matched, attributed film examples?
- Is the current red/orange chroma reduction appropriate in ordinary surfaces,
  warm lights and portrait material across exposures?
- Does the current app's halation source detection reach the brightest lamp
  while avoiding sign-wide glow and ordinary saturated surfaces?
- Which grain model and defaults give the requested visible 35 mm presentation
  without excessive coarseness, patterned noise or clouding?
- How do preview and export agree at Fit, 100% and common print sizes?

The guide supplies a grounded starting point. It does not declare an exact
film match or approve profile, grain or halation changes by itself.
