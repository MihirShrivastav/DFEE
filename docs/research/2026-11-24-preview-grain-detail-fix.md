# Preview Grain Detail Regression

## Report And Root Cause

After TEX-01D the user reports no visible preview grain even with strength/size
2 and roughness 1. The earlier smoke only proved a nonzero image difference at
Fit; it did not establish usable grain inspection at zoom. Do not treat that as
visual acceptance or abandon the improved export model.

`FlCanvas` scales a fixed 1024px preview for zoom. Source-area averaging removes
fine grain for that reduced view, then zoom enlarges the already-filtered pixels.
The JPEG transport can further lose low-amplitude texture. No higher-resolution
pixels were requested when zoom changed. This is a display sampling limitation,
not evidence that full-resolution grain is disabled.

## Bounded Fix

- Debounce viewport/zoom resolution requests by 250 ms; choose 1024/2048 levels.
- Detail uses the already-decoded draft source through the existing native render
  pipeline. Keep the 1024px scene analysis/solver context, not a zoom-dependent
  reanalysis. No full RAW redecode or full-frame export for zoom.
- Deliver detail pixels as packed RGB8, without JPEG compression.
- Include source kind in proxy-cache identity, so ordinary film tiles cannot
  accidentally reuse detail data or vice versa. Existing tiles default unchanged.
- Keep export, grain kernel, profiles, seeds and source-area integration unchanged.

This is higher-resolution draft inspection, NOT native full-resolution 1:1 or a
new ROI renderer. Developed RAW draft decode is currently capped at 2048px, so
further magnification still has a ceiling. Before/compare images remain their
existing resolution. No arbitrary preview amplitude boost or claim that full-frame
Fit must show the same grain visibility as a magnified image.

## Internal API And Startup

`NativeLookProxyRequest::use_draft_source` defaults false. True selects the cached
decoded source rather than the 1024px analysis image. This additive C++ option is
not a new Python/server parameter or endpoint. `EngineController::setPreviewDetail`
selects 1024/2048; the readonly `previewDetailMaxEdge` exposes the selected level to
UI tests. Worker detail errors use the existing native error logging; completion
logs include the requested edge and actual output dimensions.

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --parallel 4
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
cmake --build desktop/out/build --config Release --target DFEE --parallel 4
./desktop/out/build/Release/DFEE.exe
```

## Verification And Open Work

- Native Release build and all nine CTests pass. The new synthetic TIFF check
  produces actual 2048px output, extreme grain on/off mean RGB difference 2.63802,
  source-kind cache isolation and exact repeated detail pixels. All 24 ordinary
  preview goldens remain bit-exact. All 38 Python grain tests pass.
- Desktop Release rebuild succeeds. `v2_grain_detail.script` completes with zero
  failures on the real `0J5A9961.cr2` portrait and its rendered TIFF counterpart.
  Both tests select Portra 800, disable automatic grain, set size 2/roughness 1,
  compare strength 0/2 at 400% zoom, then return to Fit.
- RAW completion logs confirm 1365x2048 detail frames and 683x1024 Fit frames.
  Inspected screenshots show fine texture across skin at strength 2, absent in
  the corresponding strength-0 image. RAW photo-only mean absolute RGB difference
  is 1.78657 (2.89739 in the sampled skin crop), on the 0-255 scale. These numeric
  differences supplement, rather than replace, the visual inspection.
- Evidence folders from this run:
  `C:/Users/mihir/AppData/Local/Temp/filmlab-ui-3dfad263c15f456e91b29dc8967f15e0`
  (RAW) and `C:/Users/mihir/AppData/Local/Temp/filmlab-ui-221dc022ddf84dfaa2fe391b10b2ad4b`
  (TIFF). Each contains off/extreme zoom captures and an extreme Fit capture.
  TIFF was opened directly; this does not claim an end-to-end Lightroom roundtrip.
- No full exports or timing qualification were repeated: export code is unchanged
  and timing remains non-blocking by explicit user instruction. Installer unchanged.

Run the real-photo regression with:

```powershell
./desktop/tests/run_ui.ps1 -Script desktop/tests/ui/v2_grain_detail.script -SampleA 'E:/new_raws/Free Raw Files - Tag @signatureeditsco 0J5A9961.cr2' -TimeoutSec 180
```

Next: user inspection on the originally reported photo. True native-resolution
ROI rendering, before/detail parity and the draft-resolution ceiling remain open;
do not describe this bounded fix as native 1:1 or retune export grain to compensate.
