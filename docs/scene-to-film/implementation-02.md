# Implementation 02: Offline Runner Handoff

2026-11-26. Extends [Implementation 01](implementation-01.md).

## Delivered

The existing float RAW runner now supplies a `SceneInputDescriptor` and consumes
the native adapter report. No second decoder, film mapping or display render was
introduced. Existing nominal/explicit-plateau CLI behavior is retained; new
`--clip-policy auto` uses the native `observed_plateau_else_nominal_v1` selector.
The app and the existing runner's default `nominal` option are unchanged.

The native producer emits its default selection before sending CFA bytes. The
Python runner uses that choice for reconstruction, transports RGB back, and the
adapter independently checks selection against the final decode context. This
does not duplicate the selection algorithm in Python or conflate selection with
actually applying reconstruction. Explicit plateau requests remain strict.

`--reports-only` skips ACES initialization, PFM overviews/crops and PNG comparisons.
Full-size camera processing still runs, but images stay in memory/IPC. Both the
native and Python sides enforce empty review regions in this mode; Python also
checks that the native child produced only its JSON report.

## Provenance And Failure Handling

- The descriptor binds source RAW SHA-256, original CFA SHA-256, transported
  unbalanced-camera-RGB SHA-256, technical characterization, controls and worker
  identities to a processing revision. It is not labeled a SHA-256 of the final
  characterized scene buffer.
- Actual native producer, demosaicer, reconstruction worker and runner file hashes
  are recorded. Source/worker hashes are checked for changes during each handoff;
  batch source hashes are also checked. Pinned upstream source/extraction checks
  from the existing runner remain active. These are reproducibility checks, not
  signed-binary attestation or proof of calibration.
- The native producer verifies that the DCP profile, including its producer
  fingerprint, did not change between initial characterization and final processing.
- The returned contract is checked for source/revision identity, oriented size,
  signed-Y accounting, working space, selected/applied policy and threshold, worker
  identity, characterization and optional summary binding.
- Invalid evidence and reconstruction/worker errors remain errors, not nominal
  fallback. Unsupported RAW kinds stay explicitly unsupported; no Adobe route is
  invoked to make a case appear successful.

## Verification

Ten native CTests and 76 focused Python tests passed. The native IPC tool's authored
self-test exercises descriptor parsing into the adapter and deliberately rejects
a nominal selection declared applied at threshold 0.5. Python tests reject wrong
identities, thresholds and oriented dimensions, and check revision invalidation.
This negative test is authored, not another expensive malformed real-photo render.

Real-photo handoff batch:
`test-outputs/scene-input-handoff-20261126`.

| Input | Technical processing | Result |
| --- | --- | --- |
| Sony ARW | 6000x4000 CFA -> RCD -> technical DCP; oriented 4000x6000 | OFF and ON contracts verified; automatic common-ceiling threshold 1.0. |
| Fuji night RAF | 4894x3264 CFA -> three-pass Markesteijn -> technical DCP | OFF and ON contracts verified; automatic threshold float32(3839/3840), approximately 0.9997395873. |
| Canon portrait sRAW | Not a supported CFA input | Explicit unsupported result; no legacy fallback. |

Original observations and technical contexts matched between OFF/ON runs. Worker
and source hashes were stable. Below-selected-ceiling changed CFA observations:
zero in both supported cases. Sony reconstruction changed 2,457,397 CFA sites;
Fuji changed 52,053. These are estimate changes, not recovered sensor measurements.

The Fuji input contains 12,047 negative-Y samples and 217 exact-zero-Y samples in
both modes, leaving 15,961,752 positive samples for logarithmic statistics. These
are preserved and reported; the new handoff does not floor them away. This is a
real input-domain requirement for future mapping, not a reason to fabricate light
or add a scene-input clamp. Sony has 24,000,000 positive-Y samples. Both inputs
retain above-one channels; no display transform is present in this qualification.

The additional daylight lighthouse batch,
`test-outputs/scene-input-fallback-20261126`, verifies actual nominal fallback:
8256x5504 RCD input, maxima [10212,15375,12884] against nominal 15375. The selector
records unequal maxima, outside-near-nominal and insufficient-plateau reasons;
OFF and ON contracts both verify at threshold 1.0. Reconstruction changes seven
CFA sites and zero below-threshold sites. Thus an ineligible plateau remains a
readable supported RAW, rather than triggering an exception or legacy renderer.

All three guarded sessions completed under separate 16 MiB budgets. Retained:
205,495 bytes (about 0.196 MiB), 18 JSON files including guard manifests; no images
or regenerable maps to prune. Largest measured producer peak: 135,449 bytes.
Aggregate research storage: 349.41 MiB of 1 GiB, with about 20.22 GiB free on D:.
No source photos, historical visual references or global environments were changed.

## Reproduce

PowerShell from `D:\Codebases\DFEE`; use new output names when rerunning:

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_float_raw_reference dfee_scene_input_tests --parallel 4
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python -m pytest tests/test_float_raw_reference.py tests/test_raw_baseline_reference.py tests/test_exposure_audit.py tests/test_research_storage.py tests/test_halation_reference.py tests/test_xtrans_reference.py -q
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/scene-input-ipc-controls-20261126 --limit-mib 16 -- cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_float_raw_reference.exe --self-test test-outputs/scene-input-ipc-controls-20261126
python tools/research_storage.py run --output test-outputs/scene-input-handoff-20261126 --limit-mib 16 -- python tools/float_raw_reference.py --output test-outputs/scene-input-handoff-20261126 --cases sony night portrait --bounds-backport --clip-policy auto --reports-only
python tools/research_storage.py run --output test-outputs/scene-input-fallback-20261126 --limit-mib 16 -- python tools/float_raw_reference.py --output test-outputs/scene-input-fallback-20261126 --cases lighthouse --bounds-backport --clip-policy auto --reports-only
python tools/research_storage.py status
```

No server, shipping API, installer or new dependency was added. The native executable
keeps the existing `RAW NEW_OUTPUT` and `--self-test NEW_OUTPUT` CLI; the IPC additions
are additive under `dfee.float-raw-ipc.v1`. Legacy requests without a descriptor can
still produce comparison exports, but have no new contract qualification. New runner
requests always require a returned `scene_input` report or fail visibly.

## Decision And Next Gate

**Accept C2 for the tested full-frame offline scene-input boundary**, with the
explicit sRAW/analysis/spatial limitations retained. This acceptance does not
qualify arbitrary cameras, calibration, film mapping or app promotion. The generated
batch reports retain their producer-time pending-review decision; this document
records the subsequent review without rewriting generated evidence or goldens.

The supported Bayer/X-Trans handoffs are numerically accepted, not a new
visual or film-response acceptance. No actual-image appearance inspection occurred
in this reports-only run; earlier reference image reviews are not relabeled as new.
No calibration, valid-near-white safety or physical saturation guarantee is inferred.

Next is F1: research and compare established modular film exposure/development
approaches, then present a recommendation before implementing material mapping.
Keep the signed-domain problem explicit; rich analysis, user WB, sRAW coverage,
spatial reliability maps, stock calibration and app promotion are separate gates.
Do not reopen a solver or turn this boundary milestone into endless RAW tuning.
