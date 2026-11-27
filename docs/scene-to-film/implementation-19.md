# Implementation 19: Native Finished-Tone Trial

Date: 2026-11-27. Branch: `scene-analysis-v2`. Offline research only.

## Decision And Scope

**Accept the candidate as the next offline tonal foundation; hold app/default
promotion and final Portra acceptance.** The existing standard remains available
and unchanged. This is an authored appearance decision, not measured Portra 800
sensitometry. No new solver, camera-color correction, saturation rule, spatial
effect, automatic exposure or second display transform was added.

In plain English: the curve opens dimmer parts of the photograph while treating
bright areas differently, instead of lifting everything with one brightness
adjustment. It makes the existing color work easier to judge. It does not finish
the stock profile or recover detail from blown highlights.

## Implementation And Qualification

`authored_finished_tone01()` copies standard v2's palette, color depth and casts,
replacing only the thirteen tone knots from the unchanged
[authored target](finished-tone-targets-01.md). The offline native producer exposes
recipe `finished-tone01`; its synthetic controls are in a separate additive JSON
field so existing strict control consumers retain their original key set.

`tools/finished_tone_native_reference.py` runs that producer and retains a compact
control report. The independent SciPy reference verifies the profile, values,
derivatives, finite differences, joins and neutral tone-only RGB. Missing/nonfinite
samples and altered palette controls fail visibly. Exact black, disabled bypass,
signed/HDR samples, locality, source immutability and unit-slope tails are tested
in native code. Unit tails are not an asymptotic chemical shoulder.

Native/reference maximum errors:

| Quantity | Maximum error |
| --- | ---: |
| Curve value | 1.78e-15 EV |
| Analytic derivative | 4.44e-16 |
| Finite-difference derivative | 9.46e-7 |
| Neutral tone-only float RGB | 0, exact |

All eight authored neutral target bands and the composite middle-slope band pass.
These are neutral controls, not proof of colored-highlight behavior. The native
candidate preserves the exact standard palette/depth parameters. Photographic
sample traces additionally verify the expected tone-only scaling through the
downstream stages; the final nonlinear view need not preserve viewed chroma.

All **11 active native suites pass** (33.34 seconds); **32 focused Python tests
pass**. The broader research suite passes **363 tests, zero failures/errors/skips**
in 88.41 seconds: `test-outputs/finished-tone-regressions-20261127/report.json`.
Its nested storage-guard rejection messages are intentional storage tests, not a
failed outer research session.
No shipping desktop rebuild or interactive app qualification is claimed. The
legacy app/export failures recorded in implementation 18 remain separate open work.

## Five-RAW Photographic Findings

One full-size decode per case; same inverse-ColorMatrix/Bradford camera route,
fresh bound analysis, explicit input placement and pinned ACES 2.0 SDR view.
Film EV and view EV remain zero. Arms, left to right:

1. A: unchanged standard, readout 0 EV.
2. B: unchanged standard, readout +0.5 EV.
3. C: finished-tone candidate, readout 0 EV.

Five overviews and all ten native-proxy-scale crops were actually inspected.
Every retained standard overview matched its earlier PNG with **zero code-value
error**, and the retained standard profiles/float traces matched exactly.

| Case / input placement | Visual finding |
| --- | --- |
| Flower / +2 EV | C opens lower foliage and flower body without the same across-the-board lift as B. Cyan water and red/yellow petals remain distinct; no new edge halos or banding seen. The palette is still authored, not a demonstrated Portra match. |
| Portrait / +1 EV | C opens skin and hair while keeping facial modeling. Skin texture remains visible in the crop; no new abrupt hue boundary seen. One complexion under one setup does not qualify all skin. |
| Lighthouse / +2 EV | C opens lower terrain while retaining more sky/cloud tonal separation than B. White walls and dark roof remain separated. Exposure is still deliberately placed, not camera calibrated. |
| Reflective car / +2 EV | C opens paint/body and ground without uniformly paling the upper reflections. Reds are still very strong; cyan chrome reflections and valid-color accuracy remain profile-review questions, not resolved by this curve. |
| Night / +1 EV | C opens signs and surroundings while preserving a dark scene. The clipped lamp core remains featureless and its boundary uncertain; no new purple cast or detached outline seen. Existing source noise is not newly added grain. |

