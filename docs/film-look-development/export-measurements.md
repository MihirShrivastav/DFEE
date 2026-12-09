# Export measurements (2026-12-09)

## Wide gamut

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

# Reduced render (2026-12-09)

When the output's long edge is at most 70 % of the cropped frame's, the export renders at
1.5 × the output's long edge and resamples to the exact size. Film effects are sized
relative to the frame, and acutance gets the matching `pixel_scale`.

**Check:** one photo (car-healey), LongEdge 2048, PNG16, no sharpening. Each stock was
exported with `DFEE_EXPORT_FORCE_FULL_RENDER=1` and without, then compared with
`tools/export_parity.py`. Tolerance: mean ΔE00 ≤ 1.0 and grain RMS ratio between 0.85 and
1.15. Results: `test-outputs/export-parity-2026-12-09q/parity.json`.

| Stock | Mean ΔE00 | p99 ΔE00 | Grain RMS ratio | Full render (s) | Reduced render (s) | Result |
|---|---|---|---|---|---|---|
| Portra 400 | 0.77 | 4.27 | 0.94 | 22.8 | 15.7 | pass |
| CineStill 800T | 1.86 | 5.55 | 0.95 | 24.3 | 10.9 | fail: full size always |
| Superia 400 | 1.05 | 4.35 | 0.94 | 24.1 | 13.2 | fail: full size always |

A full-size export of the same photo with Portra 400 took 26.0 s.

- **Deny list:** `kReducedRenderDeny` in session.cpp holds `cinestill_800t` and
  `superia_400`. 800T's error is most likely its strong halation. Other stocks were not
  measured, so they use the reduced render.
- **Not built:** the optional half-size decode, because this check was kept to the minimum.
- **Overrides:** `DFEE_EXPORT_REDUCED_DENY=<stock,...>` adds stocks to the list, and
  `DFEE_EXPORT_FORCE_FULL_RENDER=1` turns the reduced render off.
