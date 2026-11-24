# TEX-01F Grain Control Response

## Goal And Compatibility Decision

User approved the [control-response plan](2026-11-24-grain-control-response-plan.md).
Restore useful strength/size/roughness response without discarding TEX-01C's fine
structure, boosting only the preview, or using laptop timing as a release veto.

This is an intentional pre-beta mapping correction in the enabled structure model
on `filmic_v4`, not a new pipeline ID. Saved manual edits above the anchored ranges
will render differently. No migration promises pixel preservation for those edits.
Authored stock defaults remain anchored: strength <=0.6, size <=0.65, and roughness
0.35-0.65 retain the previous mappings (including the existing weak kernel mixture
response within that roughness band). All current stock defaults fit those bounds.
Legacy structure-OFF code remains unchanged. This is still an authored approximation,
not physically calibrated grain or evidence of matching a particular film scan.

## Changes

- Strength retains the old curve through 0.6, then continues its tangent slope.
  The safety ceiling rises from sigma 0.115 to 0.297 by strength 2; it no longer
  erases the whole upper control range on midtones. Both input and headroom stay
  bounded. Clear highlights and blocked shadows retain their existing taper.
- Size adds a quadratic upper-range term after 0.65 to the existing fine/coarse
  kernel. Default kernel bounds are also preserved; upper sizes get bounded extra
  support. No extra low-frequency field or whole-frame grain plane is introduced.
- Roughness outside the default band applies a bounded rational distribution
  reshaping, followed by zero-mean/unit-variance normalization. Lower roughness
  evens the texture; higher roughness emphasizes sparse stronger excursions.
  The work happens only during field generation, not each strength edit.
- Source-coordinate sampling, preview area integration, tile sizes, deterministic
  seeds, cache identity and stock-dependent tone/chroma response remain in place.
  Strength remains outside the field-cache key; a new regression explicitly
  requires shared storage across strength changes.

## Baseline And Candidate Evidence

`--control-sweep` regrains an existing grain-off TIFF using fixed seed 918273. It
saves source-coordinate crops, projected 2048px detail images, flat-patch residual
metrics at linear tones 0.02/0.18/0.6, field correlation and fourth moments. It
isolates controls AFTER export and is not full-pipeline preview/export parity.

Portrait evidence: `test-outputs/tex01f-portrait-baseline`,
`tex01f-portrait-candidate` (rejected broad size), `tex01f-portrait-final`.
For the linear 0.18 flat patch:

| Strength | Baseline Residual Stddev | Final Residual Stddev |
| --- | --- | --- |
| 0.6 | 0.020828 | 0.020852 |
| 1.0 | 0.020828 | 0.030395 |
| 1.5 | 0.020828 | 0.042506 |
| 2.0 | 0.020828 | 0.054897 |

Baseline upper strength was exactly flat on this patch. Final 2.0/0.6 ratio is
2.63. The tiny 0.6 difference in this table comes from its size-1 kernel changing,
not a strength mapping change. Default crop AND projected detail PNG files remain
byte-identical to the baseline.

At fixed strength 0.6, size 0.48 -> 2 changes source lag-4 correlation from
-0.0071 to 0.2699. First candidate size 2 looked too cloudy in the skin crop;
reducing the expansion coefficient 0.65 -> 0.35 reduced sigma-4 blurred variance
ratio from 0.2567 to 0.1027 on this portrait. These are pixel-scale metrics, not
resolution-independent physical measurements. On the 6048px outdoor source,
the same final size-2 ratio is 0.2327; do not apply the portrait's fixed-pixel
threshold across different source widths.

At size 1, roughness 0 -> 1 changes field fourth moment 2.4334 -> 3.7215, while
the midtone residual stddev changes only 0.020791 -> 0.020912. This establishes
a distribution change rather than a duplicate strength knob. The higher
roughness response is intentionally less dramatic than size/strength and remains
partly filtered at small preview scales. Field energy normalization is not proof
of perfect nonlinear output mean preservation; flat-tone regression bounds remain.

Outdoor sweep: `test-outputs/tex01f-outdoor-sweep`, reusing the previous grain-off
export of `0905196799.nef`. Strength 0.6 -> 2 residual stddev is 0.020700 -> 0.054503;
roughness fourth moment is 2.3826 -> 3.6701.

## Actual App And Exports

- Native Release build, all nine CTests, all 38 Python grain runner tests pass.
  All 24 existing ordinary preview goldens are bit-exact; no references changed.
  Three-seed tests cover shadow/midtone/highlight strength monotonicity, mean shift,
  size correlation, roughness distribution/energy, determinism and cache reuse.
  The initial spatial check sampled lag 2 at 2048px, outside the fine endpoint's
  subpixel scale, and failed. It now checks adjacent-pixel correlation at that
  reference width with the same +0.25 minimum difference; it passes all three seeds.
