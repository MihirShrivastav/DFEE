# Portra 800: First App-Pipeline Candidate

Date: 2026-12-03. Status: research-only, not a shipping profile.

## Objective and setup

Target a daylight-balanced Portra 800 interpretation with soft bright tones and
skin-range transitions, retained red and green body, distinct cool colors, and
plausible night rendering. The supplied scans and the
[character guide](portra-800-character-guide.md) are appearance references,
not matched measurements. The same color response applies to all hues, regardless
of subject. The diagnostic uses the existing FilmLab stock and V2 scene analysis,
with fixed output and film EV 0 except where indicated. Output is 1024-pixel
stage JPEG; grain, halation and bloom are disabled. Thus these are not finished
photographs or preview/export parity evidence.

## Trials

`portra800_color_trial_v1` changes red/orange midtone compression 0.28 to 0.20,
yellow/green muting 0.28 to 0.14, highlight desaturation 0.64 to 0.46, and
compression crosstalk 0.28 to 0.18. Tone, density and other settings are unchanged.
`portra800_crossover_trial_v1` keeps those edits and changes highlight crossover
a/b from 0.17/0.26 to 0.04/0.06. These are authored control values, not measured
film parameters. The second pair isolates crossover relative to the first trial.

## Observations and direction

- Coastal flower: the original and color-only trial turn the sky beige while
  retaining a deep blue sea and red-orange flower. Reducing highlight crossover
  restores a pale blue sky and leaves a dense orange-red flower and green foreground.
  This establishes the crossover controls' large contribution in this setup;
  it does not establish exact Portra hue. At +1 film EV the blue sky, yellow
  petals and foliage become paler while red remains present. Check whether the
  shoulder and color-dependent lightness/chroma response lose too much color
  before adjusting the curve.
- Garden portrait: the first trial keeps pink flowers and green foliage while
  rendering hair and skin warm. Reduced highlight crossover removes much of the
  yellow veil; hair remains copper and pink flowers remain distinct. At +1 EV
  the face, pale blossoms and foliage become lighter, with strong pink flowers
  still separated. The brightest petals approach white; evaluate highlight
  detail and source clipping before changing shoulder behavior. One complexion
  and lighting condition cannot establish portrait performance.
- Waterfront: the original profile and color-only trial give the sky and white
  building a peach bias. Reduced crossover produces a cooler pale blue sky and
  more neutral building while retaining deep blue water. The facade has limited
  bright-end separation at this size; inspect input clipping and the tone stage.
- Night traffic lights: red, amber and blue remain separate and dark structure
  has a deep toe; changing highlight crossover makes a smaller visual difference
  than in the daylight skies. At -1 EV the dark sign and pole lose separation.
  This scene alone does not establish mixed-light or underexposure performance.
  The visible lamp glow is present with the explicit light-effects switches off;
  do not interpret it as proof that stock halation was tested.

## Decision and outstanding work

Keep the reduced highlight crossover as a provisional direction. The color trial
is not independently attributed to each control, and no film fidelity claim is
justified by unmatched scenes. Further review needs more complexions, saturated
red/green objects, landscape, mixed-light night and both exposure directions.
Trace the +1 highlight and hue behavior with ramps and RAW stage comparisons.
Then test grain at matched scale and halation/bloom off/on across daylight and
night, plus determinism, continuity and preview/export consistency. Do not promote
the candidate to the app until those reviews and regression checks are complete.

## Reproduction

