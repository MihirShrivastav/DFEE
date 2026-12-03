# Kodachrome 64: FilmLab Review 01

## Goal

Build the Kodachrome 64 look in FilmLab's existing renderer: dense but
distinguishable colors, exposure-dependent hue and saturation, positive-film
contrast with graded shadows and controlled highlights, and fine texture. This
is an authored photographic approximation, not measured K-14 chemistry. The
separate scene-to-film research profiles are references, not app defaults.

## Work Checklist

- [x] Trace matching bright and colored samples through exposure, tone and color.
- [ ] Compare existing clipping with established gamut-mapping methods and assess shared-renderer risks.
- [ ] Develop and review the K64 toe, midtone contrast and highlight shoulder.
- [ ] Develop exposure-dependent color families, density and compression.
- [ ] Review fine grain and image crispness independently of color and tone.
- [ ] Compare multiple photographs and exposures against the K64 character guide and film references.
- [ ] Run focused regressions and decide whether the candidate is ready for the app.

Keep the existing stock and other profiles unchanged until the photographic and
compatibility review supports promotion. Research output stays within the guarded
storage budget; numerical measurements do not replace visual review.

## Input And Tone Finding

The desktop defaults to `rendered_input=80`. Its Adobe-developed RAW is marked
`developed_raw` and takes the rendered-input branch, where the stock tone
contribution becomes `1 - 0.80 * 0.70 = 0.44`. Consequently the profile's
`raw_baseline_strength=0.82` is not the effective setting on this path. The
rendered-input control also changes pre-film normalization; comparing 80 to 0
is therefore not a tone-only ablation. TIFF and other inputs must not be
silently changed when authoring a stock response.

With 0 rather than 80 on beach, garden and portrait, the current profile
becomes markedly harder, with blocked dark fabric/hair and brighter highlights.
Do not equate applying more of this curve with improving Kodachrome.

## Combined First Candidate

`k64_body_palette_v1` is a research-only scratch profile using existing
renderer features. It changes gamma 1.38 to 1.52, toe hardness 1.05 to 0.82,
shoulder hardness 0.92 to 0.85, saturation boost 1.20 to 1.28, red/orange
compression 0.22 to 0.15, red gain 0.09 to 0.14, green gain -0.05 to -0.02,
blue gain 0.08 to 0.12 and compression crosstalk 0.40 to 0.30. These are
authored trial values, not measured film data. Grain, halation and bloom are
off in these comparisons; the shipping profile has not been changed.

- Beach: the red/orange flower and blue water retain substantial color; the
  effect is visible but does not by itself prove K64 fidelity.
- Garden: color is richer, but dark clothing and foliage still need close
  shadow separation review. Warm hair and skin are treated as colors, not
  detected or corrected as subjects.
- Portrait: red/pink and warm colors intensify. The full-strength old curve
  produces much more blocked hair and clothing than the default; it is not an
  acceptable shortcut to the desired look.
- Garden +1: pale flowers and bright face lose separation in both the candidate
  and the current stock. This is not proof of sensor saturation.

The subsequent float trace on the current profile identifies an additional
processing limitation: at +1 EV the 1024-edge developed input has 479 red
samples at or above 1.0; after pre-film normalization it has 187,712, and
after tone 173,034. The color stage then returns bounded RGB with a maximum of
1.0, using a per-channel gamut-clamp/re-entry path for out-of-range values.
At 0 EV the input, tone and color counts are 479, 24,524 and 0 respectively.
Counts describe whole images, not corresponding individual samples, and do not
prove each white-looking pixel lost recoverable detail. They do show that a
large number of bright channels reach the bounded color stage at +1 EV. The
perceptual tone curve uses luma scaling, so saturated channels can exceed 1.0
even when luminance was shouldered. Need a controlled matched-sample test of
this gamut transition before deciding whether an existing gamut-mapping method
is appropriate; do not invent highlights or apply blanket desaturation.

