# Spatial Controls: Result And Run Contract

2026-11-24. Branch `scene-analysis-v2`. HAL-01 / TEX-01A.
Implementation and tests: `95d2d42`; this result is the separate evidence record.

Follow-up: the user explicitly authorized a longer benchmark deadline. The
[extended-run contract/result](2026-11-24-grain-baseline-extended.md) supersedes
the 120-second policy for new runs. This document preserves the original stopped
run as historical evidence; it is not rewritten as a success or silently retried.

## Scope And Root Cause

The user approved TEX-01A and reported barely visible app halation. The shipping
product is `desktop/`, whose controller requests `filmic_v4`, analysis v2 and
stock-relative halation controls. Both preview and export reach the native solver
and pre-curve-source/composite stages. No Python endpoint or experimental density
prototype is required by these fixes.

HAL-01: the solver used `(50 - control) * .0034`, although the UI and DTO contract
say LOWER threshold admits MORE highlights. Lowering the slider raised the actual
trigger, making attempts to reveal faint halation counterproductive. A new native
throwing test failed against the original Release engine with that diagnosis.
The corrected offset is `(control - 50) * .0034`, still clamped to [.35,.85].
The source builder independently clipped the upper threshold at .80, conflicting
with the solver's .85 ceiling; it now honors .85. The 50 neutral value retains
stock onset, except stocks whose onset was previously silently clipped at .80.
Saved non-neutral threshold adjustments intentionally render differently after
this bug fix. There is no automatic edit migration or stock-strength increase.
Zero strength still means zero halation; existing independent bloom is not
disabled by the halation strength slider. A selected film is required: the
no-stock neutral pipeline deliberately does not emulate a film material.

No new blur, full-frame allocation, pixel pass, profile tuning, automatic gain or
physical halation model is introduced. Dim scenes and strongly anti-halation-backed
stocks can legitimately have little visible halo. This is a reproduced control
bug, not proof that it explains the user's exact unprovided photo/settings.

## Export Report API

Additive JSON field: `render_plan.material_effects.halation_threshold` is a finite
number in working linear-luminance units, after stock-relative resolution and
solver clamping. It accompanies existing `halation_strength`, radii and colors,
making unexpected source selection traceable. No request schema/default, endpoint
or server startup behavior changed. `SolverControls.halation_threshold` remains
0..100, neutral 50; `halation_strength` remains 0..200, neutral 100.

## Grain Baseline: STOPPED / Incomplete

The original renderer was rebuilt from source with `--clean-first` before
capturing any grain output. The test harness is new; no grain implementation was
changed. One OpenCV and OpenMP thread; fixed seeds and three input patterns
(flat .36, 0..1 ramp, deterministic textured patch), mono/color; grain-off exact
checks; complete f32 fixture dumps and FNV-1a checksums. Ten cold cache misses
(changed explicit seed), thirty warm calls per geometry/color pair.

An external parent killed and joined the process at the fixed 120-second total
deadline. No COMPLETE marker exists. Last completed sample: 4096x3072 mono warm
iteration 18 (of 0..29). Largest color case never began. No settings, limits,
corpus or acceptance gates were changed afterwards. TEX-01A extraction did NOT
start. This is an incomplete assay, not a renderer failure or a new image-quality
verdict. Grain model, seeds, cached planes and stock appearance are unchanged.

Completed phase p95 observations (milliseconds, not app latency guarantees):

| Geometry | Mono Cold | Mono Warm | Color Cold | Color Warm |
| --- | ---: | ---: | ---: | ---: |
| 512x512 | 24.822 | 18.226 | 36.417 | 18.187 |
| 2048x2048 | 391.860 | 292.066 | 699.316 | 305.765 |
| 2304x2176 | 554.653 | 490.965 | 1086.730 | 378.516 |
| 4096x3072 | 1153.120 | incomplete | not run | not run |

Each timed call includes rendering/output allocation, but not hashing or disk IO.
The total deadline includes input preparation, checksums and fixture writes.
CSV `peak_working_bytes` is Windows PROCESS cumulative peak working set for this
single process, NOT unique persistent field storage or isolated per-case peak.
Highest recorded value 396025856 bytes; there is no measured before/after memory
gate or speedup because there is no candidate. Mono shared planes must still be
counted once in any future field-storage accounting. Thread count is an explicit
assay policy, not the app's default CPU parallelism.

