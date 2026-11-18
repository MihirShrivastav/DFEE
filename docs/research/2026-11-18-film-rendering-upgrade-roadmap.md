# Film Rendering Upgrade: RAW-First Review

Date: 2026-11-18. Branch: `scene-analysis-v2`. Status: research and proposed implementation roadmap; no rendering or decode behavior changed by this document.

## Recommendation

Build an opt-in scene-linear RAW pipeline with a coupled exposure-to-density core, then produce a positive image through an explicit scan or print model. Preserve the existing developed-RAW/TIFF pipeline as a separately versioned appearance path. Start with a compact calibrated RGB/effective-layer approximation, evaluated against an offline reference; do not start with a full-resolution spectral or reaction-diffusion solver.

Better scene analysis should help interpret inputs, support optional metering, preserve local exposure/source evidence, and validate results. It should not make the stock change its chemistry when the frame's color histogram changes. Most material behavior must follow local exposure and material/process settings, not global scene labels.

## What The Current System Actually Does

Verified against the current checkout, not historical descriptions:

| Area | Current behavior | Limitation for a chemistry-oriented upgrade |
| --- | --- | --- |
| Default RAW input | `raw_decode.cpp::decode_developed_raw` uses `dcp::develop_raw_file` and receives bounded, encoded sRGB. | Film sees an already developed image. Removing the encoding does not remove its tone/color rendering. |
| RAW developer | `dcp_developer.cpp::develop` applies camera/profile conversion, bounded ProPhoto channels, exposure ramp, look tables, tone curve and final bounded sRGB encoding. | Turning off Adobe Color alone does not create a scene-linear path: tone and clipping still remain. |
| Tone | `renderer.cpp::apply_film_tone_response` evaluates one curve against log luminance and scales RGB to preserve chromatic ratios. | Different emulsion records do not independently build density through this curve. |
| Curve units | `characteristic_curve.hpp` explicitly defines `d_min` and `d_max` as perceptual rendered floors/ceilings; `curve_eval` returns [0,1] tone. | Despite the names, these are not measured optical densities. Existing profile numbers cannot simply become density curves. |
| Dye contamination | `renderer.cpp` adds fixed RGB cross-channel terms after tone, clamping each channel to [0,1]. | A creative crosstalk approximation, not exposure-dependent development inhibition or spectral dye absorption. |
| Density | `apply_subtractive_density` reduces OKLab lightness with chroma-dependent strength. | Produces a useful appearance, but is not additive optical density or light transmission through dye. |
| Compression | `apply_color_compression` applies a chroma shoulder and selected hue leans in OKLCh. Other color stages also change chroma. | Several overlapping controls can produce the look without a single identifiable material cause. |
| Print | `apply_print_finish` applies a perceptual tone delta plus color adjustments to a viewable image. | Does not expose print material through negative transmittance. |
| Halation | Builds a pre-curve exposure-source proxy, then composites glow over the developed film result. | Source measurement is already useful; composition is still an approximation to secondary emulsion exposure. |
| Grain | Coordinate-addressable, bounded/tiled synthesis, applied to the rendered film image before print. | Good performance infrastructure to retain; not yet dye-density fluctuations propagated through the output model. |

These stages are not useless or intrinsically bad. They are appearance operators. The problem is treating their names as evidence of a physically identified material model, or stacking new density behavior on top of them without retiring duplicated effects.

## Physical Effects And Modeling Consequences

### Exposure Is The Input, Density Is An Intermediate