- Desktop Release rebuild succeeds. Existing extreme-grain/zoom/Fit script passes.
  New `v2_grain_controls.script` captures each control separately at 400% zoom,
  with zero script failures. Final captures:
  `C:/Users/mihir/AppData/Local/Temp/filmlab-ui-64c126615b0d41979aefec596a43c574`.
  Visual inspection distinguishes stronger/coarser texture and roughness character.
- On the UI skin crop (x580:690, y280:480), residual stddev against the grain-off
  capture is 3.0067 -> 7.8517 for strength 0.6 -> 2 at size 1, and 9.4069 ->
  9.3032 for roughness 0 -> 1 at size 2/strength 1 (8-bit screenshot units).
  Grain-off capture:
  `C:/Users/mihir/AppData/Local/Temp/filmlab-ui-39f8759a14004a2bb81ab0b5810f61cb`.
- Actual full-pipeline RAW exports plus lossless 2048px detail previews at default,
  middle (1/1/0.5), maximum (2/2/1) complete for portrait `0J5A9961.cr2` under
  `test-outputs/tex01f-portrait-renders`. TIFFs are 4320x6480, RGB16. Default TIFF
  is byte-identical to the earlier TEX-01D default. Maximum export crop inspected.
- Additional full exports complete for `DAO_5332.nef`, which is another portrait,
  NOT the old outdoor source. Its folder `tex01f-outdoor-renders` was misnamed;
  retain the report's actual input path rather than treating that folder name as
  evidence. Those 3280x4948 outputs must not be compared with old 6048x4032 defaults.
- Original outdoor `0905196799.nef` default TIFF is byte-identical to TEX-01D.
  Its first multi-setting run under `tex01f-reference-outdoor-renders` completed
  default, then safely failed the existing export-memory preflight on middle
  (estimated peak and safe budget both rounded to 1.4 GB). Do not erase that report
  or present the multi-setting run as a pass. No budget override or process killing.
  Retrying cases in fresh processes succeeded: `tex01f-reference-outdoor-maximum`
  and `tex01f-reference-outdoor-middle`, each with a completed report, full
  6048x4032 RGB16 TIFF and 2048px detail PNG. Maximum export crop/detail inspected.
  The offline tool now supports selecting one setting, and scopes sessions per case
  to avoid retained session data consuming the next case's available headroom.
  This is diagnostic isolation, not a change to production export memory handling.
- Installer unchanged. No end-to-end Lightroom save/return test is claimed here.

## Efficiency, Commands And Open Work

No extra persistent field planes: the established tiled color storage ceiling
remains 86,163,456 bytes. The stronger size kernel costs more on a cold size change;
roughness extremes add a cheap rational pass plus normalization during generation.
Warm strength edits reuse the field and projection. No overall speedup is claimed;
no timing qualification loop or old 120-second benchmark limit is reinstated.

No endpoint or Python/server API was added. Native offline CLI additions:

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_grain_structure_assay --parallel 4
./cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_grain_structure_assay.exe --control-sweep . test-outputs/tex01d-portrait-integration-20261124/raw_off.tif test-outputs/NEW-SWEEP
./cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_grain_structure_assay.exe --control-renders . 'E:/new_raws/Free Raw Files - Tag @signatureeditsco 0J5A9961.cr2' test-outputs/NEW-RENDERS
./desktop/tests/run_ui.ps1 -Script desktop/tests/ui/v2_grain_controls.script -SampleA 'E:/new_raws/Free Raw Files - Tag @signatureeditsco 0J5A9961.cr2' -TimeoutSec 240
./desktop/out/build/Release/DFEE.exe
```

The optional trailing `default`, `middle` or `maximum` argument on
`--control-renders` isolates one case in a fresh process. With no argument, all
three run with separate sessions. Invalid setting strings are rejected before
creating the output directory (verified). The native assay self-test also passes.

CLI output directories must be new. Native exceptions log failure text and persist
failed status/error in `report.json`. New reports label the control mapping
`tex01f_anchored_v1`; early outputs above predate that metadata-only label addition.

Next: user visual review at defaults and separate manual controls. Maximum manual
grain is intentionally aggressive and coarse, especially on smooth painted
surfaces; passing response tests is not visual acceptance or proof of photographic
realism. Keep that distinction when deciding further texture changes.
True native-resolution ROI, before/detail parity and
2048px draft ceiling remain open TEX-01E work, not solved by this mapping update.
