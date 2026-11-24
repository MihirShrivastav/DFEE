# CineStill Scene-Emitter References

HAL-02C intentionally changes only the three CineStill 800T golden cases in the
grain-structure-enabled session suite. Original `preview_grain_structure_v1`
and HAL-02B `preview_800t_halation_v2` references remain unchanged. Maximum 8 /
mean 0.5 RGB8 tolerances are unchanged. This is authored behavior, not calibration.

These three images were copied from the final independent candidate directory:

```powershell
./cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_session_tests.exe --800t-golden-audit test-outputs/hal02c-release-golden-audit
```

Implementation is based on `967890c`: scene-response opt-in, exposure gain 3,
outer radius 48, bounded growing energy/blend, capture before normalization and
the final 2..3 compact-source contrast gate. The audit compares ALL 24 candidates against the ORIGINAL grain
structure references, not these new files. Non-800T thresholds remain enforced.
It records 18 exact cases; three Velvia cases retain the earlier documented
locality deltas (max 4/7/7, mean 0.0292882/0.042934/0.028941). CineStill deltas
for ramp/bright/lowkey: max 50/14/55, mean 0.482405/1.45678/0.270660.

Synthetic bright/lowkey renders and actual night/portrait/reflection candidate
images were inspected. The all-stock record mode was not used. New tests also
check over-white response growth, red practicals, blue-source rejection, flat
diffuse-field rejection, bloom independence, exact legacy fallback, finite
bounded composites, core preservation and single-light proxy retention.

This does not qualify the legacy-grain build, physical response accuracy,
upstream preview emitter preservation or equality between arbitrary RAW previews
and full exports. See `docs/research/2026-11-25-halation-emitter-response.md`.
