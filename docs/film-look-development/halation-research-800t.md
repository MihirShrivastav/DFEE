# CineStill 800T Halation: Research And Design

2026-12-02. Research and proposed implementation. This document does not
change FilmLab rendering or certify a measured CineStill response.

## Photographic Target

CineStill describes a red glow around strong highlights against darker areas,
including practical lights, bright windows and backlit scenes. See
[CineStill's 800T guidance](https://cinestill.film/blogs/news/cinestill-800t-in-your-toolbox).
The company also describes changes in the apparent effect with film format.

The user's night examples show pale or warm light cores surrounded by strong
red/orange transitions. The effect is localized around the illuminated region,
with extent and intensity varying by source. Their capture and scan conditions
are unknown, so use them for qualitative review.

In [Lee's 800T photographs](https://www.myfavouritelens.com/cinestill-800t-35mm-film-review/),
the interior shop photograph shows a red band along an extended bright strip;
the restaurant sign has compact colored bulbs with localized warm fringes. The
author identifies these as 800T photographs and discusses the halation. Light
color, exposure and scan settings are not fully specified. These images show
that useful examples include both long sources and small lights; they cannot
provide numerical stock calibration. Viewing copies were used only as research
artifacts; retain the photographer's attribution and source link.

## Current FilmLab Behavior

The app's 800T profile enables `halation.scene_response`. In
`FilmRenderer::build_filmic_halation_source`, the current source energy is the
maximum of luminance and `0.85 * red + 0.15 * green`. This is a red-sensitive
energy weighting. It is not an object classifier, but it can favor red-heavy
surfaces at a given luminance. A smooth onset and excess-energy gain follow.
The implementation peak-pools into a proxy, then suppresses sources whose
local contrast relative to a broad background is insufficient. Large bright
regions can therefore be suppressed by the contrast gate. The later composite
colors and adds the halo, with additional tone-dependent behavior.

The 'scene' source is selected before the film stages in the current renderer.
The app normally uses a developed RAW input, so this source can already have
display-development and clipping applied. Highlight intensity above a clipped
ceiling is unknown. These facts do not by themselves prove which term caused
the missing halo on the user's lamp; compare the recorded source, gate, spread
and composite at that exact location before assigning a root cause.

## Established Approaches

| Approach | Evidence | Reuse and tradeoffs |
| --- | --- | --- |
| Scalar brightness mask plus multiscale spread | [RapidRAW light effects documentation](https://www.getrapidraw.com/docs/technical/detail-and-effects) describes soft-thresholded luminance, a compact multilevel pyramid and linear-light addition. | Useful precedent for luminance selection and bounded multiscale cost. Its threshold and blend choices are product-specific. It also describes optional clipped-light boosts; those are authored estimates, not recovered exposure. |
| Exposure-domain film transport | [darktable spektrafilm documentation](https://github.com/darktable-org/dtdocs/blob/master/content/module-reference/processing-modules/spektrafilm.md) distinguishes internal scatter, reflected halation and frame-relative scale. | Useful separation of stages and scale. Its full spectral/film pipeline is a different architecture and should not be transplanted into FilmLab as an assumed stock calibration. |
| Analytical transport reference | `tools/halation_reference.py` and earlier project research model normalized scattering in an offline technical RAW path. | Reuse as a transport and sampling control. That reference is not calibrated to 800T and is not currently the app's production renderer. |
| Existing optimized blur | FilmLab already uses OpenCV blurs and proxy buffers. | Benchmark existing Gaussian or multiresolution primitives first. A new solver or copied third-party source requires separate review, including licensing and performance. |

These are available implementation precedents, not evidence that any one
commercial engine is the universal state of the art. A film scan also includes
lens, development, scanner and grading effects.

## Proposed Candidate

This is a creative, stock-authored effect built from established operations.
The exact threshold, spread, color and strength need photographic review.

1. **Source:** read the earliest suitable linear-light image available in the
   existing app pipeline. Record the input path and highlight reliability.
   Expose film-exposure gain once. For developed RAW/TIFF, describe the input
   as developed and acknowledge its finite highlight ceiling.
2. **Selection:** form a nonnegative brightness signal from linear luminance.
   Use a threshold with a smooth knee. Apply the same selection to equal
   brightness regardless of object identity. The colored halo is applied in
   the return/composite stage. An isolated saturated red light can have low
   photopic luminance, so evaluate it explicitly before deciding whether a
   second *general* brightness measure is needed. Avoid an object-color boost.
3. **Spread:** convolve the selected source with nonnegative normalized kernels,
   or an equivalent calibrated multiscale pyramid. Start with existing OpenCV
   separable Gaussian facilities; compare a compact pyramid only if it improves
   speed/quality. Use at least a tighter and a broader scale if visual review
   justifies them. Radius is frame-relative and independent of output size.
4. **Composite:** add a bounded, red-to-amber returned-light contribution at
   the earliest compatible linear stage. Develop/tone the combined result
   where the existing architecture supports it. Preserve the original core;
   do not subtract arbitrary brightness to draw an outline. Keep bloom a
   separate effect. Record any approximation required by the current pipeline.
5. **Controls:** separate amount, soft threshold, spread and hue/saturation.
   Keep thresholds fixed in a declared exposure domain; avoid silently changing
   stock behavior based on image statistics. Preserve existing saved settings
   through an explicit migration plan.

The brightness threshold is an artistic control and can affect bright reflective
surfaces as well as lamps. Two pixels with the same recorded RGB cannot reveal
whether one was an emissive light. Threshold choice, captured dynamic range and
the size of the source set what is selected. Avoid claiming semantic certainty.

For proxy generation, perform source extraction before reduction and use a
normalized area-preserving reduction. Test small subpixel emitters, larger
sources and boundaries. Peak pooling retains visibility but can exaggerate a
tiny source's contribution; averaging can make an unresolved clipped source
too faint. Record this tradeoff and compare integrated energy and visible
results at multiple resolutions. A bounded artistic compensation requires
explicit labeling and validation; clipped brightness cannot be reconstructed.

## Work Plan And Gates

1. Capture the existing 800T source, local-contrast gate, blurred field and
   composite on the user's night RAW. Sample the brightest lamp, the signs,
   the signals and surrounding sky. Record settings and resolution.
2. Build the brightness-driven candidate in an isolated path using existing
   blur/pyramid facilities. Keep current app defaults and saved edits unchanged
   during the comparison. Compare with the offline reference for transport
   sanity, while recognizing their different input/rendering contracts.
3. Test equal-brightness white/red/blue patches, a non-emissive red control,
   small and broad sources, saturated/clipped cores, smooth exposure sweeps,
   uniform illumination and frame edges. Check monotonic contribution with
   source area, continuous profiles, zero-amount bypass and finite output.
4. Inspect the user's night photo, a tungsten portrait, a bright window,
   reflective highlights and daylight foliage. Compare 800T examples and
   the old app at matching output sizes; inspect the actual halo, not only
   summary metrics. Check preview/zoom/export and benchmark on the active build.
5. Select a candidate and tune 800T defaults only after these checks. Test
   other stocks as controls and document the appearance change for saved edits.
   If a threshold-only candidate causes unwanted broad glow, diagnose the
   source and rendering stage before adding another heuristic.

Open questions: compatibility of early-light composition with FilmLab's
developed RAW baseline; source-reduction behavior for clipped subpixel lamps;
the width/color/strength of 800T's authored response; and a brightness measure
that handles saturated lights without promoting ordinary colored surfaces.

## Focused Investigation, 2026-12-02

The existing source uses a red-weighted energy estimate and a local-contrast
gate. On the night RAW at 1024 pixels, the average source-map value in a lamp
region was 0.955 before the gate and 0.303 after it; an area containing the
left traffic signal changed from 0.340 to 0.325. These are regional averages,
including dark pixels, and describe source maps rather than final halo strength.
The gate strongly suppresses the broad bright lamp in this example.

Two opt-in research comparisons were built using the active renderer. The
first uses luminance selection, area-averaged proxy cells and no local-contrast
gate. The second also adds the blurred response before the stock tone and color
stages, without the late compositor's receiver attenuation and highlight clamp.
Bloom remains separate. Neither experiment changes the default rendering.

The first comparison reduces the conspicuous red haze around the signs, but
the bright lamp does not acquire the desired red surround. In the early-additive
comparison it remains mainly warm white with a subtle warm fringe. This does
not meet the CineStill visual target. Stock-specific response, source exposure,
blur widths and the developed-RAW input still require investigation. Clipped
source brightness cannot be inferred from this image. A brightness threshold
also cannot distinguish an equally bright illuminated surface from a lamp.

Evidence: `test-outputs/800t-halation-baseline-focused-20261202`,
`test-outputs/800t-halation-luminance-focused-20261202`, and
`test-outputs/800t-halation-early-focused-20261202`. The focused audit uses
`dfee_halation_audit --stock-focused`; experiments use
`DFEE_RESEARCH_HALATION_LUMINANCE=1` and, for early deposition,
`DFEE_RESEARCH_HALATION_EARLY=1`. The existing `dfee_spatial_tests` passes
with experiments disabled. These photographs do not establish preview/export
consistency, robustness across subjects, or a calibrated film response.

Decision: hold integration. Complete synthetic source and resolution checks,
then investigate the source magnitude and color response at the lamp boundary
and compare additional images before adjusting the stock or enabling a path.

## Halo Variation And Strong-Control Experiment

- Source exposure and area influence the scattered exposure. Bright sources
  against dark surroundings make the result easier to see; background contrast
  is not a reliable way to identify a source. Saturated digital values cannot
  tell us how bright a clipped lamp actually was.
- The same physical spread occupies a larger fraction of a smaller film frame.
  CineStill reports a less prominent effect on medium format, while noting
  differences in depth of field and focal length as additional factors:
  https://cinestillfilm.com/blogs/news/cinestill-800t-in-your-toolbox
- Film construction and anti-halation absorption change the light that returns
  to the emulsion. Optical diffusion, lens flare and scan processing can also
  contribute to the appearance of a published photograph. Kodak describes the
  additional exposure and reduction in sharpness:
  https://125px.com/docs/motionpicture/kodak_guides/US_plugins_acrobat_en_motion_newsletters_filmEss_04_How-film-makes-image.pdf
- Dehancer describes orange near an intense source and red farther away; treat
  this as an interpretation and visual design cue, not a measured 800T layer
  response: https://blog.dehancer.com/articles/halation/
- In inspected night scans, strong halos form smooth colored fields that can
  diminish dark background detail; the field still has film/scan grain. The
  shape, color and strength vary across lamps and scenes. Reference examples:
  https://www.ownzee.com/post/8782/cinestill-800t-halation and
  https://www.shuttergroove.com/reviews/film-photography/cinestill-800t-film-night-walk/

A focused early-additive test used the existing extreme controls: strength 200,
threshold 0, saturation 200 and color -100. The lamp fringe becomes more
visible, while traffic-signal hardware also gains noticeable red haze. This
combined setting cannot isolate the contribution of each control. It does
show that this combination is unsuitable as an 800T default. Compare:
`test-outputs/800t-halation-early-strong-20261202/stock_default.png` and
`test-outputs/800t-halation-early-strong-20261202/red_extreme.png`.

Next isolate source brightness, spread and returned color individually, using
synthetic patches and multiple real scenes. Assess contrast reduction within
the halo alongside its hue and width. Do not interpret photographic comparisons
as a measured calibration or recover clipped brightness by assumption.

## Source-Gain Prototype

An opt-in comparison multiplies the existing source exposure gain by four,
while retaining its soft threshold, area reduction and bounded source response.
The blurred field is added before film tone/color; bloom is off. Four is an
authored diagnostic setting, not an estimate of a clipped light's brightness.
The existing 800T profile remains unchanged.

Night lamp: `test-outputs/800t-halation-source4-20261202/stock_default.png`.
Night fair: `test-outputs/800t-halation-source4-fair-20261202/stock_default.png`.
Each directory includes `halation_zero.png` and an extreme control comparison.
At 1024 pixels the fair develops a visible red field around its lights; the
streetlamp remains mainly pale orange. This discrepancy needs investigation
before choosing a stock setting. The night lamp's zero-effect PNG is bytewise
identical to the earlier early-experiment zero render. These two images do not
verify export scale, full-resolution texture, or other lighting conditions.

Reproduce with `DFEE_RESEARCH_HALATION_LUMINANCE=1`,
`DFEE_RESEARCH_HALATION_EARLY=1`, `DFEE_RESEARCH_HALATION_SOURCE_GAIN=4`,
and the guarded `dfee_halation_audit --stock-focused` command described above.
The latter now produces image-only comparisons; `--stock-maps` captures maps.

## Tighter-Spread Comparison

The 800T profile's outer radius is 48 in units normalized to a 2048-pixel short
edge. At the 1024-by-683 proxy this gives a Gaussian sigma of approximately
16 pixels, with a visible tail extending well beyond that. The source-gain
prototype therefore produced a broad red field around the fair's light strips.

`DFEE_RESEARCH_HALATION_TIGHT=1` multiplies both experimental blur radii by
0.35 before the existing pixel floors; the source and color settings remain
unchanged. This is a comparison value, not a measured 800T parameter.
The [fair render](../../test-outputs/800t-halation-tight-fair-20261202/stock_default.png)
shows less broad haze. The [lamp render](../../test-outputs/800t-halation-tight-lamp-20261202/stock_default.png)
still has a mostly pale warm fringe. The comparison remains experimental;
film-format scaling, zero bypass and preview/export need dedicated checks.

## Additional Scene Review

### White Source Size Diagnosis

The `--size-audit` diagnostic evaluates white disks at radii 4, 12, 32 and
64 pixels and linear source levels 1 and 4 on a dark background. It uses the
experimental luminance source and early additive deposit, with illustrative
material parameters. It does not run stock tone, color, bloom or RAW decode.
At a fixed three pixels outside the edge, the deposited red rises with source
size in both intensity groups. At level 1, red increases from 0.107 to 0.172;
at level 4, it increases from 0.193 to 0.323. These include the 0.02 background.
This rules out a general collapse of the early deposit with larger disks in
this controlled setup; it does not rule out a size-dependent problem later.

The existing real-lamp tight comparison has a broad warm glow even with
halation and bloom disabled. At output coordinate (670,75), halation changes
display RGB from (209,182,150) to (230,188,158); at (750,55), from
(208,180,141) to (230,187,151). The red deposit is present, but the receiver
is already bright and warm. This is a concrete contributing mechanism for the
pale appearance, not proof of the complete cause. The comparisons use an
earlier stock rendering, not the final v3 color prototype, and do not isolate
the upstream origin of the pre-existing glow or quantify film-stage changes.
Inspect the current v3 stage response and the RAW/decode halo before choosing
an intervention; do not infer lost source brightness or suppress source texture
without validating other photographs.

Reproduce the synthetic test using `DFEE_RESEARCH_HALATION_LUMINANCE=1`,
`DFEE_RESEARCH_HALATION_EARLY=1`, `DFEE_RESEARCH_HALATION_SOURCE_GAIN=4`,
`DFEE_RESEARCH_HALATION_TIGHT=1` and guarded `dfee_halation_audit --size-audit`.
The compact report is `test-outputs/800t-lamp-size-audit-20261202/report.json`.

### V3 Lamp Stage Isolation

Rendered `4592278954.raf` through the same experimental V3 stock, exposure,
grain, and preview geometry with light effects off, halation only, and bloom
only. `DFEE_RESEARCH_LIGHT_MODE` selects the diagnostic variant in the assay;
the production renderer and stock defaults are unchanged. The pre-halation
decoded baseline already shows a substantial pale halo around the lamp. This
baseline is an Adobe-compatible processed RAW decode, not untouched sensor data.
An earlier independent scene-referred review also recorded existing flare in
the RAW, but neither observation identifies its optical or processing origin.

At image coordinate (670,75), display-encoded JPEG RGB values with effects off
versus halation-only are: baseline (208,208,184) / (254,215,186), after tone
(193,192,171) / (231,194,167), after color (195,194,176) / (225,200,180), and
final (198,195,178) / (222,195,174). The early red difference decreases from
46 to 24 code values by the final stage. At (750,55) it decreases from 43 to
21. JPEG encoding, clipping and nonlinear color processing mean these are
diagnostic display values, not conserved linear energy measurements. The
halation remains visible in the final, but its contrast against the pre-existing
bright fringe is weak; tone and color processing reduce the visible separation.
At (670,75), bloom-only changes the final from (198,195,178) to (202,199,182).
The sampled bloom contribution is small; it is not the primary explanation.

Evidence: `test-outputs/800t-v3-lamp-isolate-none-20261202/`,
`test-outputs/800t-v3-lamp-isolate-halation-20261202/`, and
`test-outputs/800t-v3-lamp-isolate-bloom-20261202/`. Each contains stage
previews. Combined effects were previously rendered in
`test-outputs/800t-v3-final-lamp-20261202/`. Future candidates should address
the red halo's contrast on bright pre-existing flare and retain the small-light
result; compare multiple sources and avoid assuming true clipped brightness.

### Working White-Light Control

Repeated the V3 light-off and halation-only isolation for `DSC_4339.NEF`, the
canopy image. Settings, grain, exposure and experimental flags match the lamp.
The white canopy lights lose their red rings when halation is disabled,
confirming those rings are created by the prototype in this comparison.

At canopy pixel (448,155), final JPEG RGB changes from (48,66,90) to
(125,61,75). At streetlamp pixel (670,75), it changes from (198,195,178) to
(222,195,174). These selected pixels are illustrative, not matched physical
distances or exposure measurements. The canopy deposit stands against a much
darker receiver; the streetlamp deposit is superimposed on bright flare. Film
response also changes these differences, so the comparison does not isolate
source size as a cause. JPEG and clipping preclude linear-energy interpretation.

Retained comparisons: `test-outputs/800t-v3-canopy-isolate-none-20261202/`
and `test-outputs/800t-v3-canopy-isolate-halation-20261202/`. Continue with
controlled bright-background/flare tests and compare both photographs before
selecting a candidate. A global boost or replacing captured flare is not
supported by this evidence.

### Controlled Background Test

The `--size-audit` now also varies uniform neutral background exposure across
0.02, 0.20 and 0.45, keeping white disks, halation parameters and experimental
flags fixed. All backgrounds are below the source threshold in this test.
For radius 32 and source level 1, the measured emitter sum is 6964.21 in all
three cases. At three pixels outside the disk, early-stage linear RGB changes
from (0.169,0.044,0.027), to (0.349,0.224,0.207), to (0.599,0.474,0.457).
The deposited RGB contribution is identical, approximately (0.149,0.024,0.007),
but becomes proportionally less chromatic as neutral background rises. This
confirms dilution in the early additive stage for these synthetic conditions.

The test uses a flat background and illustrative effects parameters. It does
not include actual RAW flare, a real sensor's unknown clipped brightness, film
tone or color processing, and cannot establish a calibrated 800T response.
The real V3 stage comparison independently shows both bright pre-existing
flare and reduced red separation downstream. Their combined contribution is
supported; attribution of the exact amount to each mechanism remains open.
Report: `test-outputs/800t-background-size-audit-20261202/report.json`.

### Bright-Receiver Response Experiment

An opt-in experiment (`DFEE_RESEARCH_HALATION_BRIGHT_RESPONSE=1`) increases
only the red component of the early returned-light deposit, smoothly by up to
2x as receiver luminance rises from 0.12 to 0.60. Source, spread and original
pixels are unchanged before the additive deposit. These thresholds and gain
are authored test values, not measured film-layer responses; this is a local
gain experiment, not independent film-record development. The switch has no
effect without the existing early-halation research mode.

Rendered the V3 look with the same grain and bloom as the previous finished
previews: `test-outputs/800t-bright-response-lamp-20261203/`,
`test-outputs/800t-bright-response-canopy-20261203/`, and
`test-outputs/800t-bright-response-sign-20261203/`. Visually, the streetlamp
has a somewhat redder fringe but remains largely pale; the canopy lights also
change. The candidate does not achieve the desired selective improvement and
is held. Mean absolute JPEG code differences against the previous combined
renders are 0.058, 0.160 and 0.023 respectively; values are comparison-only,
not perceptual scores. Changes above five code values occur at 2296, 2816 and
417 pixels respectively. Pixel differences include JPEG encoding effects.

No stock or app default changed. Further work must test a genuinely separate
film-response treatment of returned exposure, assess highlight clipping and
use the same working lights and additional bright, non-emissive controls.
Do not increase this authored gain and call it a stock calibration.

### Multiscale Scatter Experiment

`DFEE_RESEARCH_HALATION_MULTISCALE=1` replaces 35% of the existing wide
Gaussian source blur with a normalized Gaussian at twice its sigma. Tight
scatter, source selection, color, strength and bloom remain unchanged. This
standard multiscale comparison is not a reconstruction of Dehancer's
undisclosed algorithm and is only active in the existing early research path.

Finished V3 previews: `test-outputs/800t-multiscale-lamp-20261203/`,
`test-outputs/800t-multiscale-canopy-20261203/` and
`test-outputs/800t-multiscale-sign-20261203/`. The lamp fringe remains mostly
pale; the response does not solve the requested appearance. Against prior
finished renders, 14,142 lamp pixels, 48,104 canopy pixels and 5,634 sign
pixels change by over five 8-bit JPEG code values in at least one channel.
Compression and downstream processing contribute to these counts. The
experiment changes the working canopy and is held, not an app default. The
stage comparisons were checked; no isolated scatter-field image was captured.
This tests one blur mixture, not all possible multiscale distributions.

### Soft Contrast Experiment, 2026-12-03

`DFEE_RESEARCH_HALATION_SOFT_CONTRAST=1` uses the existing emission-background
comparison to scale the luminance source smoothly between 25% and 100%.
This is an authored test, not measured film behavior; the nonzero floor avoids
a hard veto but large or extended lights can still lose contribution. The
previous 4x source gain, tight scatter, fine-shadow grain and bloom are fixed.

Finished candidate previews are under
`test-outputs/800t-soft-contrast-{waterfront,flower,canopy,lamp,sign}-20261203/`.
Matched strong-halo controls for waterfront, flower and lamp are in
`test-outputs/800t-strong-fine-{waterfront,flower,lamp}-20261203/`; canopy and
sign controls are `800t-grain-fine-{canopy,sign}-20261203/`. The waterfront
wash decreases in places but remains visible. Sample canopy final JPEG RGB at
(448,155) is unchanged at (125,62,73), but lamp (710,35) changes from
(207,185,164) to (193,181,159), reducing its already-pale red fringe. JPEG
samples are indicative, not a rigorous perceptual metric. Hold this candidate:
it does not preserve the large-lamp anchor and is not an app default. Further
tests need controls for source area, extended highlights and bright surfaces;
avoid claiming that contrast is equivalent to light-source identity.

The tight prototype was rendered at 1024 long edge, with grain and bloom off,
against a halation-off comparison for each scene. Inputs are the existing RAWs.

- `DSC_0108.NEF`: night building and illuminated lettering. The prototype
  creates a compact orange-red surround around the sign; the source is an
  extended shape, so it does not establish circular point-light behavior.
  Outputs: `test-outputs/800t-halation-small-lights-car-20261202/`.
- `P1031589.RW2`: backlit portrait against clustered fair lights. Useful for
  assessing spill around nearby foreground edges, not isolated lamps.
  Outputs: `test-outputs/800t-halation-small-lights-p1031589-20261202/`.
- `P1031603.RW2`: a daylight interior, discovered after rendering. Retained
  as a bright-window control, not counted as a night or point-light test.
  Outputs: `test-outputs/800t-halation-small-lights-p1031603-20261202/`.

No conclusion about saturated circular halos around isolated small lamps can
be drawn from this batch. Additional identified night RAWs and full-size
preview/export comparisons are needed. An attempted cleanup of regenerable
diagnostic maps was blocked by the execution environment; the maps remain.

## Additional Night RAWs

Three new images were rendered at a 1024-pixel long edge, with the tighter
source-gain prototype and an otherwise identical halation-off comparison.
Grain and bloom are disabled in this audit.

- `0481027099.dng` (ice rink): compact warm/red fringes appear around hanging
  lamps. `test-outputs/800t-night-0481027099-20261202/`.
- `DSC_4339.NEF` (canopy lights): multiple bright lamps acquire small reddish
  surrounds. Existing starburst features also become warmer; whether that is
  an acceptable interaction needs closer inspection at higher resolution.
  `test-outputs/800t-night-dsc4339-20261202/`.
- `8153398483.cr3` (highway at dusk): small headlights acquire relatively
  faint halos at this overview scale. The result does not establish that
  smaller sources will produce the strong saturated rings sought in the brief.
  `test-outputs/800t-night-8153398483-20261202/`.

Each directory contains `halation_zero.png`, `stock_default.png` and a report.
The runs demonstrate that these inputs decode and render; they do not validate
full-resolution exports or calibrate the effect against matched film exposures.
