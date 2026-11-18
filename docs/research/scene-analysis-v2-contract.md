# Scene Analysis V2

Implementation branch: `scene-analysis-v2`. Research rationale: [2026-11-18 review](2026-11-18-scene-analysis-review.md).

## Measurement Contract

Every native film report carries `feature_summary.measurement_contract` with schema version 2, input kind, light domain, working space, clipping origin and proxy dimensions. `rendered_linear` means linear-light RGB of an already developed image; it does not mean original scene radiance. `scene_linear_relative` means a relative legacy RAW decode, not calibrated lux-seconds. Sensor headroom remains unknown. Current clipping flags measure working RGB >=0.99, not sensor saturation.

`occupied_range_stops` is log2(p99/p01) with a numerical floor. `image_key_ev` is log2(p50/0.18). Neither establishes correct exposure. Independent `low_key`, `high_key` and `highlight_stressed` flags can coexist with contrast/clipping diagnostics.

Absolute `chroma_*` fields are OKLab C. `relative_chroma_*` fields are C/L, invariant to positive unclipped RGB exposure scaling above the numerical floor. They are not physical saturation, spectral estimates or gamut distances. Relative chroma <=0.025 is neutral; hue is unreliable below OKLab L=0.01. Hue reliability ramps to full weight at C/L=0.05. Dominant hues are selected only from reliable chromatic weight, with `None` when unsupported. `high_chroma_ratio` measures C/L>0.30 with reliable hue; it does not identify emissive or neon objects.

`joint_color_exposure` retains normalized occupancy in [16 exposure, 13 hue, 8 relative-chroma] order. Exposure uses one-stop bins from -10 to +6 EV against 0.18; the outer bins absorb tails. Hue bins 0..11 are 30-degree OKLCh sectors starting at 0 degrees; bin 12 holds neutral/unreliable weight. Relative-chroma bins cover [0,0.8] with upper-tail absorption. Flat index is `(exposure * 13 + hue) * 8 + chroma`. Each valid pixel contributes unit mass split between its hue and unreliable bucket. Occupancy sums to one for a populated analysis; an uncomputed color analysis (neutral-only export) has zero mass. Values describe the input proxy before virtual film exposure.

Legacy `dynamic_range_stops`, `sat_*`, `neon_risk` and `raw_clipping_ratio` keys are retained for compatibility. `sat_*` remain absolute chroma aliases. `neon_risk` remains the legacy C>0.18 statistic. New consumers should use explicitly named measurements. No endpoint request schema changes are required.

## Implementation Sequence

1. Measurement provenance, explicit statistics, neutral-safe palette and compact joint distribution.
2. Multiscale spatial evidence, bounded highlight components and cautious neutral inference.
3. Exposure-referenced material zones and exposure-key consumers in the modern pipeline.
4. End-to-end report, image-fixture, invariance and timing validation; release rebuild.

## Build And Verify

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Debug --target dfee_analysis_tests dfee_tests dfee_session_tests -- /m:1
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Debug --output-on-failure
cmake --build desktop/out/build --config Release --target DFEE -- /m:1
```

Run the desktop through Lightroom's External Editor configuration, or launch `desktop/out/build/Release/DFEE.exe` with an absolute TIFF path. Existing user look settings continue to use the desktop filmic_v4 path. No spectral reconstruction or scene-recognition model is introduced.
