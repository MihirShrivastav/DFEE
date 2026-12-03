# Superia X-TRA 400: review brief

## What we are judging

We want a convincing photograph made on Fujicolor Superia X-TRA 400 and viewed
as a well-balanced color-negative print or scan. The stock should own its tone
and palette; the unfilmed RAW is context, not the target. Review current and
candidate independently against this brief, then compare them. Use actual film
photographs for visual context, not as matched calibration. Exposure, scene,
emulsion generation, aging, lab, scanning and edits can all change a reference.

## Evidence and uncertainty

- [Fujifilm's bulletin](https://asset.fujifilm.com/www/us/files/2025-06/8abba3dd9d004f44d1e9c7fdbdf5c520/films_superia-xtra400_datasheet_01.pdf)
  describes daylight ISO 400 color negative, smooth skin and gray balance across
  tones, wide exposure latitude and a print-oriented result. It does not specify
  our digital RGB transforms or prove a universal green cast.
- [Carlos Garcia's film photographs](https://carlosgrphoto.com/2018/07/07/fujifilm-fujicolor-superia-x-tra-400-review/)
  show multiple scenes; the photographer reports vivid reds and greens, balanced
  blues and occasional ruddy skin. Those are photographer/scan observations,
  not universal measured facts. [The Darkroom gallery](https://thedarkroom.com/film/superia-x-tra-400/photo-gallery/)
  offers additional diverse film examples with variable capture and processing.
- Our profile targets X-TRA 400 but does not establish a measured generation or
  calibrated scan. Strong color, color compression and exposure-dependent behavior
  are review goals; their exact shape and strength remain authored hypotheses.

## Review criteria

For each image, identify what works, what falls short and why it matters for
Superia; use image features as evidence for a stock trait, not as the goal itself.

1. **Tone:** Is there believable color-negative depth and midtone separation,
   with a smooth toe and highlight shoulder? Flag blocked meaningful shadow
   texture, brittle clipping, gray wash or flat contrast, but do not assume a
   genuinely dark scene must be light. Assess exposure brackets separately.
2. **Palette and density:** Are colors lively and substantial without uniformly
   boosting saturation or making the photograph look digitally neon? Do bright
   and dark parts of the same color have believable depth and separation?
3. **Color families:** Examine reds, greens and blues when present. Reds can be
   assertive but must retain variation; foliage should keep multiple greens rather
   than one fluorescent or muddy mass; sky/water should remain recognizably blue.
   Yellow, magenta and warm materials must not all converge into the same hue.
   These are hypotheses to check against film examples, not exact shift claims.
4. **Compression and hue:** Check whether highly saturated neighboring colors
   retain distinctions, and whether changes between shadows, mids and highlights
   are smooth. Flag abrupt hue bands, flat clipped reds or loss of color gradation.
   Do not infer the exact compression curve or hue shifts from one unpaired scan.
5. **Skin, neutrals and cast:** Look for plausible skin variation and clean gray
   balance, while retaining illumination. A mild tint can be photographic; a
   blanket green/yellow grade, plastic orange skin or magenta whites needs scrutiny.
   Do not treat every warmth difference as wrong, or infer a stock cast from a
   colored object. Check multiple skin tones when available.
6. **Exposure:** Compare -1/0/+1 film EV with output settings held fixed. Note
   how color depth, hue and rolloff change; separate failures already present in
   the baseline or clipped source from effects introduced by the candidate.
7. **Scope:** Grain, halation and bloom are off in these previews; do not use them
   as evidence for or against the tone/color model. Preview JPEGs do not qualify
   full-resolution texture, actual RAW highlight reconstruction or exact film.

## Required reviewer output

- Give a stock-character verdict per scene for current and candidate separately,
  with the specific color family or tonal trait supporting it.
- State whether the candidate improves or worsens Superia character and which
  other trait it compromises. If a trait is not visible or evidence is weak,
  say unknown rather than inventing it. Avoid generic preference or single scores.
- End with cross-scene findings, contradictory evidence, and a targeted next
  change to investigate. Do not propose more saturation merely because it is
  stronger; no stock is a reference for another stock.

## Contextual Review: Source-Aware Candidate

Two independent reviewers assessed the retained control and source-aware
candidate previews against this brief. Their review was based on the linked
manufacturer and photographer descriptions; one explicitly could not inspect
the film photographs themselves. Neither reviewed matched exposure brackets.
This is a qualitative review, not a measured film match.

| Scene | Current stock character | Candidate and tradeoff |
| --- | --- | --- |
| Studio portrait | Plausible negative-style skin and distinct pink fabric and red backdrop, but not uniquely identifiable as Superia. | Reds become stronger, consistent with a documented photographer observation, but the backdrop looks more uniform and closer to the fabric. Skin remains plausible, with some added warmth. |
| Garden portrait | Varied greens and distinct pink, peach and white flowers support a lively palette. | Warm colors look slightly stronger; the reviewers observed a warmer, more yellow-green impression, but this observation does not establish that the red-focused code directly changes greens. Small face and bright petals limit skin and highlight judgments. |
| Red car | Red paint has density and variation, with very deep foliage and underside in both versions. | More assertive red, but the bright paint appears more uniform and its orange-to-red variation less apparent. Neither review established actual channel clipping. |
| Coastal flower | Red-orange tips, yellow petals, greens and blue water remain distinguishable. | Brighter red gives more impact while those families remain distinct, although the small red area limits assessment of gradation. |
| Night fairground | Orange lights and magenta remain distinct; some highlights already appear near-white. | Small increase in warm-color intensity, but no convincing evidence of a more faithful stock rendering. Source clipping and mixed lighting complicate judgment. |

**Decision:** Keep the feature opt-in and do not change Superia's shipping
profile. Greater red intensity is not proof of better color compression or
stock fidelity; in particular, apparent lost variation needs tracing before a
corrective parameter change. The shared option is a limited experiment, not
complete V2 emulation. Next, inspect red and magenta gradients through the
individual renderer stages at controlled exposure, including the car and
portrait, then assess whether a smaller response preserves useful separation.
Separately trace the existing +1 EV portrait highlight loss; do not attribute it
to this candidate without evidence. Actual film-reference comparison, wider
skin-tone coverage, exposure-dependent hue and neutral balance remain open.

## Reference Review And Half-Strength Trial

Two independent reviewers visually inspected actual Superia X-TRA 400 scans
from [Carlos Garcia's review](https://carlosgrphoto.com/2018/07/07/fujifilm-fujicolor-superia-x-tra-400-review/),
including flags, green vans, landscapes and a portrait. Strong reds and varied
greens are plausible in these scans, but different light, subjects, exposure,
processing and scans prevent a calibrated comparison or an inferred compression
curve. These examples are from one photographer, not a representative survey.

Both reviewers found the car's red credible but questioned whether the strongest
candidate makes the sunlit paint too uniform. The portrait's red remains
plausible but competes more with the magenta fabric; the garden maintains varied
color. Neither reviewer could establish exact film saturation, density or color
compression from unmatched photographs. The night scene is dominated by mixed
lighting and bright highlights, so its stock fidelity remains uncertain.

The existing control and full candidate are identical through the saved tone
stage. Their first JPEG difference is at `30_color`, after dye contamination
and the combined color-response stage. In a fixed car paint rectangle
`(440,200)-(690,270)`, mean absolute RGB difference versus control is 11.77/255
at `30_color`, 15.46 at `31_density`, 15.38 at `32_hue_saturation`, and 9.58
at `33_compression`. A portrait backdrop rectangle `(20,100)-(100,450)` gives
7.80, 11.11, 11.85 and 10.95 respectively. These are encoded JPEG differences,
not measures of film density, clipping, or perceptual color separation; the
stages interact and the values do not prove which stage loses gradation.

A scratch-profile half-strength trial changes only source chroma protection from
0.75 to 0.375, leaving shipping profiles untouched. Preview outputs are
`test-outputs/superia-half-car-1201/stages/v2/40_final.jpg` and
`test-outputs/superia-half-portrait-1201/stages/v2/40_final.jpg`. In the same
rectangles its final mean RGB difference from control is 6.01/255 for the car
and 5.14 for the portrait, versus 9.19 and 10.56 for full strength. Both
reviewers described it as a plausible compromise, not a demonstrated improvement
in film fidelity or compression. No broader stock promotion is justified yet.

At +1 EV the unchanged portrait already appears blown in `10_baseline`, which
is after pre-film adjustments and normalization. Stage dumps are display-encoded
JPEGs, so this does **not** establish whether underlying linear data is clipped,
nor distinguish source clipping from placement or display encoding. A float-stage
trace is needed before changing highlight handling. The half-strength trial has
not yet been checked on exposure brackets, additional skin tones or exports.

### Half-Strength: Garden And Beach

The same scratch-profile half-strength candidate was subsequently rendered for
`P1011077.RW2` and `9503186366.rw2`, at the same settings as the retained
control and full candidate. The garden keeps separate peach and pink flowers,
yellow-green foliage and darker greens; the small face is insufficient for a
confident skin assessment. The beach retains red-orange flower tips, pale yellow
petals, green foliage and blue water. The adjustment is visually subtle in both
scenes, so these comparisons do not establish a stock-fidelity improvement.

Mean absolute encoded JPEG channel differences against the control were 0.130
levels out of 255 for the half-strength garden versus 0.188 for full strength;
for the beach they were 0.046 and 0.067 respectively. These are image-wide
differences, not measures of individual color fidelity or compression. The
experiment targets a red/orange response and does not establish that Superia's
greens, blues, exposure behavior or full tone curve are correct. The two retained
renders are `test-outputs/superia-half-garden-1201/stages/v2/40_final.jpg` and
`test-outputs/superia-half-flower-1201/stages/v2/40_final.jpg`.

## Whole-Palette Trial

`superia_palette_v1` is an authored scratch-profile experiment, not a shipping
profile or measured film response. It combines the half-strength source-aware
red option with less yellow-green, blue-highlight and neon compression and
slightly stronger green, cyan and blue gains. Tone curves, density and cast are
unchanged; this is a color-palette pass, not a complete Superia redesign.

The same settings were rendered on the garden, beach, studio portrait, red car
and night fairground under `test-outputs/superia-palette-<scene>-1201/stages/v2/`.
An independent reviewer examined the garden and beach against film scans from
Garcia: colors remain distinct, but the garden reads more yellow-green and the
candidate does not convincingly improve stock fidelity. The beach gains some
warm flower and foreground presence while its water remains blue. Neither image
establishes a compression curve, a neutral cast, or exposure-dependent behavior.
These are different scenes and scans, not calibrated comparisons.

A second reviewer found the studio portrait's skin plausible but the stronger
backdrop more competitive with magenta fabric; on the car, the sunlit red
appeared more uniform. Night highlights were already near-white in both renders,
preventing a reliable shoulder assessment. This reviewer could read reference
descriptions but could not visually load real-film examples in this session.

Decision: keep this candidate experimental. Evaluate the interaction of
yellow-green response and hue-family gains across exposure without collapsing
foliage into one yellow-green; separately assess the existing tone curve, cast
and highlight loss. Do not interpret this palette-only trial as a completed V2
stock or change existing edits based on it.

## Stronger Compression And Grain Trial

The scratch-only `superia_print_v1` / `superia_print_grain_v1` candidate starts
from the existing stock, changing compression strength 0.52 to 0.90, threshold
0.45 to 0.32, grain strength 0.28 to 0.50 and grain size 0.38 to 0.65. These
are authored evaluation settings, not measurements of Superia. It does not
include `superia_palette_v1` changes. Crosstalk, tone, and casts remain at stock
values. The paired variants differ only in whether grain is enabled. Halation
and bloom are off. Stage previews have a 1024-pixel long edge.

The beach, garden and night renders are under
`test-outputs/superia-print-<scene>-1201/stages/v2/40_final.jpg`; grain-off
controls are in `test-outputs/superia-print-off-<scene>-1201/stages/v2/40_final.jpg`.
The grain-on versus off mean absolute encoded channel differences are 1.98,
2.40 and 1.20/255 respectively. They establish different JPEG output, not
physical grain fidelity. The changed compression remains pixel-local and does
not simulate optical spatial blending. Inspect full-resolution exports and
additional exposures before considering any shipping change; preview grain
alone does not qualify texture, scale consistency or genuine film accuracy.
An independent reviewer found the grain noticeable in the beach sky, where it
could resemble an even noise overlay; the garden grain is visible but its film
structure cannot be judged from a reduced preview. The grain-off color changes
looked subtle across all three scenes, so the intended compression improvement
is not demonstrated. The reviewer could not visually inspect actual film scans
in that session. Do not promote on the basis of these previews.

## Red Balance Trial

For the beach baseline, a fixed set of red pixels was selected from the first
stage preview. Median OpenCV HSV values at baseline were H=4, S=195, V=218;
after the color stage they were 6, 169, 209; after density 6, 192, 181; and
the previous final output was 8, 199, 179. JPEG encoding, quantization and HSV
make these diagnostic observations, not film measurements; `30_color` also
includes dye contamination. The observed sequence supports investigating
desaturation/orange movement followed by darkening rather than simply boosting
all reds.

Scratch profile `superia_red_balance_v1` changes early red/orange compression
0.30 to 0.15, enables 0.375 source-chroma protection, density 0.56 to 0.42,
later compression 0.52 to 0.65 and its hue crosstalk 0.28 to 0.12; grain is
the stronger experimental 0.50/0.65 setting. The grain variant is named
`superia_red_balance_grain_v1`. These are authored test parameters, not measured
film values. The same pixels in the grain-on candidate have median HSV
7, 232, 195: brighter and more saturated, but potentially oversaturated. Density
is global, so effects on other colors and skin must be assessed, not assumed safe.

Candidate previews are `test-outputs/superia-red-balance-<scene>-1201/stages/v2/40_final.jpg`
for beach, garden, night and portrait. The grain-off beach is in
`test-outputs/superia-red-balance-off-beach-1201/stages/v2/40_final.jpg`.
No shipping stock was changed. Matched-exposure brackets, other complexions,
native export grain and calibration to film remain open.
An independent reviewer found the beach red more vivid and better separated from
yellow than the previous print trial, but still orange-red; warm garden colors
and portrait skin remained plausible with some added warmth. Night red trails
approached an electric appearance. This review used JPEGs, not actual film
scans or matched exposures. Decision: retain as a scratch candidate, and test
exposure-dependent restraint and skin before promotion.

## Grain Visibility Trial

The scratch-only `superia_grain_rich_v1` uses the red-balance color candidate
and raises grain strength from 0.50 to 0.75 and size from 0.65 to 0.85. This
changes stock parameters, not the source-referenced grain algorithm. The active
native build has `DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT=ON`.

The beach fit preview is `test-outputs/superia-rich-beach-1201/stages/v2/40_final.jpg`;
the garden preview is `test-outputs/superia-rich-garden-1201/stages/v2/40_final.jpg`.
Full-size beach grain-on and grain-off JPEGs and their previews are under
`test-outputs/superia-rich-export-1201/` and
`test-outputs/superia-rich-export-off-1201/`, respectively. Exports use the
same scratch profile; grain is the only requested difference. These generated
files are regenerable and retained for direct review within the storage budget.
Area-reduced export versus preview mean absolute encoded-channel differences
were 2.43/255 for grain-on and 2.27/255 for grain-off, p95 5 in both cases;
sampling and JPEG differences prevent a pixel-parity claim.

The native-scale sky has visible texture but appears quite uniform and strong.
The larger setting alone does not establish realistic, varied film grain or a
match to an unmatched reference scan. This is not a shipping default. Inspect
additional skin, shadows and print-size output and investigate grain structure
before selecting settings. Noise amplitude, particle geometry and visual output
scale need to be judged separately.
An independent reviewer inspected both exports and native-scale sky, water and
flower crops. They found the texture dense and uniform in the sky, less intrusive
on water, and competing with fine petal detail. No prominent isolated colored
speckles or obvious repeating pattern were seen. The reviewer did not inspect a
film reference, so this is not a stock-fidelity verdict. Do not promote this
strength/size change as a grain-structure improvement.

## Correlated Grain Prototype

An opt-in research kernel uses a positive two-scale Gaussian correlation filter
on the existing noise field. This is an authored approximation inspired by
correlated-noise film grain methods, not an AV1 implementation or calibrated
film model. See [AV1's film-grain synthesis description](https://github.com/AOMediaCodec/SVT-AV1/blob/main/Docs/Appendix-Film-Grain-Synthesis.md)
and [Newson et al.](https://edit.ipol.im/pub/art/2017/192/). The latter's GPL
implementation was not copied. The source-referenced projection, density
response, cache and tiling are reused. The `DFEE_RESEARCH_CORRELATED_GRAIN=1`
environment switch is research-only and defaults off; the cache distinguishes
the two kernels. The assay sets it only for explicit correlated variants.

`superia_grain_correlated_v1` and `superia_grain_rich_v1` use identical authored
stock settings (strength 0.75, size 0.85) and color. Final prototype previews:
`test-outputs/superia-correlated-final-beach-1201/stages/v2/40_final.jpg` and
`test-outputs/superia-correlated-final-garden-1201/stages/v2/40_final.jpg`.
The full-size beach export is in `test-outputs/superia-correlated-final-export-1201/export.jpg`;
the existing-kernel comparison is `test-outputs/superia-rich-export-1201/export.jpg`.
The prototype is substantially coarser and visible at fit size, potentially too
prominent in sky; it is not approved as a film match. A first iteration failed
the size-correlation test; the revised size response passes the existing spatial
suite with the research flag enabled. The default spatial suites also passed.
No controlled comparative runtime or independent film-reference review has been
performed. Do not change app defaults without broader review and performance tests.

## Exposure Reference: Garcia

[Carlos Garcia's Superia X-TRA 400 review](https://carlosgrphoto.com/2018/07/07/fujifilm-fujicolor-superia-x-tra-400-review/)
identifies ISO 800 examples as one stop under box speed and ISO 200 examples as
one stop over. The author reports stronger red/green and less pleasing skin in
the underexposed examples, and softer red/green and preferable skin in the
overexposed examples. This is one photographer's experience of film, processing
and scanning, not a measured response curve.

The labeled examples were visually inspected: the underexposed fluorescent
interior is dark and green, while another underexposed street scene has deep reds
and cooler, bright pavement. The overexposed portrait has pale pink skin with
facial modeling; an overexposed red storefront has muted red/magenta wood and
bright pavement. These are different scenes, not matched exposure brackets. The
interior lighting itself may cause green; do not attribute its cast solely to
underexposure or apply it to every dark image.

Existing FilmLab control portrait renders at -1 and +1 film EV are in
`test-outputs/superia-evcheck-portrait-minus1-control-1130/stages/v2/40_final.jpg`
and `test-outputs/superia-evcheck-portrait-plus1-control-1130/stages/v2/40_final.jpg`.
The -1 render darkens skin and increases its depth. The +1 render loses broad
forehead, hand and arm highlight modeling rather than merely becoming pastel.
The JPEG `10_baseline` already looks blown at +1; it is display-encoded after
pre-film normalization, so the source of clipping is not yet established.
Different scenes and scan choices prevent a direct film match or proof that one
stop of the control equals one stop of camera exposure.

Next gate: trace floating-point exposure and channel values before and after
pre-film placement, stock tone and output in the +1 control; use recoverable
daylight samples and a separate clipped control. Only then test a restrained
exposure-dependent red/green response and crossover against -1/0/+1 renders,
keeping neutrals and multiple skin tones credible. Do not use a global green
overlay, automatic exposure matching, or claimed recovered highlight detail.

### Positive Exposure Highlight Fix

The FilmLab comparison uses the Adobe-developed RAW path, not the separate
ACES research baseline. A guarded float trace on the pink portrait found that
at +1 EV a sample entered pre-film normalization as linear RGB approximately
`[0.928, 0.634, 0.480]` but left it as `[1, 1, 1]`. The OKLab-to-RGB helper
clamped positive-exposure values before the film curve, and the highlight
neutralizer also treated exposure-boosted skin as a white highlight. The stock
curve's rendered-input blend could then let remaining values above display white
reach later color stages. This is a processing issue, not evidence of recovered
sensor highlight data.

For developed/rendered input, V2 analysis and positive film exposure, the
renderer now preserves pre-film headroom, evaluates the neutralization trigger
against the unboosted brightness, and progressively favors the stock shoulder
in bright regions. Zero and negative exposure and the V1 path retain existing
behavior. The corrected +1 sample after normalization was approximately
`[1.856, 1.269, 0.960]`; the rendered portrait retains more facial and hand
modeling. The zero-EV portrait matched its previous JPEG byte-for-byte.

The +1 portrait preview is `test-outputs/exposure-fix-plus1-1201/stages/v2/40_final.jpg`;
the beach preview is `test-outputs/exposure-fix-beach-plus1-1201/stages/v2/40_final.jpg`.
The full portrait export and preview are in
`test-outputs/exposure-fix-export-plus1-1201/`. Area-reduced JPEG export versus
preview has mean absolute encoded-channel difference 4.316/255 and p95 15;
these nontrivial differences remain an open preview/export issue, not a parity
pass. Core and session tests passed. Values clipped in the source cannot be
recovered, and unrelated stock/input/exposure cases require broader review.

### Exposure Crossover Candidate

The research-only `superia_crossover_candidate` keeps the `superia_red_balance_v1`
color base and changes only the authored crossover parameters: shadow OKLab a/b
from -0.04/-0.09 to -0.12/-0.08, highlights from 0.06/0.10 to 0.04/0.07,
and exposure sensitivity from 0.42 to 0.65. These are exploratory values, not
measurements. `superia_crossover_off` supplies a separate cast-disabled control;
the stock curve's channel crossover is not disabled by that profile variant.
No shipping profile or grain settings changed.

Using the Adobe-developed input path, portrait, beach flower and garden were
rendered at -1, 0 and +1 film EV, with grain and spatial effects off. Each
candidate has a corresponding `superia_red_balance_v1` control under
`test-outputs/crosscheck-<scene>-<minus|zero|plus>-<variant>-1202/stages/v2/`.
At -1 the portrait's shadowed skin is slightly cooler and less warm; on the
garden the cooler green shadow shift is visible but also affects skin. The +1
portrait remains bright, with modeling retained, while the flower remains vivid.
This is a local tonal cast, not a complete exposure-dependent red/green palette
response, and these images are not matched film exposures. There is no evidence
yet that the candidate is a better overall Superia match. Keep it experimental;
review neutral ramps, more skin tones and night scenes before deciding on stock
defaults, and evaluate hue-family response separately rather than increasing a
global green cast. Preview/export parity remains unresolved.

### Existing Color-Control Trial

The research-only `superia_crossover_color_test` keeps the crossover candidate
and changes red/orange midtone compression from 0.15 to 0.05 and yellow/green
muting from 0.20 to 0.05. Portrait, beach and garden comparisons at -1, 0 and
+1 EV are retained under `test-outputs/crosscolor-<scene>-<minus|zero|plus>-1202/`;
the matching prior candidate is under `crosscheck-<scene>-<exposure>-superia_crossover_candidate-1202/`.
These controls already use local V2 exposure zones, but their profile strengths
cannot be independently authored for shadows, midtones and highlights. The
trial makes flower reds and garden greens somewhat stronger, while also warming
the portrait's skin. It does not establish the desired independent response at
different exposures. The two coefficients were changed together, so attribution
to either coefficient alone is not established. The trial is not a film match or
an approved stock default. A future shared backend should be evaluated for
independent, smoothly varying hue-family and neutral-axis response across
exposure, with stock-specific values, neutral and skin controls, and no automatic
scene-wide palette fitting. Design and review it separately before implementation.

## Finalization Candidate: Initial Cross-Scene Review

The combined starting candidate is `superia_crossover_candidate`: it combines
the earlier red-balance palette and density/compression settings with the
exposure-dependent neutral crossover above. It is an authored hypothesis, not
a measured Superia profile. Grain, halation and bloom are off for this review;
the existing stock and its shipping defaults remain unchanged.

- Beach flower: reds are vivid orange-red and remain separate from yellow;
  the water is deep blue and the sky lighter. This does not by itself establish
  the correct red hue or prove a Superia match.
- Garden portrait (`P1011077.RW2`): hair and skin are warm, foliage stays green
  and pink/white flowers remain distinguishable. Warm skin is a possible stock
  characteristic, not a defect to be neutralized or a separate semantic class.
- Night fair (`P1031566.RW2`): reds and magentas are strong, but bright lights
  approach white and the +1 EV view loses some highlight separation. Source
  clipping, baseline placement and stock response have not been separated, so
  do not claim recovered highlights or compensate by globally reducing color.
- Daylight building (`1959333264.arw`): blue paint and warm brick remain
  distinct; shaded areas are dense while cloud detail remains visible. This is
  an additional general-scene check, not a neutral calibration target.

Night results at -1, 0 and +1 are in
`test-outputs/superia-combined-night-minus-1201/`,
`test-outputs/superia-combined-night-1201/` and
`test-outputs/superia-combined-night-plus-1201/`; the building result is in
`test-outputs/superia-combined-neutral-1201/`. Earlier matching flower, garden
and portrait brackets are under `test-outputs/crosscheck-*-superia_crossover_candidate-1202/`.
These are FilmLab exposure adjustments, not matched film-camera brackets.

The research runner also has `superia_combined_grain_soft`, which applies the
same red-balance and crossover candidate with correlated grain strength 0.50
and size 0.85. Grain-on results are `test-outputs/superia-combined-soft-beach-1201/`
and `test-outputs/superia-combined-soft-garden-1201/`; compare their final images
with the grain-off combined candidate at the same exposure. At Fit, the beach
sky is visibly textured and the garden has texture across foliage and hair. The
sky may be too uniformly prominent; fit previews alone cannot establish natural
grain or export consistency. The beach full JPEG and its fit proxy are in
`test-outputs/superia-combined-soft-export-1201/`; resizing the JPEG to preview
size gives a mean absolute encoded-channel difference of 1.23/255, p95 4/255.
This includes JPEG and sampling differences and is not a native-scale grain
equivalence test. At reduced display size the grain is prominent over the sky
and water while flower details remain visible; judge its strength and texture
against reference film and full-resolution crops before choosing a default.
The development build now also provides this model through the per-photo
`Correlated grain` switch, defaulting off for compatibility. The research
render above used the earlier environment flag; the app switch carries the
choice through preview and export without requiring that flag. Native cache,
determinism and same-size preview/export tests and desktop photo-change/reset
tests pass. This does not yet choose a Superia default.

## Development-Build Integration

The combined candidate's red-balance, density/compression and crossover values
are now the development build's `superia_400` profile values. The original
tone curve and grain defaults are unchanged. The promoted garden and beach
grain-off renders are byte-identical to the corresponding reviewed candidate
renders. Existing saved edits keep their controls but will render with the
updated profile; earlier exported files are not changed.

The night file's full developed input contains 738,392 of 44,173,056 pixels
with all three RGB channels at or above 0.99. This is a ceiling in FilmLab's
developed RGB input, not a measurement of sensor saturation and not a local
trace proving the state of every light. Further highlight behavior is limited
by this input and remains a RAW-rendering issue to investigate separately;
the profile cannot recreate missing channel values. See
`test-outputs/superia-night-decode-1201/report.json`.

The profile is an authored approximation informed by Fujifilm's bulletin and
the cited photographer's examples, not a measured Superia calibration. The
correlated grain model is optional; its Superia default has not been selected.
The promoted profile rendered with its existing stock grain settings and the
correlated research kernel is in `test-outputs/superia-shipping-grain-1201/`.
At Fit it is less prominent than the earlier 0.50 / 0.85 experiment. The app
switch defaults off and the existing grain defaults have not been raised.
The stronger experimental 0.50 / 0.85 model was also inspected at Fit in
`test-outputs/superia-combined-soft-portrait-1201/` and
`test-outputs/superia-combined-soft-night-1201/`: it is visibly present over
smooth skin and blurred bright light trails. These previews do not substitute
for full-size portrait and night export or a controlled grain reference.
Broader photographs, controlled grain performance, and deeper native-scale
preview/export review remain useful follow-up qualification.
