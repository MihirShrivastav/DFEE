# Grain Structure Diagnostic V1

2026-11-24. TEX-01B. Branch `scene-analysis-v2`.
Approved scope: fixed-seed diagnosis and self-run exports before proposing a
shipping grain-model change. No new noise law, stock tuning, runtime dependency,
endpoint or desktop control. Existing TEX-01A remains enabled by user acceptance;
its failed timing report and original gates remain unchanged.

## Question And Boundaries

The user's portrait renders suggest cloudy/mottled texture at larger grain sizes.
The grain-off image retains skin pores but lacks most of the background mottling.
Two custom renders hold strength 0.3 and roughness 0.5 constant while changing
size 1.0 to 1.5. Those shipping renders ALSO change the legacy seed, so they do
not isolate the same random realization. This assay separates those concerns.

The active field generator uses disc-filtered normal noise, normalization and a
roughness-dependent signed power transform. Two periodic tiles are combined on
large images. The original input/seed/filter/density behavior is preserved here.
Comments referring to Newson do not establish equivalence to the continuous-domain
Monte Carlo model or measured film microstructure.

The [Newson paper and source landing page](https://www.ipol.im/pub/art/2017/192/)
describe Monte Carlo pixel rendering and arbitrary-resolution sampling. Its supplied
code is GPL-3.0-or-later; no implementation is imported. This is a separate cost,
sampling and licensing decision, not a free replacement for our cached fields.
[Kodak E-4040, January 2025](https://kodakprofessional.com/sites/default/files/2025-07/e4040.pdf)
provides print grain indices, not a full spatial/density/channel covariance model.
Those indices alone cannot determine a physically calibrated particle generator.

## Workload

`dfee_grain_structure_assay` is an EXCLUDE_FROM_ALL diagnostic executable under
the native test build, requiring the enabled field API and OpenCV. It does not
participate in the normal app or default CTest workload. No core renderer edits.

Arguments: `ROOT RAW NEW_OUTPUT [--exports-only]`, or `--self-test`. The portrait workload is
deliberately fixed to a 4320x6480 source; unexpected geometry fails rather than
silently moving the analysis crops. Output must be a new directory.

1. Use `EngineSession` and desktop-equivalent filmic_v4/scene-analysis-v2 settings,
   Portra 800, as-shot placement, no print, default remaining controls. Export
   grain off, Auto, Custom strength 0.3/roughness 0.5/size 1.0, then size 1.5.
   Four full-resolution 16-bit sRGB uncompressed TIFFs, metadata/report embedding
   off. These are REAL shipping RAW exports with unchanged legacy reseeding.
   The source is a CR2; the actual default developer reports `developed_raw`.
   Do not call this an undeveloped scene-linear-film-stage test.
   TEX-01C also saves four native 1024-edge preview JPEGs (viewing evidence, not
   lossless pixel measurements). `--exports-only` stops after exports/previews and
   supports other RAW geometries without the portrait-specific probes.
2. Load only the grain-off export, decode exact sRGB transfer into small linear
   portrait crops, then release the full-frame TIFF allocation. Prepare fields for
   the ORIGINAL dimensions, not crop dimensions. Regrain these ROIs with the core
   field API at their full-frame coordinates. This is an ISOLATED post-pipeline
   diagnostic, not claimed to reproduce the original in-pipeline grain stage.
3. Eight authored probes: baseline 0.3/1.0/0.5; strength 0.15 and 0.6; size 0.48
   and 1.5; roughness 0 and 1; authored default 0.34/0.48/0.5. Other grain values
   come from the existing Portra profile, not a new calibration or solver model.
   Seeds 918273, 184275, 722119 are explicit Legacy-policy seeds, unchanged across
   size/roughness cases. Strength changes must preserve the exact noise samples.
4. For each of 24 probes, sample a 512-square field patch and apply grain to a
   constant linear 0.18 gray patch. Measure mean/stddev, horizontal/vertical mean
   correlation at lags 1/2/4/8/16 pixels and smoothed-variance ratios at Gaussian
   sigma 4/8, excluding a 32-pixel border. These ratios are broadness diagnostics,
   NOT frequency-bin energy, film grain index, particle diameter or realism scores.
5. For the first seed only, save three 600-square portrait ROIs (forehead,
   background, cheek) and the flat patch for each probe, plus grain-off ROIs.
   35 lossless 16-bit RGB PNGs. No full-frame float field clones or extra caches;
   existing shared field ownership and one-entry per-thread cache still apply.

## Runner And Verification

`grain_structure.py` runs one subprocess with an external deadline (default 900
seconds, configurable 1..86400). Native stdout/stderr and parent manifest are
siblings of the native output. Existing output/log/manifest paths are rejected;
failed/partial evidence is never overwritten. Timeout is a FAILED parent run,
even if the native report still says running. Exceptions/logs identify the stage.

The runner independently requires a complete native report, all four exports,
the exact 3x8 seed/probe matrix, finite valid statistics, strength-only field
invariance, original large-color plane capacity 86163456 bytes, image dimensions
and 16-bit TIFF/PNG headers. It hashes RAW, executable, diagnostic sources/profile,
report and all image files (original run 39; current portrait runs 43 including
previews, export-only runs 8). Pillow is diagnostic-only, already available locally.
Nine labeled 100% review sheets are 8-bit viewing copies; use original 16-bit files
for measurement. A complete run does not imply physical or performance acceptance.

Native self-test checks white-versus-blurred broadness ordering, constant-patch
finite behavior, sRGB roundtrip, repeated fixed-seed application and exact grain-off
identity. Python tests cover complete/failed/raw-mode boundaries, missing/duplicated
cases, invalid metrics/storage, strength invariance and output preservation.

TEX-01D adds `preview_timings` and `warm_preview_timings` to each export row.
The repeated preview must reproduce identical JPEG bytes; source preparation and
area projection have separate stages in experimental builds. These are individual
observations, not p95 editing-latency qualification. Native
`--check-source-extent RAW_OR_TIFF [adobe|legacy]` decodes draft/full and checks the
internal draft source extent against actual full output dimensions, failing loudly
on a mismatch. It does not silently infer full dimensions by doubling a draft.

Independent preview diagnostics:

```powershell
python -m unittest discover -s tests -p 'test_grain_*py'
cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_grain_structure_assay.exe --check-source-extent RAW_OR_TIFF adobe
python cpp_engine/tools/grain_preview_comparison.py --before OLD_RUN --after NEW_RUN --output NEW_COMPARISON.json --scene portrait
```

Use `--scene outdoor` for the fixed 1024x683 hood/road ROIs. This tool compares
within-view signed grain-on/off residuals and writes labeled preview/fitted-export
review sheets. It rejects existing outputs and hashes both native reports and all
compared TIFFs; neither JPEG statistics nor box/Lanczos comparisons prove exact
preview/export parity.

```powershell
cmake -S cpp_engine -B cpp_engine/out/build/windows-msvc-vcpkg -DDFEE_ENABLE_GRAIN_FIELD_EXPERIMENT=ON
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_grain_structure_assay --parallel 4
$env:DFEE_NATIVE_THREADS='4'
./cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_grain_structure_assay.exe --self-test
python -m unittest discover -s tests -p 'test_grain_*runner.py' -v
python cpp_engine/tools/grain_structure.py --binary cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_grain_structure_assay.exe --raw 'E:/new_raws/Free Raw Files - Tag @signatureeditsco 0J5A9961.cr2' --output test-outputs/NEW_STRUCTURE_RUN --timeout-seconds 900
```

## Decisions After Evidence

Compare these approaches before requesting a shipping implementation:

| Option | Benefit | Constraint |
| --- | --- | --- |
| Reduce current radius/strength | Small cost and edit scope | May hide rather than fix broad clustering; changes saved looks |
| Bounded fine/coarse structural mixture | Could retain fine texture as size grows | Authored, not automatically physical; prove cache/mean/cost bounds |
| Continuous-domain particle/Monte Carlo model | Explicit grain/pixel integration | New CPU/calibration/licensing scope; not part of this diagnostic |

Do not optimize for a broadness number alone: inspect skin/background/detail,
retain tone/chroma behavior, and later test multiple images/resolutions. No automatic
skin mask, source-noise suppression, print-seed migration, negative-density adapter,
halation rewrite or revival of PARKED spectral recovery in this slice.
Stop after one complete diagnostic matrix. If evidence is inconclusive, document
the limitation rather than repeatedly tuning until a pleasing screenshot appears.