Research check: the [ACES 1.3 reference gamut compression](https://docs.acescentral.com/rgc/overview/)
uses RGB-ratio compression to address out-of-gamut ACES/AP1 working values;
it is not automatically a display-sRGB solution or a drop-in for this renderer.
[ACES 2 output gamut compression](https://docs.acescentral.com/system-components/output-transforms/technical-details/gamut-compression/)
is part of a larger display rendering transform and perceptual color space.
Neither is approved for insertion into the existing FilmLab path on this evidence.
First measure individual float samples and compare the existing film output to
a controlled established color-management reference; retain the existing stock
and other profiles until the effect and tradeoffs are clear.

## Matched-Pixel Follow-Up

The guarded `k64-pixel-trace-1201` run uses the current stock on
`P1011077.RW2` at +1 EV, at a 1024-pixel long edge. It retains matching
coordinates at every stage; the values are linear RGB, not sRGB display codes.
These are individual samples, not a statistical or matched-film comparison:

| Sample (x, y) | Source | Tone | Color | Density |
| --- | --- | --- | --- | --- |
| Bright flower (890, 197) | 0.993, 0.959, 0.854 | 0.977, 0.967, 0.938 | 0.974, 0.966, 0.955 | 0.966, 0.958, 0.947 |
| Warm face (572, 204) | 0.487, 0.204, 0.118 | 1.080, 0.452, 0.262 | 0.977, 0.475, 0.306 | 0.689, 0.303, 0.180 |
| Orange flower (470, 415) | 0.321, 0.218, 0.000 | 0.714, 0.484, 0.000 | 0.708, 0.484, 0.018 | 0.376, 0.229, 0.000 |

The bright flower is already near the input ceiling; the trace cannot establish
what detail existed in the original scene. The face sample exceeds the red
channel limit after tone, but the color stage includes both creative adjustments
and gamut re-entry, so the stage-to-stage difference alone does not isolate
clipping's contribution. The orange sample shows that the later density stage
also substantially changes color brightness. A controlled neutral/colored ramp
and an ablation around the clamp remain necessary before changing the shared
renderer. Do not compensate for these distinct stages with an indiscriminate
boost or claim the source's missing highlights can be reconstructed.

## Synthetic Boundary Audit

The research-only `--color-boundary-audit` command runs neutral, warm, red,
blue and yellow linear-RGB ramps through the actual color-response stage with
its creative color adjustments and coupling disabled. At a scale of 1.1, the
warm sample `[1.10, 0.462, 0.264]` becomes approximately `[1, 0.462, 0.264]`;
the neutral `[1.1, 1.1, 1.1]` becomes white, as does `[1.5, 1.5, 1.5]`.
In-gamut samples remain effectively unchanged. This confirms independent
channel clipping changes out-of-range ratios, and neutral detail above display
white cannot be preserved by chroma compression alone. The diagnostic includes
checks for these current behaviors; those checks document the existing stage,
not an endorsement of it as the desired final behavior.

The [W3C CSS Color 4 gamut-mapping discussion](https://www.w3.org/TR/css-color/#gamut-mapping)
describes constant-hue chroma reduction for individual colors, but explicitly
distinguishes photographic rendering, where preserving neighboring-pixel
relationships may require different mapping. The [ACES output transform](https://docs.acescentral.com/system-components/output-transforms/technical-details/gamut-compression/)
also combines tone, chroma and gamut handling in a defined color pipeline.
Neither is a validated drop-in for FilmLab's developed linear-sRGB stage. No
shared renderer change is justified by this ramp alone; compare an established
photographic output transform and its computational and compatibility costs.

Additional candidate review: `1959333264.arw` at 0 EV shows richer orange-red
brick and clearer blue window frames in the candidate than in the current stock.
The darker roof areas are also deeper, so shadow separation needs further work.
This is a qualitative review, not proof of a calibrated K64 match. Files:
`test-outputs/k64-newscene-control-1201/stages/v2/40_final.jpg` and
`test-outputs/k64-newscene-candidate-1201/stages/v2/40_final.jpg`.

## Second Tone And Palette Candidate

The research-only `k64_body_palette_v2` retains the first candidate's hue gains
and compression. It changes gamma from 1.52 to 1.42, toe hardness from 0.82 to
0.65, shoulder hardness from 0.85 to 0.72, highlight desaturation from 0.32
to 0.24, and density strength from 0.88 to 0.78. These are authored comparison
parameters, not measured Kodachrome characteristics. Grain and light effects
remain disabled so the tone and color changes can be evaluated separately.

- Beach at 0 EV: saturated orange-red flower and deep blue water remain
  distinct, with a strong contrasty appearance; this is a qualitative target,
  not a matched Kodachrome exposure.
- Architecture at 0 EV: red-orange brick and blue frames remain clearly
  differentiated. The roof remains dark, so the combined change does not
  establish that shadow separation is solved.
- Portrait at 0 EV: red/magenta fabric remains vivid and warm colors are
  strong; dark fabric and hair need more separation assessment at full scale.
- Garden at +1 EV: bright flowers and the face still look overly bright, so
  the second profile-level attempt does not resolve the highlight problem.

Decision: do not promote either candidate to the app. Because multiple changes
were made together, the difference cannot be attributed to any one parameter.
Reassess exposure placement and the bounded color stage with an established
photographic reference before another highlight-oriented profile attempt.
Keep stock look development distinct from technical gamut mapping; neither
should fabricate clipped input detail.

Candidate stage outputs are retained under `test-outputs/k64-v2-beach-1201`,
`k64-v2-architecture-1201`, `k64-v2-portrait-1201`, and
`k64-v2-garden-plus-1201`; each guarded run includes its exact command.

## Input Headroom And Exposure Ownership

The original `P1011077.RW2` was also decoded by the existing technical input
adapter at 1024 by 682, with no highlight reconstruction. At proxy coordinate
`(890,197)`, the camera RGB is approximately `[0.360, 0.669, 0.264]`, and the
adapter's per-channel processing-ceiling fractions are all zero. At `(572,204)`
the corresponding figures are `[0.065, 0.090, 0.040]` and zero. This evidence
does not prove physical sensor headroom: decoder ceilings are not sensor
saturation, the reduction averages an area, and exact correspondence between
the two decoders' resampling has not been verified. Technical camera RGB and
developed linear-sRGB have different normalization and color spaces, so their
numbers must not be compared as equivalent luminance values.

Four current-stock previews used the same developed RAW and profile:
film/output EV of 0/0, +1/0, 0/+1, and +1/-1. Grain, bloom and halation were
off. `DFEE_RESEARCH_OUTPUT_EV` sets the normal post-film exposure field in the
research harness only. The 0/0 and 0/+1 traces have identical measured
baseline, tone and color samples; the +1/0 and +1/-1 traces also agree through
those stages. This supports separate ownership at those stages, but does not
prove byte-identical full frames or that final post-film operations are linear.

At flower coordinate `(890,197)`, film 0 EV gives baseline RGB
`[0.968, 0.959, 0.929]` and tone RGB `[0.986, 0.977, 0.947]`. Film +1 EV gives
baseline `[1.936, 1.917, 1.859]` and tone `[0.977, 0.967, 0.938]`. Thus the
measured tone output is slightly darker despite a brighter tone-stage input.
This is a cross-control observation, not proof that the underlying fixed curve
is non-monotonic. The rendered-input path changes positive-exposure headroom
handling and the effective tone blend, so those changes must be isolated from
the fixed-curve response before claiming causation. At face coordinate
`(572,204)`, tone red changes from 0.525 at 0 EV to 1.080 at +1 EV, reaching
the subsequent out-of-range color path.

The next controlled test must hold the stock curve and source constant and
separately measure the positive-exposure tone-blend weighting and pre-film
highlight neutralization. Check continuity around 0 EV, monotonic behavior of
the complete exposure control on fixed neutral and colored samples, and color
stage behavior; do not compensate with another stock-only curve edit. The four
guarded runs are `test-outputs/k64-ownership-{base,film-plus,output-plus,
film-plus-output-minus}-1201`; their output EV values, in that order, are
0, 0, +1 and -1. Technical proxy: `k64-garden-technical-v2-1201`.

## Controlled Positive-Exposure Ablation

The research-only `--exposure-path-audit` calls the existing pre-film and tone
functions on fixed neutral, warm and bright inputs. It independently toggles
pre-film headroom preservation and positive-exposure tone weighting. The
authored K64 curve and 0.44 tone blend are supplied directly; this is not a
substitute for inspecting the resolved plan for every input and stock. For the
bright flower sample the synthetic audit reproduces the matching real render's
baseline and tone values at 0 and +1 EV to the precision shown here.

At +1 EV, without pre-film headroom preservation, the normalized sample is
`[1,1,1]`: it has already been neutralized and clamped. With headroom
preservation, normalization instead produces `[1.936,1.917,1.859]`. Feeding
that same preserved value to the tone function gives `[1.470,1.456,1.412]`
with the positive-exposure tone weight disabled, and `[0.977,0.967,0.938]`
with it enabled. Thus disabling the weight alone moves the problem downstream
to the bounded color stage; it is not a correction.

With both positive-exposure behaviors enabled, the bright sample's tone-stage
red channel is approximately 0.986, 1.025, 1.075, 1.079, 1.027, 0.977 at
film EV 0, 0.1, 0.25, 0.5, 0.75, 1.0 respectively. The source and fixed
curve are unchanged. The full control response is therefore non-monotonic for
this sample: the exposure-dependent change in blend strength dominates the
increase in exposure above the peak. This demonstrates a specific interaction,
not that the underlying characteristic curve is itself non-monotonic or that
every stock and pixel behaves the same way.

Next, evaluate a consistent treatment of the developed-input tone blend and
output range over the whole exposure sweep, with a fixed rendering contract.
Compare established methods and existing implementation capabilities, test
neutral and colored ramps and normal-exposure regressions, then review actual
photographs. A solution must retain headroom, avoid this reversal and avoid
shifting the entire established stock appearance without review. No app
behavior has been changed. Report: `test-outputs/k64-exposure-path-audit-1201/report.json`.

## Shoulder Join And Fixed-Strength Check

The original authored K64 curve has a second, independent defect. Its linear
join height is `0.4586 + (1.38 / 5.8) * 2.85`, approximately 1.137, while its
authored maximum is 0.985. The existing curve implementation clamps the linear
branch but begins the exponential shoulder near 0.985. Consequently the curve
can jump downward at the join. The fixed-strength audit confirms a decrease in
the bright-flower tone output as exposure crosses this region. This is a curve
parameter/implementation compatibility issue, not evidence that real K64
responds this way.

The same audit tests an authored shoulder onset of 2.0 stops with the unchanged
curve implementation. With a fixed full-strength response, the flower sample's
tone red rises from 0.958 at 0 EV to 0.977 at +1 EV. This removes the join
problem for this sample. However, with the current 0.44-to-1.0 exposure-varying
blend, it still rises above 1 and later falls; changing the shoulder does not
solve the blend problem. Fixed full-strength tone also changes the normal 0 EV
render, and a warm colored sample still has a channel above 1 at +1 EV. These
results do not justify applying either adjustment across all stocks.

For photographic context, the research-only `k64_body_palette_v3` uses the
v2 candidate plus the 2.0-stop shoulder onset. The 0 EV beach keeps a strong
blue/red palette, but the +1 EV garden still has very bright pale flowers and
facial highlights. Neither image establishes the final K64 look. The candidate
is not promoted. The next step is an independently evaluated, consistent
developed-input exposure/output treatment and a stock-curve validity audit;
avoid a stock-wide curve change disguised as a general exposure fix.

Evidence: `test-outputs/k64-shoulder-join-audit-1201/report.json`,
`test-outputs/k64-v3-beach-1201`, and `test-outputs/k64-v3-garden-plus-1201`.

## K64 Join Correction, 2026-12-02

Changed the K64 profile's shoulder onset from 2.85 to 2.0 stops so its
characteristic curve joins below its authored white limit. The native curve
test now loads the actual K64 profile and checks monotonicity across the
join, including in release builds. This changes the K64 stock response and
can alter existing saved K64 edits; it is not a new K64 calibration.

A shared automatic correction was evaluated and removed: it changed the
existing Velvia bright reference beyond the session suite's allowed drift
(maximum 10, mean 1.063). Other profiles may also have invalid joins and need
a compatibility audit before any shared correction. After narrowing the change
to K64, the native core and session suites pass (session goldens 21/24
bit-exact under existing tolerances).

The corrected K64 garden +1 render (`test-outputs/k64-profile-join-fix-1202`)
still has overly bright pale flowers and skin. The positive-exposure tone blend
and per-channel output clipping are unchanged, so the complete highlight issue
is **not fixed**. Do not describe this curve repair as solving the exposure
problem or rebaseline the existing references to conceal regressions.

## Full-Strength Tone Comparison

A temporary stage-dump-only experiment set the developed-input stock tone
strength to 1.0 without changing the input placement. On the garden photo the
0 EV image crushed dark clothing and foliage, while the +1 EV image still had
blown-looking highlights. The experiment does not support replacing the
existing blend with full stock tone. Its temporary engine hook was removed;
outputs are retained at `test-outputs/k64-full-tone-{base,plus}-1202`.

## K64 Highlight Balance, 2026-12-02

The same developed RAW and +1 EV pre-film values were compared under K64 and
Superia. The first substantial difference occurred in stock tone: for the
garden's bright-flower sample, K64's tone red was 0.977 versus Superia's 0.866;
for the face sample it was 1.080 versus 0.904. The shared exposure path and
color clipping remain relevant, but K64's authored tone response is a major
contributor to the observed blowout.

The `k64_highlight_balance_v1` trial kept K64's color parameters and changed
the curve's authored latitude from 5.8 to 7.4 and shoulder onset from 2.0 to
1.8. These are renderer parameters, not measured film exposure latitude.
Compared at 0 and +1 EV on garden, beach and portrait, the trial preserves
more blue sky and facial modeling at +1 without the earlier loss of highlight
detail. An additional architecture +1 scene retains more cloud structure;
garden -1 remains dark with visible gradation. Normal-exposure contrast is
somewhat gentler; these comparisons are not matched-film measurements.

The two values have been applied to the K64 stock only. Existing K64 edits
therefore change appearance. Native core and session suites passed, with 21/24
session golden previews bit-exact under existing tolerances; optional RAW/TIFF
test fixtures were unavailable. The shared exposure-dependent blend and
per-channel clipping are not repaired by this profile adjustment. Further
preview/export and photographic review are required before claiming complete
K64 calibration or generally correct +1 behavior.

## Color-Stage Gamut Trace

At +1 EV with the revised K64 profile, opt-in `DFEE_RESEARCH_GAMUT_TRACE=1`
records four fixed sample coordinates and counts the actual pre-clamp color
stage values. The garden preview had 82,234 of 698,368 pixels with at least
one channel above 1 and 57,098 with a channel below 0. The beach preview had
147,223 of 786,432 above 1 and 6,010 below 0. Counts use exact boundaries,
so tiny floating-point excursions are included; a pixel may meet both
conditions. They do not establish how many pixels become white, how much
detail is lost, or whether an excursion was caused by the tone or color
adjustment. Both clipping directions can alter channel ratios.

The four selected garden samples, including `(890,197)` on a pale flower and
`(572,204)` on the face, did not trigger this clamp: their pre-clamp RGB was
approximately `[0.886,0.872,0.846]` and `[0.931,0.423,0.262]` respectively.
Their white-looking or pale appearance cannot be attributed to this particular
clamp based on those samples. Technical input ceiling flags at those
coordinates were zero, but sensor saturation and exact cross-decoder sample
alignment remain uncertain. Trace-enabled and earlier trace-disabled garden
final JPEGs had identical SHA-256 hashes. Session tests passed.

Evidence is retained in `test-outputs/k64-gamut-types-{garden,beach}-1202`.
Before changing rendering, inspect the magnitude and locations of above-range
values and determine which differences survive or disappear in the final
image; counts alone are not a visual quality metric.

### Magnitude And Location

The trace was extended with high-channel thresholds and a 4-by-4 spatial
summary. In the garden, 76,626 of 698,368 pixels exceed 1.01 and 39,876
exceed 1.10. In the beach image, 137,394 of 786,432 exceed 1.01 and 67,589
exceed 1.10. These are per-pixel maximum-channel counts in the proxy at +1 EV,
not counts of white output pixels or a measure of lost scene information.

In the beach image the largest concentrations occur in the sky. One selected
maximum at `(553,32)` enters gamut re-entry as approximately
`[0.367,0.697,1.179]`, and the color stage returns `[0.379,0.699,0.947]`
after its additional coupling. The final JPEG is blue `[148,190,212]`; it is
not white. The comparable 0 EV final JPEG is `[86,139,181]`. Those JPEGs have
different film exposures and downstream processing, so the difference cannot
be assigned to the clamp alone.

The garden's high-value concentrations include the foreground and flowers.
At `(88,391)` the pre-clamp value is `[1.439,0.492,0.287]`, and the color
stage returns `[0.974,0.499,0.307]` after re-entry and coupling. This shows
significant red-channel range reduction, not proof that a different mapping
would be a better photograph. A controlled established gamut-mapping
comparison is required to evaluate hue, chroma, neighboring-pixel detail,
performance and impacts on other stocks. Trace-enabled and earlier
trace-disabled beach JPEGs are byte-identical. Session tests passed.
Reports: `test-outputs/k64-gamut-location-{garden,beach}-1202`.

## Additional Normal-Exposure Look Review

Rendered four additional photographs using the current K64 profile at 0 film
EV in the existing developed-RAW pipeline, comparing the pre-film `10_baseline`
and final `40_final` previews. Grain, bloom and halation were disabled; these
are 1024-edge previews, not full-resolution or matched film exposures.

- Red car (`0905196799.nef`): red paint shifts from pinker bright red toward
  a denser, warmer red. Chrome stays distinct and the sunny body reads with
  strong contrast, but some paint variation appears less obvious and dark
  foliage/underbody are close to black. Much of the shadow depth is already
  present in the pre-film input.
- Flowers (`8194916651.nef`): pink petals become deeper and warmer, with yellow
  centers still distinct from red. Greens are dense and varied, though some
  dark foliage loses separation. The change suggests hue/density interaction;
  a photograph alone cannot isolate or quantify color compression.
- Lighthouse (`0992086920.nef`): the sky and sea become darker, cooler and
  more saturated than the pre-film view. The pale lighthouse keeps visible
  structure, but grass and foreground shadows are heavy. This input is already
  dark; the result should not be treated as a universal K64 blue response.
- Night fair (`P1031566.RW2`): orange/yellow lights remain distinct from
  magenta; the image has deep blacks and saturated colors. Several bright
  lights are already white in the pre-film view, so it is unsuitable for
  assessing recovered highlight detail or a daylight film's calibrated palette.

The results have substantial color and contrast rather than a washed-out
appearance, but no direct matched K64 film exposure is available. Strong red
paint alone does not establish accurate K64 hue or compression; bright and
shadowed gradients need controlled tests. Screen previews cannot validate the
stock's fine grain or sharpness. Kodak's technical sheet describes fine grain,
high sharpness and natural subtle colors, not a universal RGB palette or
fixed scan appearance. No profile change was made during this review.

## Exposure And Film-Look Review

Reviewed the revised K64 profile on the same developed inputs at fixed settings;
grain, bloom and halation were disabled. The reference is photographic
appearance, not pixel matching to differently exposed film scans. Kodak's
[E-88 bulletin](https://125px.com/docs/film/kodak/e88-1998_01.pdf) describes
K64 as a daylight transparency film with very fine grain, high sharpness and
natural subtle colors. A photographer's [slide digitization discussion](https://www.35mmc.com/21/12/2020/kodachrome-64-digitising-for-the-look-by-david-hume/)
illustrates why lighting, scan and display affect comparisons. Neither source
measures these scenes or establishes exact exposure-dependent hue targets.

| Scene | Review of revised response | Remaining concern |
| --- | --- | --- |
| Beach, 0 / +1 EV | Red-orange petals remain distinct from yellow; blue water remains blue. The +1 sky retains more color than the previous stock curve. | Sky is noticeably pale at +1; measured blue-channel clipping is real, but its visible contribution has not been isolated. |
| Garden, -1 / 0 / +1 EV | Warm flowers, green foliage and warm hair remain distinct; +1 retains more facial modeling than the previous curve. | Bright foreground flowers still look very pale at +1; at -1 hair and dark clothing lose separation. Input focus and brightness contribute. |
| Studio portrait, 0 / +1 EV | Rich red background and magenta fabric remain differentiated; facial modeling at +1 improves over the previous curve. | Skin and hands remain bright and the overall response is contrasty. This single portrait cannot establish correct K64 skin behavior. |
| Architecture, +1 EV | Blue frames and orange-red brick remain distinct, and the sky retains more blue than the earlier K64 render. | Bright cloud detail and deep roof shadows remain difficult; no same-scene slide is available. |

Decision: the revised profile is a practical improvement over the prior
blowout, not a validated reproduction or a reason to force every highlight away
from white. Preserve its current curve during the separate controlled gamut
comparison. A future look review should include grain and full-resolution
output; these previews alone do not establish a finished stock.

Comparisons use FilmLab exposure, not matched camera/film brackets. Candidate
outputs are `test-outputs/k64-body-{beach,garden,portrait}-1201/` and the
garden -1/+1 runs are `test-outputs/k64-body-garden-{minus,plus}-1201/`.
Current-stock controls are `test-outputs/k64-audit-*-default-1201/` and
`test-outputs/k64-default-garden-plus-1201/`. The research-only
`DFEE_RESEARCH_RENDERED_INPUT` setting enables the 0-versus-80 comparison.

Next trace matching bright samples through tone and gamut handling, evaluate
existing gamut-mapping approaches, and review a second tonal candidate and additional photographs
against the [K64 character guide](../scene-to-film/kodachrome64-color-character-guide.md)
before deciding on profile values or grain. Kodak's [E-88 technical bulletin](https://125px.com/docs/film/kodak/e88-2005_09.pdf)
describes fine grain, high sharpness and natural subtle colors; it is not an RGB LUT.

## K64 Color Response Trials

Reviewed the normal-exposure car through the recorded stages. The paint is
bright red after tone and color, becomes denser at `31_density`, and looks
warmer/oranger after `33_compression`. That stage combines chroma compression
and hue-family neighbor lean, so its JPEG alone does not isolate the cause.

Two scratch-only variants used existing profile controls and kept the revised
K64 tone curve unchanged:

- `k64_palette_separation_v1`: compression crosstalk 0.40 to 0.18; density,
  saturation and other settings unchanged. On car, flowers, beach and portrait
  the result is visually close to the current stock. Mean absolute encoded RGB
  differences across the whole images were 0.36, 0.49, 0.50 and 1.45 levels
  out of 255 respectively; these are not measures of hue accuracy.
- `k64_palette_depth_v2`: crosstalk 0.18, density 0.88 to 0.70 and red-family
  chroma gain 0.09 to 0.14. On car, flowers and portrait reds appear a little
  brighter, but the change does not demonstrate improved K64 fidelity and
  reduced density may weaken the intended deep-color character.

The depth v2 candidate was selected after user review and promoted to the K64
profile. Additional visual checks covered the beach, lighthouse and night fair
at normal exposure and the garden at +1 EV. The beach retains distinct red,
yellow and blue areas; the lighthouse remains dark and contrasty; and the fair
retains very saturated artificial lights. The +1 garden still has clipped
bright flowers, but the color change did not visibly reintroduce the earlier
overall exposure blowout. These are visual observations, not matched-film
validation. Existing K64 edits will adopt the new profile values.

These authored values are not measured K64
film data, and no matched scene/slide reference has been established. The
[Kodak K64 bulletin](https://125px.com/docs/film/kodak/e88-2005_09.pdf)
supports fine grain, sharpness and natural subtle colors but does not prescribe
these RGB adjustments. Evaluate hue, chroma and density across controlled
color/exposure ramps and additional identified film examples before deciding
whether a specific hue shift is an improvement. Outputs are under
`test-outputs/k64-palette-separation-{car,flowers,beach,portrait}-1202` and
`test-outputs/k64-palette-depth-{car,flowers,portrait}-1202`.
