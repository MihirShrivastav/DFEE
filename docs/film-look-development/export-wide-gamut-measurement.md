# Export wide-gamut measurement (2026-12-09)

Decision gate from the export settings plan
([spec](../superpowers/specs/2026-12-09-export-settings-design.md), Task 5): offer Display P3 /
Adobe RGB export only if at least one representative frame has ≥ 1 % of pixels more than
ΔE00 2 outside sRGB.

## Method

- `gamut_excess_fraction` (cpp_engine/src/export_encode.cpp): for each pixel of the final linear
  render, CIEDE2000 between the unclamped value and its [0, 1]-clamped value, in CIELAB D65
  (LittleCMS `cmsXYZ2Lab` and `cmsCIE2000DeltaE`).
- Set `DFEE_EXPORT_GAMUT_REPORT=1` and `DFEE_TRACE_EXPORT=1`. The exporter then appends
  `gamut_excess=<fraction> min=<v> max=<v>` to `cpp_engine/out/export_trace.log` just before
  quantisation.
- Settings: default export request, full-size render. The outputs were deleted straight after;
  the value is measured on the float render, so the file format does not affect it.
- Photos (`E:/new_raws`): flowers-liatris, flowers-marigold, flowers-wild, skyline-dusk and
  car-healey.
- Stocks: Ektar 100 and Portra 400.
- The driver ran through `tools/research_storage.py run`. Results are in
  `test-outputs/export-gamut-2026-12-09c/gamut_excess.json`.

## Result

| Photo | Ektar 100 | Portra 400 |
|---|---|---|
| flowers-liatris | 0.0 % | 0.0 % |
| flowers-marigold | 0.0 % | 0.0 % |
| flowers-wild | 0.0 % | 0.0 % |
| skyline-dusk | 0.0 % | 0.0 % |
| car-healey | 0.0 % | 0.0 % |

All 10 renders had channel minimum 0.0 and maximum 1.0. The film pipeline works in display
sRGB and bounds its output to [0, 1] before export. No colour outside sRGB reaches the
exporter.

## Decision

The gate fails, so the app does not offer wide-gamut export.

- No colour-space control in the export sheet. The Print preset stores sRGB.
- Every export embeds the sRGB profile that matches its pixels.
- Task 5b (P3 and Adobe RGB conversion) was not built. A P3 or Adobe RGB file would only
  relabel sRGB colour, at the cost of a slower conversion and a confusing choice.

## Gap

Wide-gamut output would need the film pipeline itself to keep colour beyond sRGB through its
stages, up to the export. That is pipeline work, not export work. If that ever changes, re-run
this measurement: the trace line and `gamut_excess_fraction` stay in the code for it.
