# Scene Analysis V2

Implementation branch: `scene-analysis-v2`. Research rationale: [2026-11-18 review](2026-11-18-scene-analysis-review.md).

## Measurement Contract

Every native film report carries `feature_summary.measurement_contract` with schema version 2, input kind, light domain, working space, clipping origin and proxy dimensions. `rendered_linear` means linear-light RGB of an already developed image; it does not mean original scene radiance. `scene_linear_relative` means a relative legacy RAW decode, not calibrated lux-seconds. Sensor headroom remains unknown. Current clipping flags measure working RGB >=0.99, not sensor saturation.

`occupied_range_stops` is log2(p99/p01) with a numerical floor. `image_key_ev` is log2(p50/0.18). Neither establishes correct exposure. Independent `low_key`, `high_key` and `highlight_stressed` flags can coexist with contrast/clipping diagnostics.

Absolute `chroma_*` fields are OKLab C. `relative_chroma_*` fields are C/L, invariant to positive unclipped RGB exposure scaling above the numerical floor. They are not physical saturation, spectral estimates or gamut distances. Relative chroma <=0.025 is neutral; hue is unreliable below OKLab L=0.01. Hue reliability ramps to full weight at C/L=0.05. Dominant hues are selected only from reliable chromatic weight, with `None` when unsupported. `high_chroma_ratio` measures C/L>0.30 with reliable hue; it does not identify emissive or neon objects.

`joint_color_exposure` retains normalized occupancy in [16 exposure, 13 hue, 8 relative-chroma] order. Exposure uses one-stop bins from -10 to +6 EV against 0.18; the outer bins absorb tails. Hue bins 0..11 are 30-degree OKLCh sectors starting at 0 degrees; bin 12 holds neutral/unreliable weight. Relative-chroma bins cover [0,0.8] with upper-tail absorption. Flat index is `(exposure * 13 + hue) * 8 + chroma`. Each valid pixel contributes unit mass split between its hue and unreliable bucket. Occupancy sums to one for a populated analysis; an uncomputed color analysis (neutral-only export) has zero mass. Values describe the input proxy before virtual film exposure.

Legacy `dynamic_range_stops`, `sat_*`, `neon_risk` and `raw_clipping_ratio` keys are retained for compatibility. `sat_*` remain absolute chroma aliases. `neon_risk` remains the legacy C>0.18 statistic. New consumers should use explicitly named measurements. No endpoint request schema changes are required.

## Spatial And Neutral Evidence

Fine/coarse detail energies are mean absolute residuals against 3px/15px Gaussian scales on a <=1000px proxy. `noise_sigma_estimate` uses the median absolute four-neighbor high-pass residual in locally smooth regions; `noise_evidence_confidence` is capped at 0.5 and penalizes coherent residuals. This is evidence in processed RGB, not a calibrated sensor-noise measurement. No denoising or grain change is driven by this estimate.

Bright regions use working luminance >0.7. Max pooling into a <=512px grid preserves source peaks, while area and excess energy are accumulated from original analysis pixels. Eight-connected components are counted; at most 32 are retained, ranked by excess energy. Bounds are normalized proxy bounds, not precise emitter segmentation. Components occupying <=0.1% or >=1% of pixels populate compact/broad ratios. These are bright-region candidates, not semantic claims about lamps, reflections or sky. The modern halation stage keeps its existing independent exposure-source model.

Legacy RAW camera-bias inference now uses only unclipped, near-neutral candidates, spatial coverage and color consistency. Fewer than 32 candidates or confidence below 0.25 causes abstention. Zonal estimates require sufficient neutral support. Rendered TIFF/developed-RAW inputs continue to skip camera-cast inference.

## Rendering Behavior Version

`NativePreviewRenderRequest.scene_analysis_version` defaults to 1 for compatibility with existing native callers; the desktop explicitly selects 2. Values outside 1/2 are rejected. Version 2 affects filmic_v4. The report's `render_plan.film_response.scene_analysis_version` identifies the active behavior separately from the feature schema version.

Version 2 uses an additional cached log-exposure plane referenced to 0.18, rather than the scene-relative seven-zone masks, for material color and crossover. A static interpolation table provides normalized shadow/midtone/highlight memberships, including both exposure tails, without seven Gaussian evaluations per rendered pixel. The same map travels through preview, thumbnail and export paths; export retains only this plane once the other masks are released.