Evidence: ignored `cpp_engine/out/build/tex01a-baseline-20261124/` (events CSV,
21 exact f32 fixtures), with sibling `.stdout.log` and `.stderr.log`. Preserve
these partial artifacts; never overwrite them with a success run. Fresh runs
require an unused directory. The original baseline binary has subsequently been
rebuilt for HAL-01; its grain function source is unchanged.

## Commands And Verification

From repository root, existing configured MSVC/vcpkg builds:

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_spatial_tests dfee_session_tests --parallel 4
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release -R 'dfee_spatial' --output-on-failure
cmake --build desktop/out/build --config Release --target DFEE --parallel 4
& ./desktop/out/build/Release/DFEE.exe
```

`dfee_spatial_tests --grain-baseline NEW_DIRECTORY` is the offline assay interface,
not an app feature or a CTest default. It rejects existing directories and checks
its 120-second budget between operations. A caller MUST also impose an external
120-second process deadline to bound an operation itself. The original run used
PowerShell `Start-Process -WindowStyle Hidden`, redirected logs, `WaitForExit(120000)`
and `Stop-Process`/`WaitForExit` on deadline. No rerun is prescribed in this result.
The harness pins OpenCV/OpenMP threads to one; export/session tests additionally
use `DFEE_NATIVE_THREADS=1` for repeatable comparisons.

Validation completed:

- New throwing native checks pass: UI direction, stock-neutral onset, visible warm
  ring, strength response, exact all-off no-op and the .85 source threshold.
- Session checks pass for analysis v2 / CineStill 800T: low/high/low threshold,
  uncompressed proxy/export agreement, desktop preview agreement, cache reuse and
  resolved report onset. Low/high threshold red-channel sums are 326913 / 321122
  on the fixed 160-square fixture. These are diagnostic image sums, not chemistry
  measurements or a real-film accuracy score.
- All NINE Release CTest targets pass (17.24 seconds). New checks throw in Release;
  existing assertion-only tests retain their historical Release limitations.
  No full Debug suite result is claimed; legacy TEST-01 remains open.
- Initial full-suite comparison detected Velvia's intentionally corrected authored
  .84 onset. A separate audit found all 21 unaffected default references byte-exact.
  Each old Velvia reference was independently reproduced byte-exact by requesting
  the old .80 onset through the corrected controls. Only the three Velvia references
  were updated from audited output. Their old/new max/mean 8-bit differences are
  ramp 9/.050113, bright 6/.069019, lowkey 8/.049471. Tolerances were not changed.
  Audit source candidates: `cpp_engine/out/build/hal01-golden-audit-20261124/`.
  `dfee_session_tests --halation-golden-audit NEW_DIRECTORY` preserves originals
  and validates unaffected output plus old-onset reproduction before writing
  Velvia candidates; it is not a general reference-regeneration command.
- Qt desktop Release `DFEE` target rebuilt successfully. Existing MSVC getenv /
  nodiscard and optional Qt Vulkan/QML configuration warnings were not suppressed.
- Offscreen desktop smoke with the real `E:/new_raws/0905196799.nef`, CineStill
  800T, four native threads and private test catalog/settings completed with
  `UISCRIPT DONE failures=0`. Native preview completion was logged after each
  threshold change, and both requested control values were asserted. Screenshots
  were visually inspected; the actual photo canvas changes (absolute per-channel
  8-bit mean [.5924,.3325,.4539], maxima [55,26,27]). This proves the app responds
  on that RAW, not calibrated appearance or the user's original faint-halo case.
  Artifacts: ignored `hal01-raw-threshold-{low,high}.png` in the build directory.
  Qt offscreen logged a fallback font-directory warning, not a render failure.

No full-size RAW export visual comparison or installer rebuild was performed.

## Next Work / Stop Rules

1. Finish HAL-01 verification and inspect the user's exact faint-halo case before
   declaring general halation visual acceptance (HAL-02).
2. Review assay thread/workload policy against its 120-second cap. Do not simply
   extend the cap, lower samples or implement extraction without a fresh reviewed
   verification plan. Preserve old evidence and renderer.
3. Once qualified, extract existing grain fields with explicit full-frame identity
   and integer coordinates, exact legacy parity, no duplicate caches. No automatic
   migration of shipping seeds or arbitrary-zoom claim.
4. Only then review a density-conditioned grain law with material-domain fixtures
   and visual comparison. Current filtered/distribution-shaped noise is useful but
   not calibrated film microstructure; no realism improvement is claimed here.

The spectral recovery segment remains PARKED. No installer rebuild is part of this
slice unless separately performed and recorded.