This is a bounded appearance improvement, not a universal brightness policy.
There was no second tuning pass or per-image coefficient fit. No acutance, grain,
halation or bloom was used to disguise tone/color problems.

## Evidence And Retention

- `test-outputs/finished-tone-native-20261127/native-controls.json` and
  `verification/report.json`: current native qualification. The bulky generated
  self-test JSON was pruned after compact extraction and verification; its hash
  remains in the compact report.
- `test-outputs/finished-tone-five-20261127/report.json`: **complete**, five cases,
  153.37 seconds end to end. Retained reports and fifteen comparison PNGs total
  **14.01 MiB**. Each case has `overview-finished-tone.png`,
  `crop0-finished-tone.png` and `crop1-finished-tone.png`.
- All 62 regenerable PFM proxies were pruned after validation; **zero PFMs remain**
  in the new photographic output. Native reports, commands and source identities
  remain. No source photo, old comparison or active build was removed.
- Producer reports intentionally say visual review `pending` at generation time;
  this document is the subsequent human/agent review record, not an automatic
  rewrite of immutable numerical evidence.

The batch used a 52 MiB session cap (46.00 MiB recorded peak), within the existing 1 GiB aggregate limit and
5 GiB free-space reserve. Immediately after photographs, aggregate research was
983.68 MiB with 18.44 GiB free on D:; the same rounded values held after regression
completion. No duplicate environment or C: spill.

## Reproduce

From `D:\Codebases\DFEE`, use new output directory names. Commands below are
offline tools, not app endpoints or new saved-edit controls:

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_float_raw_reference dfee_scene_input_tests --parallel 2 -- /v:q
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/tone-native-NEW --limit-mib 16 -- $py tools/finished_tone_native_reference.py --output test-outputs/tone-native-NEW
python tools/research_storage.py run --output test-outputs/tone-photo-NEW --limit-mib 52 -- $py tools/depth_readout_reference.py --output test-outputs/tone-photo-NEW --experiment finished-tone --qualification test-outputs/tone-native-NEW/verification/report.json --references test-outputs/portra-native-camera-20261127/flower/report.json test-outputs/portra-native-camera-20261127/portrait/report.json test-outputs/portra-native-camera-20261127/daylight/report.json test-outputs/portra-native-camera-20261127/reflective/report.json test-outputs/portra-native-night-20261127/night/report.json
python tools/research_storage.py run --output test-outputs/tone-tests-NEW --limit-mib 16 -- $py tools/run_engine_regressions.py --output test-outputs/tone-tests-NEW --group research
python tools/research_storage.py status
```

The photograph command rejects stale target/control/native hashes or failed
qualification. Do not rerun merely to regenerate the retained comparisons; check
aggregate headroom first. Processing is sequential to avoid competing RAW IPC
workloads and unnecessary peak memory/artifacts.

## Next Gate And Open Issues

Freeze this tonal candidate for the next bounded color/depth and exposure sweep;
compare nominal and neighboring film exposures without hidden per-photo fitting.
Judge strong reds/yellows, cyan blues, deep-color separation, skin and colored
highlight compression together. Add a capability only if these tests expose a
specific engine gap. Then test a different stock family before authoring all 33.

Still open: illumination character, reversal/monochrome behavior, acutance/softness,
new-path spatial effects, full-resolution preview/export parity and performance,
Canon sRAW support, capture-reliability limits and versioned app/persistence
integration. See the [engine checklist](engine-build-status-01.md). None of these
was silently delivered by replacing a tone curve.
