# Scene Analysis Review: Film-Relevant Image State

Date: 2026-11-18. Scope: current native desktop/C++ pipeline, with Lightroom TIFF as the primary product input. Research and design review only; no processing changes proposed here are implemented.

## Assessment

The analyzer is a useful deterministic image-statistics foundation, but it is not yet a full description of the scene quantities that govern film image formation. Its main limitations are input provenance, ambiguous measurement names, scene-relative exposure zones, weak uncertainty handling, and a gap between features calculated and features actually consumed.

The design goal should be to estimate the exposure conditions a fixed film model receives, while keeping optional metering and creative adaptation explicit. Film's local response varies with exposure, spectrum, neighboring exposure, and processing. Its material parameters do not automatically change because a frame contains a larger area of sky or dark clothing.

## Physical Reference

For a film-sensitive layer k at position x, a useful conceptual input is:

`H_k(x) = integral_over_time integral_over_wavelength E(x, wavelength, time) * S_k(wavelength) d_wavelength d_time`

Here E is irradiance reaching the emulsion after the lens/filters, and S_k is the layer's spectral sensitivity. Processing converts the latent exposures into silver/dye densities; scanning or printing then produces the visible positive image. Reciprocity failure, interlayer interactions, and spatial spread complicate this simplified model.

| Physical factor | Scene/capture information that matters | Implication for analysis |
| --- | --- | --- |
| Characteristic response | Local exposure and placement relative to the stock's response | Keep absolute/reference exposure distinct from position relative to the image median. |
| Spectral response | Light-source spectrum, subject reflectance, filtration, layer sensitivity | Preserve color-channel information; estimate illumination only with explicit uncertainty. RGB cannot uniquely recover the original spectrum. |
| Dye/interimage interactions | Joint layer exposure and processing | Analyze color together with exposure, rather than relying on separate global hue and brightness summaries. |
| Halation | Bright source energy, spatial extent, neighboring dark areas, anti-halation backing | Preserve small emitters and source geometry before reduction; brightness alone does not identify the source. |
| Granularity | Stock, developed density, exposure, processing, film format and enlargement | Separate source sensor noise, material grain, and perceptual grain visibility in smooth regions. |
| Acutance and scattering | Spatial frequency, edge contrast, neighborhood scale, material response | Use multiple spatial scales and a defined image/film scale. Focus and lens softness cannot be inferred as film chemistry. |
| Reciprocity | Exposure duration and irradiance, with stock-specific response | Use capture metadata or a declared virtual exposure; image brightness alone is insufficient. |
| Development and output | Process conditions, printing/scanning response and viewing conditions | Treat these as declared model settings, not properties inferred from scene content. |

