# Implementation 18: Depth/Readout Comparison And Build Audit

Date: 2026-11-27. Branch: `scene-analysis-v2`.

Goal: test the existing tonal interaction and inventory unfinished **visible film
effects**, not build obligatory chemistry. See the current
[engine completion checklist](engine-build-status-01.md).

## What Was Tested

Implemented [review 02](readout-depth-review-02.md)'s six arms on flower, portrait,
lighthouse, reflective car and night lamp. Research-only `depth02-zero` and
`depth02-half` copy standard v2, scaling only `hue_lightness_ev`. No new response
formula, shipping profile, saved edit or app dispatch changed.

Four material variants per decode include identity; late brightness arms reuse
their material buffer. Native controls verify unchanged upstream exposed/tone/
chroma traces, exact disabled depth, black and signed/HDR safety. Python verifies
profile fields, source/analysis identity, exposure/view binding, image/trace parity
and immutability. Six arms x three regions x five cases = 90 viewed outputs.

All five baseline overview PNGs reproduce the retained standard exactly: maximum
8-bit code error **zero**. Baseline float traces and profile definitions also match.
No references were rewritten or brightness-matched.

## Photographic Findings

Reviewed all five overviews and selected native crops. Qualitative observations,
not matched film measurements:

- Flower: +1 late EV visibly pales sky, foliage and bright petals. Removing depth
  brightens selected colors more moderately; baseline retains deeper water/sky.
- Portrait: +0.5 is a useful brighter candidate; +1 looks substantially paler.
  Removing depth alone changes this skin/lighting much less than late exposure.
- Lighthouse: late EV improves structure/foreground visibility but changes sky/
  cloud depth. Depth removal alone does not independently fix shadow placement.
- Reflective car: +1 pales red paint and compressed highlights; depth removal is
  subtle. Existing highlight color accuracy is not established by this comparison.
- Night: readout lift opens shadows/source surroundings. Do not force night to
  daylight brightness. Clipped lamp core/boundary is still uncertain, not recovered.

Decision: **accept isolated controls/evidence; hold global promotion**. Do not
remove all depth or add a universal +1 EV default. Retain explicit readout EV and
the current baseline while deciding finished stock tonal targets. Stop this
ablation rather than run an unbounded flower-tuning loop. Acutance, grain or glow
cannot substitute for a considered toe/midtone/shoulder/color-depth design.

## Execution And Retention

- `test-outputs/depth-readout-five-20261127`: initial runner failure. Crop records
  intentionally lack point traces; the runner wrongly assumed otherwise. Fixed
  this, added regression coverage and pruned its incomplete PFMs from the exact
  checked owned directory. No traces were invented or image checks skipped.
- `test-outputs/depth-readout-five-final-20261127`: four completed case comparisons
  plus completed night native output. Its 64 MiB session cap stopped the process;
  master remains `running`, guard manifest records the stop. Not a complete master.
- `test-outputs/depth-readout-night-replay-20261127/report.json`: completed night
  view from the retained native report/PFMs, without another RAW decode. Explicit
  `--native-evidence` validates source/profile/analysis and reads its source without
  modifying it. Original PFMs were pruned separately only after successful review.
- Completed comparison evidence totals 31.38 MiB; zero PFMs remain in the latter
  two directories. Overviews, native crops and reports are retained.
- Four exact-hash duplicate synthetic JSON files were pruned from
  `portra-native-camera-20261127` and `portra-native-night-20261127`: each
  `color-atlas.json` (6,017,903 bytes) and `curve-diagnostics.json` (3,821,455 bytes).
  Identical retained originals are in `curve01-shadow-v2-20261127`; photographic
  evidence and plots remain. Approximately 18.77 MiB duplicate storage reclaimed.

## Regression Scope And Incidents

All **11 active native suites** pass, including ablation controls. All **four
desktop Release suites** pass with Qt/native DLL paths set and offscreen Qt.
This is not an interactive desktop smoke test, rebuild of the shipping app or
new-path promotion. Targeted runner/audit/fixture tests: **11 passed**.

