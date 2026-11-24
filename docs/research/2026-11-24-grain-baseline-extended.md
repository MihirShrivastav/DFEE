# Grain Baseline: Extended Deadline

2026-11-24. TEX-01A. Branch `scene-analysis-v2`.
Runner/native deadline implementation and contract tests: `b93ac7f`.

The user explicitly authorized increasing the benchmark deadline and preserving
important checks after the original 120-second stop. This supersedes ONLY the
benchmark wall deadline in the spatial review/result, not any pixel, CPU or memory
acceptance gate. The failed original run remains preserved as incomplete evidence.

## Execution Contract

- Native assay default: 900 seconds (15 minutes), configurable with an integer
  `--timeout-seconds` from 1..86400. The same explicit deadline is applied both
  inside the native loop and by the external Python parent. On an external timeout,
  `subprocess.run` kills and waits for the child before reporting failure.
- SAME corpus: 512x512, 2048x2048, 2304x2176, 4096x3072, each mono and color;
  flat, ramp and textured fixtures; ten cold / thirty warm timed calls per pair.
  Timing remains on the textured input, with a changed explicit seed for each cold
  call and that last seed retained for warm calls. One OpenCV/OpenMP thread.
- All 24 grain-off exact checks and 24 exact f32 outputs remain. The renderer,
  seed, RNG, profile parameters and filtering/application are untouched.
- Independent post-run validation requires the completion marker, exact 344-row
  corpus (24 fixture + 80 cold + 240 warm), unique expected iterations/patterns,
  all 24 correctly sized float files, finite timings, distinct cold hashes and
  warm hashes matching the last cold output. SHA-256 records every float file.
- `--compare-fixtures` verifies every previously captured float file byte-for-byte
  via SHA-256, including valid overlap from an incomplete previous run. It rejects
  a requested comparison with no files. It does not treat partial timing as a full
  performance baseline or count missing cases as passes.
- Exclusive output directory creation prevents replacement of old evidence.
  `report.json`, `stdout.log`, `stderr.log` persist command, deadline, binary/source
  hashes, status, samples, timings, fixture checksums and failures. Only native exit
  zero PLUS independent validation can set report status `complete`.
- Pixel checksum/file IO is outside per-call timing, but within the total native
  wall deadline. Parent validation/hashing afterwards is separately visible in total
  elapsed time. Peak working set stays a cumulative Windows process measurement,
  NOT isolated field-cache memory or a candidate-versus-baseline memory gate.

New runner:

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_spatial_tests --parallel 4
python cpp_engine/tools/grain_baseline.py --binary cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_spatial_tests.exe --output cpp_engine/out/build/tex01a-baseline-extended-20261124 --timeout-seconds 900 --compare-fixtures cpp_engine/out/build/tex01a-baseline-20261124
python -m unittest discover -s tests -p test_grain_baseline_runner.py -v
```

The exact output path above is single-use; use a NEW directory for any future run.
This is an offline Python 3.11+ standard-library tool, not an app endpoint/service.
No new runtime dependency or startup behavior changes. Native direct command is
`dfee_spatial_tests --grain-baseline NEW_DIRECTORY [--timeout-seconds SECONDS]`;
use the parent runner to enforce the deadline during an individual native call.

## Result

COMPLETE. Native exit 0; native elapsed 184.5795 seconds, total including independent
validation 186.4902 seconds. All eight cases, 24 fixtures, 80 cold and 240 warm
samples completed. All 21 previously preserved float fixtures have identical
SHA-256 hashes. Every warm output matches the same-seed final cold output; each
case's ten changed cold seeds produce distinct output hashes. Grain-off checks
passed for all 24 inputs. No samples were omitted or acceptance thresholds relaxed.

| Geometry | Mono Cold p95 ms | Mono Warm p95 ms | Color Cold p95 ms | Color Warm p95 ms |
| --- | ---: | ---: | ---: | ---: |
| 512x512 | 43.1271 | 22.6660 | 39.2399 | 21.1586 |
| 2048x2048 | 435.3499 | 295.1676 | 613.0613 | 305.6884 |
| 2304x2176 | 554.3091 | 428.6290 | 962.9332 | 399.4623 |
| 4096x3072 | 1135.9963 | 975.4358 | 1692.6057 | 972.0203 |

Highest recorded cumulative peak working set: 396083200 bytes. This is a process
observation, not a field-storage capacity or new memory gate result. Timings differ
from the earlier partial run due to measurement variability; no extraction or
renderer optimization has been made and no speedup claim is supported.

Evidence: ignored `cpp_engine/out/build/tex01a-baseline-extended-20261124/`, including
`fixtures/{COMPLETE,events.csv,*.f32}` and parent logs/report. Report SHA-256:
`173a7f416583bf2f99e8f3dcc690e58f5205e037ff80596a8d58526af3a2fe86`.
The report retains execution-time source/binary hashes; subsequent CSV-schema
validation hardening was independently rerun against this SAME completed corpus
with the final tool source: eight cases, 344 rows, 24 fixtures, 21 previous matches.
There was no benchmark retry or evidence replacement for that revalidation.

Twelve runner contract unit tests pass, including full corpus validation, missing
samples/markers, duplicate iterations, nondeterministic warm output, truncated
fixtures, different previous pixels, malformed CSV schema, invalid deadlines,
native failure/timeout reporting and rejection of existing destinations. Failure
tests use small mocked fixtures/subprocesses rather than consuming render time.
The rebuilt native assay retains its new halation regression checks. All nine
Release CTests pass in 17.22 seconds; full Debug is not claimed (legacy TEST-01).

This completes the prerequisite BASELINE, not the TEX-01A candidate milestone.
No new grain appearance, candidate parity, renderer speedup or full memory
qualification is claimed. App executable/installer are unchanged by this slice.

## Next Step

After a COMPLETE baseline, proceed with the already approved bounded field
extraction. Preserve exact legacy defaults and compare matched old/new timings:
warm p95 <=max(1.05*baseline, baseline+1 ms), cold p95
<=max(1.10*baseline, baseline+5 ms), persistent/peak memory growth <=2 MiB.
Unique shared-plane accounting, replacement peaks and per-thread cache behavior
still need dedicated verification; cumulative process peaks alone cannot prove
them. The material identity/ROI API and physical grain-law review remain next,
not silently delivered by extending a benchmark deadline.
