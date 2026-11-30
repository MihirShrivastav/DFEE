# Color Cast And Grain Investigation

Date: 2026-11-30. Status: diagnostic findings; appearance changes not approved.

## Why The Pictures Changed

The October packaged executable and November development executable have
different renderer behavior. The development app requests scene-analysis v2.
Among other things, v2 changes exposure placement, tone adaptation, exposure
zones used for color, and how the stock crossover reacts to exposure. It is not
just a more detailed report attached to the same look.

The packaged and current CineStill 800T profile files differ in halation settings,
not their base color settings. On other stocks, profiles must be checked
individually. This does not prove which executable or edit settings produced any
particular user image.

To isolate analysis behavior, the existing native renderer rendered the same
current profile and input four ways: analysis 1/2 and crossover 0/100, with
grain and halation off and bloom at zero. The default stock rendering path and
all other controls were held fixed. These are current-engine analysis modes,
not a bit-exact emulation of the old packaged binary.

- Night / CineStill 800T: changing v1 to v2 gives an average absolute RGB
  difference of 1.98/255 at normal crossover and 2.41/255 with crossover off.
  The direction varies across the photo, so there is no single overall cast
  gain that explains the difference.
- Portrait / Portra 800: changing v1 to v2 gives 5.34/255 at normal crossover
  and 6.82/255 with crossover off. The normal-crossover contribution itself is
  6.40/255 for v1 and 8.73/255 for v2. Thus both crossover and other
  tone/color changes matter; disabling crossover alone is not a full fix.
- Turning the v1 adaptive control off produced identical proxy images for this
  portrait with crossover both on and off. It therefore does not explain this
  particular difference; other v1/v2 exposure-zone and tone changes remain.
- These are 1024-pixel draft proxy comparisons. Numbers describe the rendered
  images, not color accuracy or scientific film measurements. Inspect the
  actual images under `test-outputs/analysis-compare-night-20261130` and
  `test-outputs/analysis-compare-portrait-20261130`.
  The adaptation check is in `test-outputs/analysis-compare-adaptation-portrait-20261130`.

The immediate error was enabling new exposure-referenced behavior across the
existing looks without establishing that it preserved their intended appearance.
The next color task is a controlled stage-level comparison, including an exact
old-build control and user-selected stock/photo. Do not globally lower saturation,
turn off crossover, or switch all stocks to v1 based on these two images.

## Why Grain Still Looks Wrong

The latest adjustment increased grain scale to improve preview visibility; it
did not change the underlying noise model. The current field is filtered Gaussian
noise with a fine-minus-coarse kernel. Its spatial pattern can read as digital
stippling or clumps even when numerical visibility improves.

For the same 600-pixel portrait skin crop, the channel-averaged grain-on/off
residual gave these horizontal correlations and low-frequency variance fractions:

| Version | Lag 1 | Lag 2 | Lag 4 | Gaussian sigma-4 variance / total |
| --- | ---: | ---: | ---: | ---: |
| Packaged old | 0.752 | 0.509 | 0.135 | 0.0935 |
| New before last change | 0.424 | -0.094 | -0.007 | 0.0040 |
| New candidate | 0.671 | 0.124 | -0.099 | 0.0100 |

These are approximate 8-bit cropped-image residuals; source rendering and seed
are not matched between executables. They reveal different spatial structure,
not an objective realism score. The negative correlations in the newer samples
are consistent with the high-pass kernel and deserve inspection. The old model's
larger-scale correlation also explains why it could become blotchy at large sizes.

We must not claim the size adjustment fixed realistic grain. It remains the
current development build, but is rejected by the user's visual review.
Retain the reviewed crops and compare alternatives on identical grain-off input,
source coordinates, seed, tone and output scale. Include a smooth background,
skin, highlights and shadows at default and large settings. Judge actual texture
first; use correlation, low-frequency energy, tonal mean, repeatability and
preview/export behavior as guards rather than a numerical appearance target.

## Established Alternatives

[Newson et al.](https://www.ipol.im/pub/art/2017/192/) provide a physically
motivated grain model and published implementation suitable for an offline
reference comparison. Their source is GPL-3.0-or-later, and the paper describes
computational costs and limitations. It is not automatically suitable for
linking or shipping in this application. No external code was copied or linked.
The existing bounded filtering method remains a separate efficient candidate;
comparing it to photographic references and the independent reference model is
necessary before another parameter change or a replacement decision.

## Next Gate

1. Identify the exact user stock, photo and settings for the unwanted cast;
   isolate tone/zone/crossover changes before adjusting the shipping look.
2. Compare particle structure alternatives on matched native-scale crops and
   real film references. Keep the established old model as a control, not an
   automatic rollback. Check preview and export before choosing a candidate.
3. Only integrate a candidate once it is visibly better and preserves predictable
   controls. Keep the current stock color profiles and user edits available.

No stock, shipping rendering, default or app build was changed in this diagnostic.
The command added to `dfee_grain_structure_assay` is research-only:

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_grain_structure_assay --parallel 2 -- /v:q
& $py tools/research_storage.py run --output test-outputs/NEW-COMPARE --limit-mib 20 -- cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_grain_structure_assay.exe --analysis-compare . 'E:/new_raws/4592278954.raf' test-outputs/NEW-COMPARE cinestill_800t
```