Manufacturer references: [Kodak sensitometry and film structure](https://www.kodak.com/content/products-brochures/Film/kodak-essential-reference-guide-for-filmmakers.pdf), [VISION3 250D data](https://www.kodak.com/content/products-brochures/Film/VISION3-250D-Technical-Data-EN.pdf), [Fujifilm PRO 400H data](https://asset.fujifilm.com/www/au/files/2020-09/f9ca811fa0f0b92fbaebc3547fb2c56c/films_pro-400h_datasheet_01.pdf), and [ILFORD reciprocity guidance](https://www.ilfordphoto.com/wp/wp-content/uploads/2024/05/Reciprocity-Failure-Compensation-v2.pdf).

The Fuji researchers' [REALA paper](https://www.jstage.jst.go.jp/article/photogrst1964/52/1/52_1_41/_article/-char/en) is particularly relevant: it describes an additional cyan-sensitive layer releasing development inhibitors that affect the red-sensitive layer. This supports modeling coupled exposure-dependent responses; it does not justify a universal green/cyan cast for Fuji films.

## Current Architecture

The shipped desktop links directly to the native engine. Python analysis remains a separate development path and was not used as the source of truth for this review.

- `cpp_engine/include/dfee/analyzer.hpp`: tonal, color, spatial summary types and masks.
- `cpp_engine/src/analyzer.cpp:313`: percentile tone analysis and relative exposure zones.
- `cpp_engine/src/analyzer.cpp:388`: OKLab/OKLCh color statistics.
- `cpp_engine/src/analyzer.cpp:494`: local variance, Sobel gradients and highlight candidates.
- `cpp_engine/src/bias.cpp:83`: camera-cast inference.
- `cpp_engine/src/session.cpp:3852`: cached preview analysis; export uses a related proxy analysis path.
- `cpp_engine/src/solver.cpp:325`: conversion from analysis and stock settings into a render plan.
- `cpp_engine/src/session.cpp:1705`: feature/report serialization.

### What Is Measured

| Group | Current measurements | Main limitations |
| --- | --- | --- |
| Tone | Nine luminance percentiles; p99/p01 range in stops; p50 anchor; headroom; shadow depth; interquartile contrast; one tonal-state label | Occupied image range is not capture latitude. State labels overwrite each other. The anchor is a measured median, not a known middle-gray object. |
| Zones | Seven Gaussian memberships in log luminance relative to the median, normalized per pixel | Smooth and useful for composition, but not fixed film-exposure zones. |
| Color | Mean/p95 OKLab chroma; chroma means in selected zones; 12 hue-bin counts; top hues, entropy and warm/cool summaries | No neutral rejection in hue counting; absolute chroma is labeled saturation; no retained joint exposure/hue/chroma distribution. |
| Spatial | Local variance on a <=1000px proxy; Sobel mean; smoothness/receptivity map; bright local-contrast candidates and dilated receiver map | Fixed thresholds/kernels, no component-level emitter geometry, no noise/texture separation. |
| Bias | Low-chroma candidate fraction; mean zonal OKLab offsets | Candidate abundance is treated as confidence; zonal means include colored objects. Skipped for rendered inputs. |
| Clipping | Fraction of processed RGB channels >=0.99 | Not a sensor saturation measurement; no distinction between gamut clipping, tone clipping, and sensor clipping. |

### Current Input Is Usually Already Rendered

`NativeRawDecodeRequest.raw_developer` defaults to `adobe` (`bridge_types.hpp:128`). `decode_developed_raw` feeds developed sRGB through the rendered-image conversion and labels it `developed_raw` (`raw_decode.cpp:380`). Lightroom TIFF follows the rendered path too.

The rendered conversion removes the encoding transfer function and converts primaries, then clamps working RGB to [0,1] (`raw_decode.cpp:252`). This creates linear-light RGB of a rendered image, not a recovered scene-linear exposure image. The upstream tone/color interpretation remains baked in. Wide-gamut colors can also be clipped when converted to bounded sRGB.

The desktop default is now `as_shot` (`EngineController.cpp:118`), rather than the historical Auto Balanced default. Review conclusions must reflect the current implementation rather than older memory or comments.

## Findings And Risks

### 1. Image Statistics Are Sometimes Interpreted As Capture Facts

`dynamic_range_stops` is log2(p99/p01), with a numerical lower bound. It measures the occupied range of the current working image, excluding tails. `highlight_headroom` is 1-p95 in that same image. Neither directly measures recoverable sensor headroom or the original scene's dynamic range, especially after development.

`raw_clipping_ratio` is the maximum of processed RGB channel clipping fractions (`raw_decode.cpp:174` and `:190`), rather than a measurement at sensor black/white levels. This matters because clipping influences exposure placement and warnings.

Priority: name and tag measurements by domain and provenance before using them as physical constraints. Lost spectral/highlight information must be represented as unknown, not inferred with false certainty.

### 2. Relative Zones Can Change Material Behavior With Composition

Zones use `log2(Y / median)` (`analyzer.cpp:353`). A patch at Y=0.18 is at 0 EV when the median is 0.18 and +2 EV when the median is 0.045. Its radiometric value has not changed, but its zone weights have.

Those masks feed color response (`renderer.cpp:1033`). They are computed before Film Exposure adjustment and then reused. The tonal curve itself correctly has a fixed 18% reference in the v4 path (`solver.cpp:715`); however, its color-zone masks do not share that reference.

The crossover `scene_exposure_key` also derives from the original image median (`solver.cpp:784`). A low-key composition is not evidence of underexposure. Actual virtual exposure placement and scene key should be distinct inputs.

Priority: retain composition-relative zones for metering and reporting; derive material zones from a declared exposure reference after placement. These are separate useful quantities.

### 3. Color Features Need Better Definitions

All pixels vote equally in the hue histogram, including near-neutral pixels whose hue is numerically unstable. Thus a neutral wall can dominate the reported palette. A chroma/noise-dependent reliability weight and an explicit neutral category are needed.

Fields named `sat_*` contain OKLab chroma C. With unclipped linear RGB, scaling exposure by k scales OKLab chroma by approximately cube_root(k). Consequently the fixed `C > 0.18` neon flag changes with brightness even at unchanged RGB ratios. It also cannot establish that an object is neon or emissive.

A numerical reproduction of the analyzer equations gives C~0.258 for linear red (1,0,0) and C~0.129 for the same RGB ratios three stops darker. Only the former crosses the neon threshold. These are equation probes, not compiled-engine output or real-image validation.

Priority: distinguish chroma from normalized/colorfulness measures, keep luminance as a conditioning variable, and replace semantic-sounding certainty with an explicitly defined color/gamut stress estimate.

### 4. Much Of The Data Does Not Drive The Modern Material Stages

Most aggregate color/texture fields are serialized or shown in diagnostics without directly shaping the solver's material response. `neon_risk` adds a warning; it does not select a scene-dependent neon-compression coefficient.

The modern filmic halation path explicitly ignores analyzer masks and uses its exposure-source proxy (`renderer.cpp:2018`). Modern filmic grain explicitly ignores the grain-receptivity map (`renderer.cpp:2275`). Their local behavior still exists through their own image inputs; absence of these analyzer masks does not mean the stages are scene-insensitive.

Priority: document each feature's consumer, purpose and required resolution. Avoid calculating large masks solely because they once drove a legacy stage. The data model should be useful, not simply larger.

### 5. Camera Bias And Grain Inference Contain Weak Assumptions

For the legacy RAW route, neutral confidence reaches 1 once candidate pixels occupy 0.5% of the frame. Yet zonal cast estimates average all pixels, including colored subjects (`bias.cpp:123` and `:136`). A small neutral patch can therefore authorize correction driven partly by blue objects or green foliage elsewhere. Rendered TIFF and current developed-RAW routes bypass this estimator, limiting its present product exposure.

The legacy route also uses digital capture ISO versus stock base ISO as inferred push stops for Auto grain (`solver.cpp:797`). Digital gain is not a declaration of virtual film rating or chemical development. Current rendered routes omit raw_iso and avoid that adjustment.

Priority: evidence-weighted neutral estimates, spatial agreement and abstention; separate digital noise metadata from virtual stock/process settings.

### 6. Spatial Evidence Is Too Coarse For Several Claims

The analyzer labels specular candidates using Y>0.8 and a local delta>0.1, and broad highlights using Y>0.7. This describes image appearance, not whether a bright region is a reflective surface, a lamp, sky or clipped paint. Shadow noise can resemble fine texture; edge strength alone does not identify oversharpening.

Priority: multiscale local contrast/noise descriptors, continuous highlight evidence, connected source size/energy and stable spatial scaling. Preserve source peaks before averaging so tiny lights survive proxy generation. These additions should complement the existing halation-source path rather than duplicate it.

## Proposed Scene Description

Represent a frame as a compact set of distributions plus spatial fields, with declared input domain and uncertainty.

1. **Input facts:** input_kind, primaries/transfer function, processing history when known, dimensions, capture metadata with missingness, clipping provenance, and source-noise evidence.
2. **Exposure description:** robust log-luminance distribution; separate image key, reference exposure, placed exposure, broad highlights and exceptional tails; per-channel high-end distributions and clipping patterns.
3. **Joint color/exposure distribution:** weighted exposure x hue x chroma occupancy, neutral fraction, conditional chroma quantiles, gamut-distance/color-stress evidence and hue reliability. A small regular histogram is sufficient initially; no unstructured point cloud is required.
4. **Spatial description:** low-resolution local exposure/contrast fields, multiscale texture/noise evidence, highlight components, and peak/energy-preserving emitter information. Keep full-resolution sampling only where the rendering stage needs it.
5. **Estimates with confidence:** illuminant hypotheses, neutral candidates and mixed-light evidence. Allow unknown. Warm objects and warm illumination are not reliably separable from RGB alone.
6. **Explicit capture/material/output settings:** virtual film exposure, stock/process, format/enlargement, print/scan choice. Do not fabricate these from a scene histogram.

Example of useful derived information: how much blue/cyan occupies bright diffuse regions; whether deep-shadow chroma is coherent or noise-like; whether a highlight is a tiny intense source next to darkness or a broad bright region. These relationships are more useful than global mean saturation alone.

## Approaches And Tradeoffs

| Approach | Strength | Limitation | Recommendation |
| --- | --- | --- | --- |
| Calibrated RGB analysis with confidence and joint distributions | Deterministic, CPU-friendly, fits the current desktop and TIFF workflow | Cannot recover clipped exposure or unique spectra | First implementation direction. |
| Optional learned scene/illuminant estimator | Can add contextual priors when photographic evidence is ambiguous | Requires suitable training/validation; may neutralize intended lighting or invent certainty | Consider only after the measurable baseline is validated. |
| Spectral reconstruction and layer-exposure model | Closer representation of material spectral interactions | RGB-to-spectrum inverse is non-unique; depends on calibration/illuminant assumptions; greater cost | Separate research track, evaluated against controlled film data. |

Object semantics can assist an optional meter or protection control, but film does not require a sky/skin classifier to react differently to the light from those subjects. A uniform calibrated transform can already produce scene-dependent responses; global scene awareness is most useful for input interpretation, explicit metering and spatial/material effects.

## Review Roadmap

1. **Define the measurement contract.** Agree on observed vs inferred vs user-declared quantities, radiometric domains, missing data, and meanings of As Shot and Auto Balanced. Acceptance: every feature has units/domain, provenance, consumer and uncertainty policy.
2. **Correct unreliable measurements.** Neutral-safe hue statistics, chroma/saturation naming, clipping provenance, and independent image-key/exposure descriptors. Acceptance: neutral frames yield no invented palette; exposure ramps behave predictably; rendered clipping is never labeled sensor clipping.
3. **Build compact joint/spatial analysis.** Exposure-conditioned color distribution, multiscale structure and highlight components with bounded memory. Acceptance: known synthetic scenes produce expected distributions; tiny sources survive reduction; analysis cost is measured at preview/export proxy sizes.
4. **Wire only justified consumers.** Reconcile placed material zones, scene key, color bias and feature ownership with the rendering system. Acceptance: the same exposure/color patch remains stable across recomposition when auto metering and local neighborhood effects are held fixed; real exposure changes move it along the stock response.
5. **Calibrate and validate.** Bracketed charts under controlled illuminants, low/high-key subjects, mixed light, saturated near-gamut colors, night lights, smooth gradients and noisy captures. Include matched Lightroom TIFF/native RAW-development pairs, preview/export comparisons and batch consistency. Synthetic invariance checks verify consistency; measured film targets are required to claim physical accuracy.

No implementation is authorized by this note. The first review decision is the input contract: prioritize a robust film interpretation of rendered TIFFs while retaining a future scene-linear route, or undertake a broader capture pipeline redesign. The former fits the current product and can be evaluated independently.

## Review Method And Limits

Read the current native analyzer, solver, bias estimator, decode/session integration, relevant rendering consumers and existing analyzer tests. Cross-checked physical principles with the manufacturer/research sources above. Numerical examples reproduce source equations in isolation. No renderer behavior was changed; no new image corpus, controlled film calibration or performance benchmark was run during this review.
