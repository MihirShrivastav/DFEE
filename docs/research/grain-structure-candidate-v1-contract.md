# TEX-01C Structural Candidate V1

2026-11-24. Implementation approved after
[the diagnostic and bounded proposal](2026-11-24-grain-structure-result.md).
Historical TEX-01C status: PARKED / NOT QUALIFIED after the
[completed evaluation](2026-11-24-grain-structure-candidate-result.md).
The following is the frozen original run contract, not current enablement status.
TEX-01D preserves this kernel, adds source-area preview sampling and frame-invariant
loop hoisting. The user explicitly accepts laptop timing as non-blocking and
requests integration; structure default/header are now ON. See the
[current integration decision and checks](2026-11-24-grain-integration.md).

## Frozen Model And Boundary

`DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT` is a default-OFF public CMake definition;
header fallback is 0. ON requires `DFEE_ENABLE_GRAIN_FIELD_EXPERIMENT=ON`.
No runtime toggle, stock calibration, seed migration or saved-look change.
The experimental include is reached only through the existing reusable field.
The ordinary desktop CMake cache remains OFF for this new structural flag.

One combined kernel, using the SAME existing normal-noise draws and RGB mixing:

- q = sqrt(clamp(size, 0.05, 2)); s = max(width/2048, 0.35).
- Fine sigma = clamp((0.24 + 0.16*q)*s, 0.30, 1.80).
- Coarse sigma = min(fine_sigma*(1.60 + 0.35*q), 3.20).
- Gaussian fine/coarse kernels share radius ceil(3*coarse_sigma), each sum-normalized.
- Detail weight d = clamp(0.82 + 0.08*clamp(roughness,0,1) - 0.04*q/sqrt(2), 0.75, 0.92).
- Combined kernel = d*(fine-coarse) + (1-d)*coarse; normalize its L2 norm.

The negative broad term suppresses cloudy structure while the bounded coarse term
retains some low-frequency variation. This is an AUTHORED approximation, not measured
emulsion, continuous-domain Monte Carlo, or material-negative density. Do not import
third-party code. Roughness changes the mix continuously, not the old signed-power
branch. Support remains discretized to pixels; no arbitrary zoom integration claim.
The size/sigma clamps are deliberate bounds, not a physical film-format calibration.

Existing wrap-padding, two tile periods, normalization, mono aliases, cache keys/
ownership, tone-amplitude envelope, channel correlation and output application remain.
No second persistent cache, full-frame field buffer, extra per-pixel sampling,
analysis mask or logging in pixel loops. Fine/coarse combination happens on a SMALL
kernel before the existing convolution. Generation temporaries and retained old
fields still require measured memory accounting. Cache quantization remains 0.001.

## Fixed Verification

Before candidate build, preserve the enabled legacy spatial/memory binaries and
run the COMPLETE existing 8-case / 24-fixture / 10-cold / 30-warm corpus, single
OpenCV/OpenMP thread, external 900-second deadline. Compare legacy fixtures exactly
against the prior frozen baseline. Do not compile concurrently with measurements.
This fresh complete cost baseline is the reference for the structural candidate;
the prior TEX-01A timing exception does not carry over to another regression.

Candidate gets the SAME complete corpus and budgets: cold p95 <= max(1.10*old,
old+5ms); warm <= max(1.05*old,old+1ms); measured private/resident/peak growth <=2MiB
through paired one/two calling-thread replacement and exit audits. No sample/gate
changes or rerun-until-pass loop. Stop and document a failed cost/appearance gate.

The new appearance is intentionally not bit-exact. `grain_candidate_cost.py` reads
two independently validated COMPLETE reports, calls the unchanged comparison helper,
and reports COST ONLY separately. It preserves the original `exact_fixtures=false`
and failed extraction-parity verdict; it never rewrites either report or calls
an intentional appearance difference a parity pass. Functional/visual acceptance
and legacy fallback verification remain separate mandatory checks.

Keep existing throwing spatial tests: ROI across both tile boundaries, cold/warm
determinism, cache ownership/lifetime, invalid inputs, mono neutrality and grain-off
identity. New candidate tests require finite zero-mean/unit-variance fields and
roughness 0/epsilon/1 continuity after forced cache eviction. Run scoped Debug too.
Do not rewrite legacy golden images to accommodate an unaccepted candidate: those
goldens test default looks and must still pass when the structural flag is OFF.
Candidate functional scope excludes only legacy appearance goldens, not invariants.

Run the preserved portrait diagnostic once with the candidate and review fixed-seed
skin/background crops. Also export an outdoor RAW and native previews with grain
off/default/custom sizes. The assay now accepts `--exports-only` (no fixed portrait
ROIs), saving four full TIFFs plus four 1024-edge preview JPEGs. Compare candidate
and legacy at the SAME resolution/view; JPEG/downsizing prevents pixel-exact noise
comparisons. RAW grain-off exports must still match legacy. No preview/export
equivalence claim from visual similarity alone.

```powershell
cmake -S cpp_engine -B cpp_engine/out/build/windows-msvc-vcpkg -DDFEE_ENABLE_GRAIN_FIELD_EXPERIMENT=ON -DDFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT=ON
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_spatial_tests dfee_grain_structure_assay dfee_grain_memory_assay --parallel 4
python cpp_engine/tools/grain_baseline.py --binary cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_spatial_tests.exe --output cpp_engine/out/build/NEW_CANDIDATE --timeout-seconds 900
python cpp_engine/tools/grain_candidate_cost.py --candidate cpp_engine/out/build/NEW_CANDIDATE/report.json --reference cpp_engine/out/build/NEW_REFERENCE/report.json --output cpp_engine/out/build/NEW_COST.json
$env:DFEE_NATIVE_THREADS='4'
python cpp_engine/tools/grain_structure.py --binary cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_grain_structure_assay.exe --raw 'E:/new_raws/0905196799.nef' --output test-outputs/NEW_OUTDOOR --exports-only --timeout-seconds 900
```

After evaluation, restore the normal native cache to structural OFF and reusable
field ON; rebuild/test normal Release targets. Desktop/installer remain unchanged.
Record all failed evidence, timings, appearance observations and remaining gaps.
Any enablement is a separate explicit decision after the results are reviewed.
