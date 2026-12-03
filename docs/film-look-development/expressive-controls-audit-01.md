# Expressive Controls: Initial Range Audit

Research-only evaluation, 2026-12-03. This is a first audit, not a complete
qualification of all controls or a reconstruction of film chemistry. It reuses
the `dfee_grain_structure_assay` native preview and Portra 160 candidate at
1024px, film EV 0, with grain and light effects disabled. Each test varies one
control while all others remain fixed. The input photographs are digital RAWs,
not matched exposures on film.

| Scene | Control | Setting | Luma p10 / p50 / p90 (8-bit gray codes) | Mean Lab chroma (8-bit OpenCV units) |
| --- | --- | ---: | --- | ---: |
| Portrait | Contrast | -80 | 72 / 114 / 137 | 24.55 |
| Portrait | Contrast | +80 | 21 / 85 / 163 | 20.03 |
| Portrait | Color boost | -80 | 48 / 102 / 153 | 17.38 |
| Portrait | Color boost | +80 | 47 / 97 / 147 | 27.93 |
| Red foliage | Contrast | -80 | 35 / 81 / 126 | 28.76 |
| Red foliage | Contrast | +80 | 4 / 32 / 127 | 15.60 |
| Red foliage | Color boost | -80 | 20 / 60 / 129 | 16.92 |
| Red foliage | Color boost | +80 | 18 / 53 / 123 | 26.92 |

Statistics describe output JPEGs, not calibrated luminance or film dye density.
Scenes differ in subject distribution, and global percentiles do not measure
individual material detail. At +80, the existing finished-image Contrast has
substantial authority and produces very dark foliage shadows; assess separation
in shadow regions before increasing its range. Color Boost moves both chroma and
lightness, so it should not be represented as a pure saturation control. These
results do not characterize Film Contrast, every stock, or preview/export parity.

The research assay accepts `DFEE_RESEARCH_CONTRAST` and
`DFEE_RESEARCH_COLOR_BOOST` in the range -100 to 100. Example:

```powershell
$env:DFEE_RESEARCH_CONTRAST = '80'
python tools/research_storage.py run --output test-outputs/expressive-example --limit-mib 8 -- cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_grain_structure_assay.exe --profile-isolate . E:/new_raws/DSC_0542.NEF test-outputs/expressive-example portra_160 portra160_clean
Remove-Item Env:DFEE_RESEARCH_CONTRAST
```

Retained renders are under `test-outputs/expressive-{portrait,foliage}-{contrast,color}-{value}-20261203/stages/v2/40_final.jpg`.
They are regenerable research artifacts subject to the storage policy.

Remaining work includes the other controls, more stocks and lighting, intermediate
slider positions, color-family regions, monotonicity, clip rates, native-scale
grain and preview/export comparisons. Versioned behavior and new user-facing
controls require those tests before they can replace the legacy controls.

## Starting Point Trial

Rich uses finished-image Contrast +20 and Color Boost +20; Soft uses Contrast
-20 and Color Boost -15; Balanced sets both to zero. The existing stages are
reused, with no new solver. The same values were tested with Portra 160 and Gold
200 on `DSC_0542.NEF` (portrait) and `P1031566.RW2` (night fair), EV 0, grain
and light effects disabled. At preview scale, Rich increases jacket color and
contrast while retaining pale skin, and Soft opens the same tones. The night
renders retain separate orange and magenta lights. These are authored starting
points, not stock-specific scanner calibrations; additional skin tones, scenes,
strongly saturated colors and full-resolution output remain to be assessed.
Outputs are `test-outputs/expressive-start-{portrait,night}-{portra_160,gold_200}-{rich,soft}-20261203/stages/v2/40_final.jpg`.