Use a new output directory and the storage guard. Replace the photo and variant
with the required case; append `1` or `-1` for film EV.

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_grain_structure_assay --parallel 2 -- /v:q
python tools/research_storage.py run --output test-outputs/portra-example --limit-mib 24 -- cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_grain_structure_assay.exe --profile-isolate . E:/new_raws/9503186366.rw2 test-outputs/portra-example portra_800 portra800_crossover_trial_v1
```

Results are in `test-outputs/portra-{flower,portrait,water,night}-crossover-20261203/stages/v2/40_final.jpg`,
with color-only and control directories beside them. The first flower color trial
is `test-outputs/portra-first-flower-20261203`. Exposure tests have `evplus1`
or `evminus1` in the directory name. These files are regenerable research
artifacts and may be pruned under the storage policy.

## Texture And Light Trial

The research-only `portra800_finish_trial_v1` adds the app correlated grain
model at strength 0.30 and size 0.48, inherited tonal distribution, halation
profile strength 0.10 with request strength 100, and bloom request 15. V2 keeps
everything else and reduces grain strength to 0.20. Grain, halation and bloom
are existing engine capabilities; these values are authored, not Kodak grain
measurements. Nothing here changes application defaults. The isolated grain,
halation and bloom variants all include the same 0.30 grain and vary the light
requests. `grain` has both lights off, `halation` enables only halation and
`bloom` enables only bloom. The 1024-pixel JPEG is a preview, not a matched
35 mm enlargement or export.

Six different subjects were reviewed at film EV 0: brick and blue windows
(`1959333264.arw`), night fair (`P1031566.RW2`), backlit portrait with lights
(`P1031589.RW2`), garden portrait (`P1011077.RW2`), waterfront
(`9344998941.rw2`) and neon car (`DSC_0108.NEF`). One stock definition and
the same settings were used throughout.

- Brick: orange-brown brick retains depth beside the vivid blue paint. Clouds
  are pale and cool, with warm masonry and dark roof shadows still distinct.
  The sky texture is apparent in V1; this scene is not a matched Portra scan.
- Fair: red/orange light and magenta structure retain separate hues against a
  deep near-black sky; many individual bright lights approach white. V1 light
  isolation looks similar at this scale, so the supplied image does not establish
  the strength or physical realism of the generated halo.
- Backlit portrait: warm yellow clothing and red hair separate from cool white
  lights, with a dark face and light areas close to white. Source lighting and
  camera exposure contribute; toe and highlight clipping require closer review.
- Garden: pale pinks and skin sit beside richer foliage and darker red flowers;
  grain is visible in soft areas in V1. V2 grain is quieter without an obvious
  change to hue or tonal character at fit.
- Waterfront: blue water and pale sky remain distinct; the facade is very bright.
  V1 grain is overly dense in broad sky at this preview size. V2 is finer-looking
  and less intrusive while remaining visible. The grain-free crossover preview is
  the color reference; native-scale structure is still unverified.
- Neon car: red signage and its reflection retain density against blue-gray
  surfaces, with deep black surroundings. Grain appears much less evident than
  in the bright waterfront. This is an observation, not proof of the stage
  responsible; exposure, source noise and preview sampling may contribute.

The grain-only, halation-only and bloom-only comparisons show no readily
distinguishable large halo at fit in the tested fair and waterfront images.
Do not infer a stock-specific halation kernel or claim the source glow is created
by the candidate. Choose V2 as the next *provisional* finish, not a final stock.
Native-scale grain, separate night point-light crops, more complexions and
lighting, deterministic/off tests, and preview/export comparisons remain.
The native assay built and `dfee_spatial_tests` and `dfee_readout_grain_tests`
passed; these general tests do not certify this stock's photographic appearance.

V1 outputs: `test-outputs/portra-finish-{brick,fair,backlit,garden,water,neon}-20261203`.
V2 outputs: `test-outputs/portra-finish-v2-{water,garden,fair,neon}-20261203`.
Light isolation: `test-outputs/portra-isolate-{fair,water}-{grain,halation,bloom}-20261203`.
Use the reproduction command above with the corresponding variant name and a new
guarded output directory. Outputs are regenerable and subject to pruning.

## Fresh-Scene Review

Six RAWs not used in the earlier Portra rounds were rendered with the same
`portra800_finish_trial_v2`, film EV 0, grain, halation and bloom enabled. The
comparison is each image's `10_baseline.jpg` developed input versus its
`40_final.jpg`, at the same preview size. No matched film exposures or independent
reference scans exist for these scenes; the assessment is about the authored
Portra direction, not verified film accuracy. Grain is judged only at 1024px.

| Scene | Baseline-relative rendering and direction |
| --- | --- |
| Orange-clothing portrait (`DSC_0542.NEF`) | Orange jacket remains substantial and distinct from the yellow cap; pale skin is softer and slightly pink, with face modeling retained at this scale. The greens behind it remain separate from the orange, while highlights are gentle. Fine texture is visible in smooth areas. Review other skin tones and strong warm light before accepting the complexion response. |
| Red autumn foliage (`DSC_0099.NEF`) | Bright red leaves retain strong color and separation from the orange-yellow canopy and cool dark greens. The red appears denser and less electric than the baseline; shadows remain deep. This supports the goal of substantial color alongside soft highlights, but requires a saturated-red gamut/texture check at full resolution. |
| Wet red and orange flowers (`DSC_4233.NEF`) | Burgundy-red blooms remain distinct from orange petals and blue-green foliage. Highlights on droplets remain bright, while the dark reds retain body. The image is notably cool in the foliage and shadows; do not automatically attribute this to the stock without lighting and white-balance controls. |
| Blue-hour architecture (`DSC_4295.NEF`) | Blue glass and yellow interior lights remain clearly distinct; the dark structural elements have a deep toe. The finished blue appears stronger and somewhat more violet than the baseline, potentially overpowering the softer Portra reference direction. Check blue hue and lightness across exposure before changing the profile; lighting and source WB are confounders. |
| Greenhouse (`1706909509.rw2`) | The white structure and floor acquire a slight warm/cream character while leaves stay green and dark, with highlighted edges. Bright roof areas are already light in the baseline; review source clipping before changing the shoulder. This is a useful neutral-versus-green crossover test. |
| Purple wildflowers (`3881502663.raf`) | Purple flowers remain identifiable against yellow-green grass. The candidate looks warmer and somewhat more muted than the baseline, while flower and foliage separation survives. Check violet hue and pale flower detail across exposure instead of boosting saturation globally. |

This round adds fresh-scene evidence; it does not validate export-scale grain,
the separate light effects, multiple complexions or film-EV response. Outputs
are `test-outputs/portra-fresh-{orange-portrait,red-foliage,flowers,architecture,raw-170,raw-388}-20261203/stages/v2/`.

## DFEE Integration

The reviewed `portra800_finish_trial_v2` profile was integrated into
`profiles/stocks/portra_800.yaml` and marked V2 in the desktop stock catalog.
The integrated YAML was compared structurally with the retained scratch profile
from the orange portrait and matches exactly. Existing saved Portra 800 edits
automatically use the revised color, highlight crossover and stock defaults;
their appearance can therefore change. Manually selected grain models and
explicit grain or halation adjustments remain user settings.

The research finish explicitly requested bloom 15. DFEE's bloom is a separate
per-photo control with default 0, so integration preserves stored values and
does not silently add bloom to existing edits. Set Bloom to 15 to reproduce the
research finish's bloom request. App previews at default Bloom 0 will differ
from those research previews. This integration is user-directed and provisional:
full-resolution grain, preview/export consistency and closer light-effect
validation remain open as described above.

The native profile tests and desktop catalog test pass. The desktop catalog test
requires the Qt runtime directory on PATH when run from the command line.

## Canopy Halation Investigation

The user reported absent Portra halation on `DSC_4339.NEF`. Matching renders
using the same grain and the existing profile with halation enabled/disabled
show very little visible difference around the white lamps at 1024px. The mean
absolute JPEG difference is 0.52 code values over all image channels; JPEG noise
and scene area mean this is not a measurement of halo strength. The effect is
not simply disabled, but the current Portra settings do not deliver a visibly
useful halo here. The earlier integration should not have implied that Portra
halation was validated.

Two research-only trials were assessed against the canopy and waterfront:

1. `portra800_halo_scene_trial` selects the existing scene emitter and reference
   compositing, strength 0.22, threshold 0.68 and exposure gain 1.5. The canopy
   still has weak pale fringes while the waterfront receives an objectionable
   broad bright pink area. Rejected; no app profile change.
2. `portra800_halo_legacy_trial` keeps the legacy path and increases strength
   from 0.10 to 0.50. The canopy still does not produce the desired colored
   halo and the waterfront acquires a pink fringe. Rejected; no app change.

Both source extraction and compositing, preview scaling, exposure response and
stock defaults need isolation before another attempt. A general solution must
avoid broad daylight wash and preserve other stocks, and requires native-scale,
on/off and preview/export checks. Do not claim a fix or raise the default based
on these failed trials. The results are under `test-outputs/portra-canopy-*`,
`test-outputs/portra-halo-fix-*`, and `test-outputs/portra-halo-legacy-*` and
are regenerable research artifacts.

### Daylight References And Gated Trials

The user supplied five additional daylight photographs. At conversation display
size they show blue skies, rich green foliage, peach architecture, clean bright
whites and visible fine texture. The bright subjects are not surrounded by a
large pink wash. Their capture, scan and resizing are unknown; these are visual
guardrails, not measurements of a particular film or halation kernel.

The existing scene-emitter path has two materially different gates. The prior
`reference_v2` trial uses a luminance source with no local contrast gate, while
the older scene-response branch uses peak pooling and a local contrast gate.
The previous trial's lack of gating is a plausible contributor to its broad
daylight wash; only a controlled gate ablation can attribute it independently.
The gated research trial sets scene response on, reference_v2 off, strength 0.40,
threshold 0.75 and exposure gain 1.5, with halation isolated from bloom. The
gated-early trial additionally enables the existing early-additive research flag.

- At fit, the gated canopy render keeps white lamps mostly pale; it does not
  establish the requested visible colored halo.
- The gated render avoids the broad pink waterfront wash seen in the previous ungated scene
  trial, although a faint edge is possible. This is not an independent gate
  ablation: strength, threshold and emitter pooling also differ.
- The large night lamp remains largely pale; warm traffic signals show red/orange
  spill. Neither trial passes the small-white-light and daylight goals together.

The existing early-exposure approach follows the general photographic concept of
secondary exposure from reflected light; see [Kodak's film-formation guide](https://125px.com/docs/motionpicture/kodak_guides/US_plugins_acrobat_en_motion_newsletters_filmEss_04_How-film-makes-image.pdf)
and [darktable's spektrafilm documentation](https://github.com/darktable-org/dtdocs/blob/master/content/module-reference/processing-modules/spektrafilm.md).
Neither specifies Portra's kernel or validates these controls. Reusing existing
renderer modes avoids a new solver, but the tested configurations failed. The
remaining diagnosis must measure emitter energy and its color contribution at
matched small-light coordinates through source, scatter and later color/tone
stages, with consistent halation-off controls, before proposing a new method.
The current evidence does not establish whether source pooling, color deposition,
downstream tone, or several together dominate.

The first supposed gated-early Windows preview was invalid: its environment flag
was mistakenly placed in a Gold-only branch of the diagnostic harness. Its
stage JPEGs are byte-identical to the late trial. It must not be used to judge
early compositing; see the corrected experiment below.

`test-outputs/portra-halo-gated-*` contains the gated trial previews;
they are regenerable. No production profile or shared renderer changed.

### Emitter And Stage Measurements

The research harness was corrected to set the early flag for Portra on Windows.
Corrected images are in `test-outputs/portra-halo-early-corrected-{canopy,water,night}-20261203`.
Compared with the gated late trial, 169765 pixels differ in the canopy final JPEG,
confirming that this ordering comparison now executes a different path.

The existing renderer's float emitter diagnostics were recorded at 1024x683 for
canopy and a corresponding waterfront preview. At selected canopy lamp sites,
energy reaches approximately 1.14, pre-gate emission 1.03, and the local gate
reaches 1.0. Across the canopy, pre/post-gate emission sums are 3441.67/3434.38;
the gate therefore preserves most of this particular scene's emitted energy.
Across the waterfront, corresponding sums are 27417.07/4709.80. These sums are
diagnostic control-space quantities, not physical radiometry; resolution,
camera rendering and scene coverage affect them. The two photographs differ in
content, so their sums do not establish a universal source classification.

In a 31x31 JPEG region around the left canopy lamp (center x=245, y=208), mean
RGB code change relative to the same gated halation-off render is [27.76, 9.38,
2.73] for late deposition and [24.31, 10.55, 3.30] for corrected early
deposition. Values include JPEG quantization, other pixels in the region and
the existing output transform. They show a stronger red-relative-to-green
change for late deposition in this region, not a calibrated film response.
The bright core itself can remain near white while a surrounding region gains
color. Contrary to the earlier fit-only review, the gated trial does deposit
measurable red around the lights. Whether its apparent size, hue and strength
are appropriate still needs visual review at matched display scales and more
sources. These observations do not prove exactly which downstream operation
causes the early/late difference.

Emitter maps are in `test-outputs/portra-emitter-audit-{canopy,water}-20261203/emitter-audit`;
they are regenerable, uncompressed diagnostics subject to the storage policy.
No default or app behavior changed. Next isolate a tighter set of spatially
defined lamp-edge and daylight ROIs through float material stages, evaluate a
small point light and a large light, and validate preview versus export before
selecting a production treatment. Do not tune to a whole-frame JPEG average.

### Preview And Export Scale Check

The research-only `--portra-halo-parity` assay renders identical RAW and gated
candidate settings with grain and bloom off, halation 0 and 100, once through
`render_look_proxy` at 1024 long edge and once through full JPEG export at
8256x5504 (quality 95). It reads the exact scratch profile retained at
`test-outputs/portra-halo-gated-canopy-portra800_halo_gated_trial-20261203/profile-root`.
The render uses `DSC_4339.NEF`, normal exposure and no per-photo adjustments.
The export difference was reduced to 1024x683 with area averaging before ROI
comparison; PNG preview versus JPEG export introduces encoding differences.

| 31x31 preview-coordinate ROI | Preview on-minus-off mean RGB | Reduced export on-minus-off mean RGB |
| --- | --- | --- |
| Left lamp, (245,208) | [28.00, 9.33, 2.84] | [38.68, 15.22, 4.78] |
| Center lamp, (448,175) | [20.32, 5.59, 1.51] | [24.55, 7.51, 2.50] |
| Lower lamp, (584,343) | [14.76, 4.03, 1.28] | [19.76, 5.81, 2.10] |
| Dark sky, (600,175) | [0, 0, 0] | approximately [0, 0, 0] |

The left-lamp halation-off ROI mean is [56.01,69.93,97.91] in preview and
[55.25,68.74,96.84] in reduced export; there is a baseline path difference as
well. These are display-code measurements across areas containing both lamps
and background, not a physical or perceptual halo-width measurement. They show
that the candidate's contribution is materially stronger in the downsampled
export for these samples; they do not prove every image or UI preview behaves
identically. Pixel-aligned off/on crops are retained in
`test-outputs/portra-halo-parity-canopy-20261203/crop-{preview,export}-{off,on}.png`.

Code inspection identifies a plausible mechanism: `render_look_proxy` reduces
its cached source by area averaging before the film pipeline's emitter
extraction, while full export builds the emitter from full-resolution pre-film
pixels and pools into a capped proxy. Small bright sources can therefore be
weakened before thresholding in the preview. Other differences in source decode,
analysis, nonlinear stage order and output encoding remain possible; an
independent controlled source-resolution test is required to quantify each.
The intended fix direction is a shared source-geometry-aware emitter contract
for preview and export, with full-resolution source access and cache/memory costs
assessed before implementation. Do not change stock or renderer based on an
unmatched JPEG comparison. Temporary full exports are pruned after review; the
small crops, PNG previews, metrics and command remain.

```powershell
python tools/research_storage.py run --output test-outputs/portra-parity-new --limit-mib 80 -- cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_grain_structure_assay.exe --portra-halo-parity test-outputs/portra-halo-gated-canopy-portra800_halo_gated_trial-20261203/profile-root E:/new_raws/DSC_4339.NEF test-outputs/portra-parity-new
```

### Controlled Source Reduction

The native `--source-resolution-audit` isolates extraction order using synthetic
linear-float white disks on a 0.02 background. A 2048x2048 source is processed
directly into the existing capped 1024-pixel emitter proxy, or area-reduced to
1024 and 256 before extraction. It uses the gated scene-response settings from
the Portra experiment; no RAW decode, film tone, bloom, grain or JPEG is involved.
The disk center is fixed, so phase sensitivity and other geometries remain
untested. The full-source proxy is 1024 square and the 8:1 reduced-input proxy
is 256 square; their sums cannot be compared directly without area normalization.

For a source level 1.0 and disk radius 1, 2 or 4 full-resolution pixels, the
full-resolution emitter peak is 0.872 and the 8:1 pre-reduced input peak is
zero. At radius 8 the pre-reduced peak becomes 0.534. For level 4.0 and radius
2, full-source peak is 2.875 while pre-reduced peak is zero; at radius 4 the
pre-reduced peak is 0.955. Thus averaging before a nonlinear threshold can
eliminate small emitters even when the full-resolution path detects them.
This confirms an order-of-operations defect in the synthetic case; it does not
quantify how much of the real RAW discrepancy is caused by that defect.

Both audit binaries built successfully. The compact report, exact parameters,
all radii and both reduction ratios are retained in
`test-outputs/portra-halo-source-resolution-v2-20261203/report.json`. Reproduce:

```powershell
python tools/research_storage.py run --output test-outputs/portra-resolution-new --limit-mib 4 -- cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_halation_audit.exe --source-resolution-audit test-outputs/portra-resolution-new
```

The next engineering step is to design and test a bounded, source-coordinate
emitter proxy shared by Fit/zoom/export. Preview must retain the necessary
pre-reduction highlights without creating a per-render full-resolution RGB
buffer, and it must respect crop/orientation and exposure edits. Validate on the
synthetic sweep, small/large night lights and daylight guardrails before enabling
it. Existing crop masks, source caching and active runtime memory constraints
must be inspected; this diagnostic does not implement that contract.

### Redder Halo Trial

The research-only `portra800_halo_red_trial` retains the gated scene-emitter
configuration and uses strength 0.55, core/fringe weights 0.70/1.40, warm core
[1,0.18,0.03] and red fringe [1,0.03,0]. These are subjective candidate values,
not measured Portra parameters. The off arm uses the identical profile and
settings with halation switched off. Grain remains correlated at 0.20; bloom is
off. The candidate changes neither the shipping profile nor the renderer.

At 1024px, small canopy lamps show more red than the preceding gated trial; the
large street lamp still has a mostly pale center and colored traffic lights have
a stronger warm edge. The waterfront does not show the earlier broad pink wash,
but a reddish fringe appears along the bright building: this needs more daylight
controls and photographic acceptance. The fair retains distinct pink, red and
orange lighting, with some warm spill. See
`test-outputs/portra-red-halo-{canopy,water,night,fair}-portra800_halo_red_trial-20261203/stages/v2/40_final.jpg`.

In the prior 31x31 canopy ROI, the old gated trial's RGB change relative to off
is [27.76,9.38,2.73] and the red trial's is [36.10,4.09,-0.08], in JPEG code
values. This shows increased red-relative-to-green in this scene, not measured
film accuracy. An independent full-export versus preview comparison of the red
trial gives preview/reduced-export mean red changes 36.34/47.77 for the left
lamp, 25.22/29.57 for the center and 20.00/25.35 for the lower lamp. Preview
still under-represents these sampled halos. Full exports were pruned; matching
crops are in `test-outputs/portra-red-halo-parity-20261203`.

The live preview cache is itself reduced to a 1024-long-edge image in
`refresh_preview_cache_from_draft`; `render_look_proxy` may reduce it again.
The available draft decode is higher resolution but is not necessarily the
full-quality export decode. Pre-film processing also depends on Film Exposure
and temperature/tint, so a cached emitter cannot be reused blindly across those
edits. A bounded proxy design must record the source geometry and invalidation
inputs, preserve the existing off bypass, and handle transforms before it can
be promoted. Do not assume the experimental red profile fixes this scale issue.

### User-Directed DFEE Integration

The user approved using the redder halo while retaining the ability to disable
it. The exact red trial profile was copied into `profiles/stocks/portra_800.yaml`
and compared structurally with the saved candidate YAML. No shared renderer or
other stock was changed. Existing Portra edits will adopt the new stock halation
when their halation control is nonzero; manual strengths scale the new default.
Setting Halation Amount to 0 bypasses that deposit. The separate bloom control
is unaffected and must also be zero when a fully glow-free comparison is wanted.

The native profile and spatial tests passed, including a check that a zero
halation-strength control resolves to zero. The active desktop Release target
was rebuilt. The already measured preview/export strength mismatch remains open;
integration does not claim source-proxy parity or validated physical film
calibration. Bright daylight edges can receive red fringing with this setting.