The conceptual layer exposure is `H_k(x) = integral E(x, wavelength, time) * S_k(wavelength) d_wavelength d_time`. Exposure plus processing produces a dye/silver image. Optical density is `D = -log10(T)`, where T is transmittance; it is not display brightness. Kodak distinguishes characteristic, spectral-sensitivity and spectral-dye-density curves in its [reference guide](https://www.kodak.com/content/products-brochures/Film/kodak-essential-reference-guide-for-filmmakers.pdf).

For an approximate spectral output model, `D_total(wavelength) = D_base(wavelength) + sum(q_k * A_k(wavelength))`, with effective dye amounts q and absorption functions A. A scanner or enlarger sees `10^(-D_total)`, integrated against its illuminant and sensitivities. This additive-density expression is a model approximation; masking and material calibration still need explicit treatment.

Proposed consequences:

- Preserve camera-linear information through a technical camera-to-working-space conversion before artistic looks, display tone mapping, or bounded sRGB conversion.
- Keep reference exposure, virtual Film Exposure and output exposure distinct. Declare the reference; do not infer correct exposure from the median.
- Evaluate per-record exposure-density curves and coupled responses, with declared negative/reversal direction and processing conditions.
- Use separate types/units for optical density and rendered tone. Published log10 exposure coordinates need explicit conversion when the runtime uses log2 stops.
- Do not claim absolute lux-seconds from an ordinary RAW decode; initial layer exposure remains a calibrated relative estimate.

### Color Interaction Is More Than Mixing RGB

Separate three mechanisms: overlapping spectral sensitivity, development interactions between records, and overlapping absorption of formed dyes. They act at different stages. Fuji's [REALA research](https://www.jstage.jst.go.jp/article/photogrst1964/52/1/52_1_41/_article/-char/en) describes a cyan-sensitive fourth layer whose exposure-dependent inhibitor affects another record. Fuji's [reversal interimage study](https://www.imaging.org/common/uploaded%20files/pdfs/Papers/1997/IST-0-4/62.pdf) identifies inhibition during reversal processing. This does not justify a universal RGB crosstalk matrix for all stocks.

Proposed core: a bounded coupled response `q = F(log(H_R), log(H_G), log(H_B), process)` fitted to neutral and colored exposure brackets. Three effective records are a practical approximation, not a claim that every film has only three physical layers. Separate fitted cross-record interactions from the output dye-absorption transform. Enforce smoothness and a measured neutral axis; do not enforce arbitrary monotonicity in every cross-channel derivative.

Color interactions within a pixel must not be confused with spatial mixing between neighboring pixels. Large arbitrary color bleeding is not a justified substitute for interimage behavior.

### Compression Must Depend On Exposure And Output

Saturation should not have one universal response for all hues and exposures. Coupled record curves and dye absorption can change hue, chroma and brightness together. Output limitations then add a separate compression problem.

Recommendation: let the material core produce its calibrated color-volume behavior. Reserve perceptual gamut compression for the output boundary; keep creative saturation as an explicitly separate control. Do not retain every legacy desaturation/compression stage unchanged underneath the new model. A vivid colored light should not be automatically whitened because a global neon-risk statistic is high.

RGB does not uniquely determine the original spectrum. A spectral reconstruction is a hypothesis conditioned on a basis/illumination model, not recovery of the exact light. Colored LEDs, narrow-band emitters and mixed illumination remain stress cases even for a spectral reference generated from RGB.

### Hard Shadows Need Gradation, Not Automatic Softness

Distinguish low exposure inside the shadow from the sharpness of its boundary. The first follows material curves, record balance, granularity and output mapping. The second primarily comes from illumination geometry, with smaller contributions from optics/emulsion spread and adjacency effects. Do not blur every hard shadow or lift every black.

Negative shadows correspond to low negative density near base plus fog; their final black level depends on scan/inversion/print. Raising negative base density is not synonymous with a matte positive image. Reversal output has different density direction and exposure behavior. Kodak publishes different tone/color records for [E100 reversal](https://kodakprofessional.com/sites/default/files/wysiwyg/pro/resources/e4000_ektachrome_100.pdf) and [VISION3 250D negative](https://www.kodak.com/content/products-brochures/Film/VISION3-250D-Technical-Data-EN.pdf); one generic shadow/highlight recipe cannot establish both.

Acceptance examples: neutral shadow wedges, colored cloth in shade, black objects next to bright paint, and direct-sun shadow boundaries. Preserve stock-specific gradation without invented colored blacks, broad halos or edge blur.

### Spatial Effects Belong At Identified Physical Stages

- Halation: approximate secondary exposure from source energy before development, with stock/backing-dependent spread. Reuse the current bounded source infrastructure before introducing new convolution machinery. Do not replace a continuous source map with only 32 component bounding boxes.
- Optical bloom/flare: keep separate from halation; their origin and color response differ. A creative post-render bloom control can remain explicitly nonphysical.
- Grain: investigate density-domain fluctuations, density-dependent variance/correlation, virtual film format and output enlargement. Preserve deterministic coordinates, bounded memory and zoom consistency. Source sensor noise remains a separate input condition.
- Adjacency: consider a small bounded inhibition/diffusion approximation only after pointwise color and tone are validated. A full chemistry PDE solver is not a prerequisite for a useful baseline.

[Newson et al.](https://www.ipol.im/pub/art/2017/192/) provide a stochastic, resolution-independent grain reference. It is a research/comparison candidate, not a decision to copy its implementation or replace our current bounded renderer.

## Responsible Uses Of The New Analysis

| New evidence | Appropriate consumer | Inappropriate shortcut |
| --- | --- | --- |
| Input provenance/domain | Select technical RAW versus developed-image entry path; tag uncertainty and clipping origin. | Treat a Lightroom TIFF or developed sRGB RAW as unmodified scene irradiance. |
| Exposure plane and placed offset | Local effective record exposure and spatial-effect source construction. | Recenter material zones on each image's median. |
| Joint exposure/hue/chroma occupancy | Exposure-conditioned QA, stress reporting, sample weighting for offline calibration; optional metering with an explicit user mode. | Retune stock saturation globally because the frame contains lots of blue. |
| Reliable hues and neutral evidence | Confidence-aware input interpretation and neutral calibration checks. | Force an intentionally warm room or sunset to neutral. |
| Bright components plus continuous source data | Validate peak/energy preservation and bounded spatial processing. | Claim a region is a lamp or sky, or discard tiny sources outside the retained descriptor set. |
| Noise/structure evidence | Warn about weak input evidence and test noise/grain interaction. | Remove material grain from textured areas or fabricate lost shadow signal. |
| Occupied range and tonal flags | Diagnostics, explicit Auto Balanced placement, test stratification. | Change stock chemistry based on composition. |

The existing analysis contract is linear sRGB. A wide-gamut RAW path cannot silently feed differently defined RGB into it. Either convert a clearly tagged analysis proxy to its expected space with clipping provenance, or revise the analyzer's color conversion/contract to accept explicit primaries. Preserve an uncompressed luminance/exposure source for material and highlight consumers. Proxy reduction, numerical floors and reliability thresholds must be validated in the new domain.

## Approaches And Tradeoffs

| Approach | Benefit | Cost/risk | Decision |
| --- | --- | --- | --- |
| Extend the present OKLab appearance stack | Lowest integration cost; preserves current controls and looks. | Still dependent on developed input and overlapping heuristics; difficult to identify chemistry from results. | Retain as compatibility/creative path, not the new RAW foundation. |
| Coupled effective-layer/density core, RGB runtime with offline reference | Explicit exposure dependence, testable stock response, small LUTs and efficient CPU execution. | Needs careful calibration, domain handling and an honest account of spectral ambiguity. | Recommended first production candidate. |
| Spectral reconstruction and spectral film/print at runtime | More explicit illuminant/dye modeling and an inspectable research reference. | Input inverse remains ambiguous; incomplete data, more parameters, compute and memory. | Prototype offline/selectively; benchmark before considering production use. |
| Learned reference-conditioned look model | Can match a reference pipeline when sufficient paired data exist. | Can learn scanner/grading bias; physical interpretability and exposure extrapolation need separate evidence. | Not the first step with our current data/validation gap. |

External comparisons: [spektrafilm](https://github.com/andreavolpato/spektrafilm), formerly agx-emulsion, demonstrates a spectral negative/print/scan research pipeline and LUT tooling. [Filmulator](https://filmulator.org/) explores development-inspired local behavior, particularly a stand-development interpretation; it is not evidence that all stock/process combinations should receive that behavior. [FilmLight Chromogen](https://www.filmlight.ltd.uk/pdf/datasheets/FL-BL-DS-1039-Baselight60.pdf) documents a scene-referred creative model with crosstalk and highlight/color controls, a useful architecture comparison rather than chemical ground truth. Review code/data/output permissions before reusing any external implementation or profile; no such material is imported here.

## Proposed Pipeline

```text
RAW unpack / black and white levels / demosaic
  -> declared white balance and technical camera characterization
  -> scene-linear wide-gamut working image, retaining values above 1
  -> explicit exposure placement and virtual filtration
  -> effective film-record exposures (+ optical spread/secondary exposure)
  -> coupled exposure-to-density development, stock + declared process
  -> density fluctuations / bounded material spatial response
  -> negative scan/inversion OR negative-to-print exposure OR reversal scan
  -> output rendering and gamut mapping
  -> explicit finishing edits and export encoding
```

This is a proposed separation of responsibilities, not a claim to resolve the ordering of every microscopic chemical event. In particular, grain and development coupling may need a combined calibrated approximation rather than independent additive effects.

Keep developed TIFF/JPEG input on an appearance path. A constrained inverse-rendering experiment may be investigated separately, but do not promise reconstruction of clipped light, original spectra or arbitrary Lightroom local adjustments.

## Implementation Roadmap And Review Gates

1. **RAW-domain foundation and baseline corpus.** Add a new technical output from the existing RAW infrastructure before display tone/look/clipping. Do not simply enable the legacy decoder or toggle Adobe Color off and call it solved. Declare working primaries, white/reference exposure, sensor clipping evidence, negative-value policy and >1 headroom. Audit all downstream assumptions. Gather real NEFs plus synthetic linear charts, exposure brackets and mixed-light examples. Gate: unclipped linear exposure doubling, preserved bright-channel information, preview/export agreement, no new default path yet.
2. **Reference stock and output contract.** Choose one negative stock and one reversal stock with usable references; Portra 400 and a documented E100 reference are reasonable candidates. Treat Kodachrome 64 as a separate data-availability/calibration gate, not an E100 recolor. Define standard process, neutral scan/print aim, white point and density units. Gate: parameters carry source, measurement conditions and measured/fitted/creative status. Existing normalized tone parameters are not relabeled as optical density.
3. **Coupled material prototype.** Implement the pointwise effective-record exposure-to-density model behind a new render version, proposed `filmic_v5`, independently of analysis schema/version 2. Add a numerical reference and bounded production approximation. Replace duplicated legacy material operations within this path; retain separate finishing controls. Gate: neutral ramps, colored mixtures and exposure brackets show smooth, stable response without arbitrary channel clipping; compare reference and production implementations.
4. **Explicit output and spatial integration.** Implement one defined negative-to-positive output first, then print and reversal variations. Integrate pre-development halation and density-aware grain using bounded intermediates; add adjacency only with supporting measurements. Gate: source energy/scale tests, deterministic crops/zoom, tiled/full comparisons, shadow-edge tests and no frame-wide response changes from unrelated objects.
5. **Calibration, performance and rollout.** Fit against controlled targets; assess held-out real scenes and independent illuminants. Compare warm preview p50/p95, first render, stock switch, full-resolution export, peak memory and cancellation. Gate: agree numerical/visual thresholds before fitting, and accept neither improved appearance with stalls nor speed with material artifacts. Keep old looks reproducible and make v5 opt-in until the gates pass.

Make a separate commit for each reviewable slice. Do not migrate all stock profiles at once. Initial work should be the RAW-domain foundation, test harness and one-stock prototype, not a broad retuning of all existing sliders.

## Validation And Performance Constraints

- Establish a named reference: film stock, process, exposure, illuminant, scanner/print, inversion and output rendering. A random web scan cannot isolate stock behavior from the lab's grade.
- Manufacturer neutral characteristic curves are useful but insufficient to identify colored cross-record response. Measured filter/status densities are not automatically isolated dye amounts. Need colored exposure brackets and an output characterization before claiming a unique material fit.
- Fit on some illuminants/scenes and evaluate held-out ones. Report tone slopes, neutral error, exposure-conditioned color error, hue continuity and clipping, rather than only a single average color score. Adopt Delta E only after output white point and comparison domain are fixed.
- Invariance tests: same exposure/color patch with changed composition; exposure-gain equivalence; crop/resize agreement with declared sampling; no false neutral drift; tiny-source preservation; finite behavior in black/highlight tails.
- Distinguish missing sensor information from numeric domain loss. No model can recover sensor-clipped detail. Do not clip valid scene exposure to display white before film response. Handle out-of-gamut/signed conversion results explicitly rather than silently treating every negative as invalid scene light.
- Cache technical RAW development separately from film looks. Cache pointwise LUTs by stock/process/controls/working space, never by incidental global histogram. Bounded log-domain shapers plus 3D LUTs are candidates, not an automatic solution to all tails. Validate interpolation and extrapolation against the reference.
- Keep spatial effects outside pointwise LUTs. Use bounded proxies/tiles, halo regions at tile boundaries and scale-aware sampling; do not allocate spectral planes for every full-resolution pixel as the first design.
- Measure v4/v5 on the same idle machine and fixed image/control corpus; distinguish warm from cold caches. A proposed initial budget is <=10% warm pointwise-core overhead against v4, subject to review after the prototype. This is a target, not a current measurement or guarantee.
- Preserve structured errors, versioned reports and reproducible settings. Include raw input/development domain, film/process/profile revision, output transform, clipping provenance, approximation quality and stage timings. Do not log image pixels or private full paths unnecessarily.
- Resolve the existing broader Debug toe-curve assertion failure separately; do not weaken it to make a new pipeline appear validated. Keep legacy golden references unchanged and maintain a separate v5 corpus.

## Expected Visible Changes If Validated

The intended gain is exposure-dependent color relationships rather than a stronger global grade: different hues gaining/losing density differently across brackets, natural separation of bright colored surfaces and bright white sources, stock-specific shadow color/gradation without universal matte blacks, and material texture/spread that remains coherent across zoom and export.

These are hypotheses to test, not measured improvements from this document. True spectral equivalence to film cannot be established from arbitrary RGB inputs and a few datasheet curves. A calibrated approximation with explicit limits is a better first target than an unvalidated claim of full chemistry simulation.
