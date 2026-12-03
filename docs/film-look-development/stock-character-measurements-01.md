# Stock Character Measurements 01

2026-12-02. This is the first populated section of the
[character space](stock-character-axes-v1.md). It measures FilmLab's current
Superia 400 and Kodachrome 64 rendering, using a synthetic chart and the
developed-sRGB TIFF input path. Real film behavior requires separate reference
measurements and photographic review.

## Conditions

- 16-bit sRGB TIFF, nominal linear-light reference luminance 0.18.
- Five relative input levels: -4, -2, 0, +1 and +2 EV. These are synthetic
  TIFF signal levels, not a camera exposure bracket or calibrated film exposure.
- 12 Oklab input hue angles at 30-degree intervals and three input chromas:
  0.02, 0.05 and 0.08. Colors were normalized to equal linear luminance before
  exposure scaling. Input gamut invalidated 15 of 185 patches; 170 remain.
- FilmLab `filmic_v4`, analysis V2, adaptive disabled, as-shot placement,
  film exposure 0, rendered-input control 80. Grain, halation and bloom off.
- The `none` stock supplies a comparison using the same preview API. Stock
  profiles and assay binary are SHA-256 identified in the report. The worktree
  was dirty, so the Git commit alone does not identify the executable.
- Output is an 8-bit JPEG preview. Patch centers use the mean of a 10x10 area.
  Quantization, JPEG chroma subsampling, clipping and the common preview path
  affect the measurements. `delta hue` is undefined below output Oklab chroma
  0.01. Limit flags accompany the individual samples.

This chart is not the full protocol: it has five EV levels, limited chroma,
and no signed/HDR inputs. It does not measure full tone derivatives, exact toe
or shoulder positions, grain, halation, bloom or actual film. The relative
comparison includes all differences between the no-film and stock preview paths.

## Neutral Axis

`Y` is output linear sRGB luminance. `da` and `db` are stock-minus-no-film
Oklab coordinates; negative `a` points toward green and negative `b` toward
blue in this diagnostic space. Positive `b` points toward yellow.

| Input EV | No-film Y | Superia Y | K64 Y | Superia da / db | K64 da / db |
| ---: | ---: | ---: | ---: | ---: | ---: |
| -4 | 0.011 | 0.010 | 0.005 | -0.023 / -0.017 | +0.001 / -0.008 |
| -2 | 0.044 | 0.043 | 0.024 | -0.017 / -0.007 | -0.004 / -0.007 |
| 0 | 0.178 | 0.191 | 0.177 | -0.001 / +0.006 | +0.004 / +0.003 |
| +1 | 0.356 | 0.356 | 0.364 | +0.004 / +0.018 | +0.007 / +0.016 |
| +2 | 0.716 | 0.634 | 0.684 | +0.007 / +0.012 | +0.003 / +0.009 |

Under these conditions K64 produces darker neutral shadow samples than Superia.
Superia's neutral shadows shift toward green-blue relative to the no-film
control; its brighter neutral samples shift toward yellow. K64's neutral cast
is smaller in the sampled shadows. These results describe this renderer and
chart. They do not certify an actual stock's crossover.

## Color Samples

Values below use input EV 0 and nominal Oklab input chroma 0.08. `dh` is the
output hue-angle change relative to no film, in degrees. `C ratio` is stock
output chroma divided by no-film output chroma. `dL` is the Oklab lightness
difference. Hue angles refer to Oklab coordinates; they are not named RGB
primaries. The report contains all valid hue/chroma/exposure combinations.

| Input hue | Superia dh | Superia C ratio | Superia dL | K64 dh | K64 C ratio | K64 dL |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 0° | +5.6° | 1.00 | -0.014 | +2.7° | 1.12 | -0.056 |
| 60° | +6.3° | 0.99 | -0.013 | +4.0° | 1.08 | -0.048 |
| 120° | -1.8° | 1.14 | -0.018 | -1.9° | 1.08 | -0.054 |
| 180° | -3.4° | 1.23 | -0.017 | -2.1° | 1.13 | -0.053 |
| 240° | -3.6° | 1.10 | -0.015 | -3.6° | 1.17 | -0.056 |
| 300° | +0.7° | 1.11 | -0.019 | +1.8° | 1.19 | -0.062 |

At these sample points K64 darkens chromatic patches more than Superia and
increases their measured chroma relative to the no-film output. Superia has
the larger chroma ratio at 120° and 180°. The data supports those bounded
statements; determining palette compression requires slopes across chroma and
neighbor pairs, with clipping and valid coverage accounted for.

## Checks And Reproduction

Reversing the same chart's patch order changed patch-average output by at most
0.08 of an 8-bit RGB code value across the valid patches. The no-film and
Superia averages were identical at the measured precision. This checks one
spatial rearrangement, not all image-content dependencies.

Unit tests check Oklab and sRGB round trips, chart geometry and input luminance.
The raw report and chart were retained under
`test-outputs/stock-character-probe-final-20261202/`; these are regenerable
research artifacts and may be pruned under the storage policy.

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_grain_structure_assay
cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe -m unittest discover -s tools -p test_stock_character_probe.py -v
cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe tools/research_storage.py status
cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe tools/research_storage.py run --output test-outputs/character-new --limit-mib 32 -- cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe tools/stock_character_probe.py test-outputs/character-new
cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe tools/research_storage.py status
```

Use a fresh output directory for each run. Next, add a higher-precision preview
path and denser exposure/hue sweeps, calculate compression and hue-convergence
slopes, then characterize grain and spatial light independently. Establish
actual-film reference conditions before using these engine coordinates to
select stock neighbors or calibrate a profile.