As Shot contributes zero automatic scene placement. Auto Balanced remains an explicit metering operation and uses broad-region evidence. Image key and global occupied range do not retune stock toe/shoulder or highlight desaturation in version 2. Film Exposure is applied once as a pre-film gain; the curve shift retains only the stock's exposure bias. Crossover uses each pixel's source exposure plus the actual placed exposure offset. Digital capture ISO and low image key do not automatically change material grain in version 2. Stock profiles and their authored response parameters are not recalibrated here.

The `adaptive` setting no longer changes stock chemistry in version 2; the desktop's obsolete Adaptive scene tone switch has been removed. Auto Balanced is the explicit adaptive exposure choice. Future adaptive rendering must have its own documented, measurable consumer rather than changing material parameters based on unrelated global statistics.

Unsupported analysis versions return `UNSUPPORTED_SCENE_ANALYSIS_VERSION` before decoding from preview, thumbnail, export and Auto grain resolution. The native default remains 1; Python/HTTP request schemas have not changed. Reports gain additive fields, not renamed legacy keys.

## Implementation Sequence

1. Measurement provenance, explicit statistics, neutral-safe palette and compact joint distribution.
2. Multiscale spatial evidence, bounded highlight components and cautious neutral inference.
3. Exposure-referenced material zones and exposure-key consumers in the modern pipeline.
4. End-to-end report, image-fixture, invariance and timing validation; release rebuild.

## Build And Verify

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Debug --target dfee_analysis_tests dfee_tests dfee_session_tests -- /m:1
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Debug --output-on-failure
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_analysis_tests dfee_tests dfee_session_tests -- /m:1
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
cmake --build desktop/out/build --config Release --target DFEE -- /m:1
```

The focused tests are `dfee_analysis_tests` and `dfee_analysis_session_tests`. They use throwing checks in Debug and Release. Performance limits in the broader session suite must be assessed in Release. Historical profile-specific Debug assertions in `dfee_tests` are separate from the new analysis checks.

Run the desktop through Lightroom's External Editor configuration, or launch `desktop/out/build/Release/DFEE.exe` with an absolute TIFF path. Existing user look settings continue to use the desktop filmic_v4 path. No spectral reconstruction or scene-recognition model is introduced.

## Validation Record: 2026-11-18

- Focused analysis and session tests pass in Debug and Release, using throwing checks that remain active in both configurations. They cover neutral hue abstention, exposure-invariant relative chroma, normalized joint occupancy, independent tonal states, bounded highlight storage and source peaks, noise/texture discrimination, neutral-evidence abstention, recomposition invariance, material-zone exposure tails, digital-ISO independence and exactly-once virtual exposure.
- The complete Release CTest run passes all four targets. All 24 version-1 golden previews remain bit-exact; no reference images were replaced. Release disables legacy `assert` checks in `dfee_tests`, so this is not a substitute for Debug validation.
- The broader Debug `dfee_tests` target still fails its legacy toe-length assertion at `test_core.cpp:555` (it requires >0.005 separation at input 0.08; the current curve gives about 0.0027). That curve path was not changed here. This is an unresolved regression-test/calibration item, not a green full Debug suite. Stale profile member accesses in that file were repaired so it builds in Debug.
- On a deterministic 128x96 unclipped TIFF, +1 EV versus doubled input differs by mean 0.016 / max 1 in decoded 8-bit previews. Uncompressed thumbnail versus 16-bit PNG export, reduced to 8-bit for comparison, differs by mean 0.888 / max 2. These tolerances cover different output quantization, not exact equality of encoded files.
- An isolated Release thumbnail run on the 1800x1200 synthetic scene with `OMP_NUM_THREADS=4` measured v1 median 50.8 ms / max 64.4 ms and v2 median 57.3 ms / max 70.3 ms across eight looks. These are small-sample local timings, not a cross-hardware performance guarantee; concurrent compilation/rendering noticeably distorts them. The existing 250 ms hard check and 60 ms median target are unchanged.
- Desktop Release builds successfully. An offscreen Lightroom-mode smoke capture opens a synthetic TIFF with Portra 400, a nonblank preview, histogram and generated thumbnails. It does not exercise Lightroom itself or destructive save-back. The installer was not rebuilt as part of this change.

Remaining validation: controlled film/chart captures, real Lightroom TIFF/native-RAW pairs, mixed illumination, extreme chroma, exposure bracketing, large-file peak memory and sustained interactive timing across beta hardware. Joint color statistics and noise evidence are reported observations, not new global chemistry modifiers. The implementation establishes a more defensible RGB measurement and response contract; it does not establish spectral or chemical accuracy.
