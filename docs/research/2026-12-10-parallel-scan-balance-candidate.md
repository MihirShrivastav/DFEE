# Parallel Auto-Scan Balance Candidate

Status: opt-in experiment, not a shipped optimization. Enable only with
`DFEE_RESEARCH_PARALLEL_SCAN_BALANCE=1`. No production default was changed.

## Method

The existing auto-scan neutral classification is independent per pixel. The
candidate classifies pixels with the existing OpenMP helper, stores results by
source index, and compacts them in the original order before the unchanged
sorting and trimmed-mean reduction. The arithmetic and candidate order are
intended to match the serial path; JPEG hashes below verify only the tested
scenarios. A temporary `Sample` per source pixel is allocated (typically 16
bytes including padding, about 10.7 MiB at 683 x 1024); peak resident memory and
allocator overhead were not measured. As of 2026-12-11 the temporary sample
buffer is capped at 16 MiB; larger inputs use the unchanged serial classifier.
This does not cap the candidate vectors or overall working memory.

## Paired Desktop Experiments

Same Release binary, separate offscreen desktop processes, fixed workload from
`desktop/tests/ui/performance_baseline.script`, Ryzen 5 7535HS, 1024 edge. Each
pair renders Portra 160 and CineStill 800T and changes exposure and scan contrast.
All four guarded runs completed with no UI script failures. The Opt-in candidate
was not otherwise active. Ten auto-balance stage samples per run, including stock
switches. Eleven preview JPEG SHA-256 values per pair matched in order.

| RAW | Serial stage median | Parallel stage median | Stage reduction |
| --- | ---: | ---: | ---: |
| `3071874357.arw` | 85.47 ms | 37.37 ms | 56% |
| `0905196799.nef` | 62.86 ms | 28.13 ms | 55% |

The expected saving for this *stage* on these inputs is about 35-48 ms per
preview with auto scan enabled. End-to-end preview latency is noisy: individual
renders and stock changes in the two runs varied substantially, and this
experiment does not establish a robust overall speedup or p95. No claim is made
about interactive presentation latency, 2048-edge output, exports, other
hardware or auto scan disabled.

Evidence (while retained): `test-outputs/scan-serial-20261210/`,
`test-outputs/scan-parallel-20261210/`,
`test-outputs/scan-serial-nef-20261210/`, and
`test-outputs/scan-parallel-nef-20261210/`. Each contains the full desktop log
and storage-guard manifest. Run the paired command documented in the desktop
baseline report, adding `-ParallelScanBalance` to the second wrapper call.

Eight desktop CTest targets passed with the environment flag both absent and
present. Those tests do not replace a dedicated numerical test of the classifier
across edge cases. The baseline scan-controls test target was rebuilt before
these tests; not every desktop test necessarily exercises the native classifier.

## Remaining Gates

- Direct tests compare balance floats exactly for mixed/clipped colors,
  no-candidate inputs and a 1025 x 1025 serial-fallback image. The develop-scan
  suite passes with OMP_NUM_THREADS=1 and 4. Additional neutral, monochrome,
  empty, extreme and raw full-pipeline pixel comparisons remain necessary.
- Measure repeated alternating trials, actual input-to-present latency and
  p95, plus 2048-edge and large export time and peak memory. Establish whether
  parallel overhead or memory pressure hurts smaller images or slower CPUs.
- Measure peak memory and prove the fallback path with explicit instrumentation;
  do not enable the experiment by default yet.
- Address authored character and upstream stage reuse independently. This small
  optimization alone cannot meet the overall responsiveness target.
