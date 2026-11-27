# Implementation 17: Native Camera Color Handoff

Date: 2026-11-27. Branch: `scene-analysis-v2`.
Implementation commit: `0c45023`.

Decision: **accept the inverse ColorMatrix/Bradford route for the native offline
character pipeline**. This is not desktop-app promotion, exact Portra calibration
or exposure calibration. The existing app, saved edits and stock profiles are unchanged.

## What Changed

The existing technical developer now accepts an explicit `SceneColorRoute`.
Its original three-argument API retains `ProfileMatrix` behavior; the added
four-argument API can select `InverseColorMatrix`. The selected matrix operates
directly on camera RGB, avoiding a second pass through rounded technical pixels.
It preserves signed/HDR values, declared exposure and black; no tone, HueSat look,
highlight whitening, grain or bloom is introduced by this conversion.

The established method and reuse decision are documented in
[camera-color review 01](camera-color-review-01.md) and
[stage v1](camera-color-stage-v1.md). This is an explicit selection of the existing
inverse matrix/Bradford machinery, not a new camera solver.

`dfee.camera-color-selection.v1` records requested/applied route, direct application
before analysis, and absence of clipping or look/tone processing. Original profile
capabilities remain truthful even when its forward matrix is not selected.
The context participates in scene identity. Analysis is recomputed from corrected
pixels; tests reject reuse of the old analysis when rendering the new scene.

`tools/portra_color_reference.py` now defaults to `inverse-color-matrix`.
`tools/float_raw_reference.py` and the native producer retain `profile-matrix`
defaults for existing consumers. Both routes remain explicit comparator choices.
No shipping dependency, binding or server migration is part of this change.

## Verification

- Seven RAWs, five manufacturers, seven models: direct native matrices match the
  independent Python matrix expectation to maximum absolute error 8.89e-16.
- Full-frame camera-coordinate round-trip error is at most 9.82e-8. All seven
  fresh analysis statistics match the corresponding corrected full-frame scene.
- Flower, portrait, daylight lighthouse, reflective car and night lamp: 90 output
  records retain exactly the previous native film parameters and input/film/
  readout/view EV controls. The pinned ACES view, source CFA hashes and WB gains
  also match. Scene revisions change and analysis revisions match the new scene.
- Native controls cover default compatibility, independent matrix expectations,
  exact black, signed/HDR values, exposure, immutable input, creative-setting
  independence and rejection of stale analysis.
- All 11 native CTest suites and 148 Python tests pass. Optional Matplotlib is
  unavailable in the shared environment; none of these tests or render outputs
  relies on it. No test was skipped to accommodate a dependency conflict.
  The TIFF-based camera suite uses host Python's existing tifffile installation;
  the general runner suites use the shared venv. An initial combined invocation
  in the venv failed on missing tifffile and was rerun successfully in these
  respective environments, without changing global packages or duplicating them.

## Photographic Review

Reviewed six-way overviews and selected native-scale crops, separately from the
numeric gates. Flower reds/yellows and water/sky blues are visibly restored versus
the rejected muted baseline without changing Portra parameters. The user approved
that improvement. Portrait skin retains warm gradation; stronger curve variants
deepen shadows. Lighthouse retains cloud detail and stronger blue separation, but
still looks dark at the unchanged authored placement. Chrome/red paint remains
strongly saturated, and highlight color accuracy is not established.

Night sources remain localized rather than producing new sign-wide glow. The
native-scale lamp crop is pale/clipped with a sharp inner boundary; this is not
recovered source detail and is not a passed highlight-accuracy gate. No halation
or highlight treatment was changed here. Existing Canon pink specular uncertainty
and unsupported Canon sRAW also remain open.

Accept the handoff, not a final stock look. Do not infer that more saturation or
microcontrast is the next general fix. Next gate: a bounded tone/readout review
with the corrected input held fixed, separating scene placement, film response
and final viewing, before further Portra profiling or app migration.

## Reproduce

Use the active build and shared research Python, not a cloned environment:

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_float_raw_reference dfee_scene_linear_tests dfee_scene_input_tests dfee_tests dfee_spatial_tests dfee_analysis_tests dfee_density_tests dfee_density_output_tests dfee_independent_material_tests dfee_session_tests --parallel 2 -- /v:q
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe -m unittest tests.test_raw_view_diagnostic tests.test_raw_baseline_reference tests.test_character_exposure_reference tests.test_character_foundation_reference tests.test_research_storage tests.test_portra_color_reference tests.test_curve_reference tests.test_float_raw_reference tests.test_raw_exposure_reference tests.test_exposure_audit tests.test_halation_reference tests.test_scene_film_pipeline_reference
python -m unittest discover -s tests -p 'test_camera_color*.py'
python -m unittest discover -s tests -p test_raw_profile_audit.py
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/camera-native-review-NEW --limit-mib 16 -- python tools/camera_color_reference.py --output test-outputs/camera-native-review-NEW --native-reports test-outputs/camera-color-seven-20261127/report.json test-outputs/camera-color-six-20261127/report.json
python tools/research_storage.py run --output test-outputs/portra-native-review-NEW --limit-mib 96 -- cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe tools/portra_color_reference.py --output test-outputs/portra-native-review-NEW --cases flower portrait daylight reflective night --mode curve01 --camera-color inverse-color-matrix
```

Outputs must be new directories. `--camera-color profile-matrix` selects the old
input comparator. The native producer also accepts
`dfee_float_raw_reference RAW NEW_OUTPUT --camera-color inverse-color-matrix`;
it uses the existing IPC adapter, not a standalone photo-export CLI.

## Evidence And Retention

- `test-outputs/native-camera-integration-20261127/report.json`: completed seven-
  camera qualification, reports only, 124.11 seconds.
- `test-outputs/portra-native-camera-20261127`: completed flower, portrait,
  daylight and reflective case reports/comparisons. Its master remains marked
  `running` because the original process was interrupted during night output;
  it must not be represented as a completed five-case batch.
- `test-outputs/portra-native-night-20261127/report.json`: completed night retry,
  34.73 seconds, six unchanged controls and native-scale crops.
- Interrupted night PFMs were pruned only from that exact owned technical output
  directory after checking its absolute path and reparse attributes. Completed
  cases prune their proxies automatically. Reports and selected comparisons remain;
  no RAW, active build, user reference or old baseline was removed or rewritten.
- Storage before new producers: 877.37 MiB; after review/partial-proxy cleanup:
  950.61 MiB aggregate, 18.55 GiB free on D:. Remains below 1 GiB/above 5 GiB reserve.

In plain English: the film engine now receives better camera color, and its
analysis describes that same corrected image. The stronger flower colors are not
a hidden saturation tweak. Remaining brightness and stock-character choices can
now be evaluated without compensating for the rejected camera baseline.