The initial blanket host-Python test run failed on interpreter requirements,
absent local RAW fixtures and missing FastAPI. Tests now support explicit read-only
`DFEE_TEST_RAW_DIR` without copying RAWs. Native bridge test exports are routed to
owned temporary scratch rather than beside source photos. Server/bridge source
files with existing user edits remain untouched.

Reused the existing research venv; no global install or duplicate environment.
Added test-only FastAPI/httpx, Pillow/rawpy, ExifRead and tifffile. An unconstrained
install upgraded typing_extensions; research lock verification caught this.
Restored its required 4.15.0 and compatible FastAPI 0.116.1/httpx 0.28.1/Pydantic
2.11.10/AnyIO 4.10.0. Original scientific pins and pip consistency now verify;
the lock was not weakened. Downloads used D: build-local temporary storage and
no pip cache. Test result reports capture installed dependency versions.

The first broad venv run executed 388 tests but had five assertion failures and
nine errors, including the temporary pin conflict. A legacy preview assertion
reported width 683 versus 684; cached-JPEG assumptions also failed. These are not
accepted as new-engine correctness evidence, nor assumed to be new-engine bugs.
The subsequent broad rerun hit the aggregate artifact cap during a legacy full-
resolution export (~79.54 MiB unfinished PNG). The guard stopped it before a
complete result report. The exact test-owned PNG and its empty scratch directory
were removed. Do not claim the complete legacy app suite is green.

`tools/run_engine_regressions.py` retains compact named failures without dumping
embedded JPEG payloads. The isolated research rerun is recorded in
`test-outputs/engine-research-regressions-20261127/report.json`; its test count and
success flag are the current new-engine regression evidence: **356 passed, zero
failures, zero errors, zero skips**, 99.68 seconds. Legacy app/export
qualification remains a separate open delivery task, not a reason to alter film
curves or keep rerunning large exports without adequate storage planning.

After interrupted-export cleanup and duplicate pruning, aggregate research is
approximately 968.13 MiB with 18.48 GiB free on D:. Source RAWs and user-supplied
renders remain; no new test fixture collection or active build was deleted.

## Reproduce

Use new output directories and check aggregate storage before producers:

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_float_raw_reference dfee_scene_input_tests --parallel 2 -- /v:q
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
$env:PATH = 'C:\Qt\6.8.3\msvc2022_64\bin;D:\Codebases\DFEE\cpp_engine\out\build\windows-msvc-vcpkg\vcpkg_installed\x64-windows\bin;' + $env:PATH
$env:QT_QPA_PLATFORM = 'offscreen'
ctest --test-dir desktop/out/build -C Release --output-on-failure
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/research-tests-NEW --limit-mib 16 -- $py tools/run_engine_regressions.py --output test-outputs/research-tests-NEW --group research
python tools/research_storage.py run --output test-outputs/depth-review-NEW --limit-mib 96 -- $py tools/depth_readout_reference.py --output test-outputs/depth-review-NEW --references test-outputs/portra-native-camera-20261127/flower/report.json test-outputs/portra-native-camera-20261127/portrait/report.json test-outputs/portra-native-camera-20261127/daylight/report.json test-outputs/portra-native-camera-20261127/reflective/report.json test-outputs/portra-native-night-20261127/night/report.json
```

Reserve 96 MiB for a fresh complete photo batch including proxies, or run cases
separately when aggregate headroom is insufficient. A completed one-case native
report/PFM set can be viewed with `--native-evidence PATH` under 8 MiB without RAW
decoding. Replay leaves its source read-only. Tests selecting external RAWs use
`$env:DFEE_TEST_RAW_DIR = 'E:\new_raws'`. A complete app test run additionally
requires storage headroom for its full-resolution temporary exports; do not raise
the 1 GiB aggregate cap or spill onto C: to conceal this requirement.

These are offline commands, not endpoints or new app controls. Next product
decisions and the explicit missing-feature inventory are in the linked checklist.
