# Rotation Checkpoint: Initial Experiment

## Design

Geometry is the final step in the ordinary preview pipeline. The experimental
`DFEE_RESEARCH_GEOMETRY_CHECKPOINT=1` path retains one pre-geometry float image
and its scan metadata; a hit runs the existing geometry implementation and JPEG
encoder. The key compares the full preview request except geometry, plus source,
film, print and paper file modification times and sizes. The cache is limited to
32 MiB for its image, cleared with decode caches, and disabled when a native
cache budget is explicitly configured. It is not accounted in the aggregate
session budget and is not production-ready. The path is preview-only and does
not alter export. A separate checkpoint now covers 2048-edge draft detail
proxies, with its own 32 MiB image cap; both checkpoints can be resident at once.
The experiment does not address neutral stock, photo input presentation, or a
true immediate canvas transform.

Qt Quick's [scene graph](https://doc.qt.io/qt-6/qtquick-visualcanvas-scenegraph.html)
and [item transforms](https://doc.qt.io/qt-6/qml-qtquick-item.html) are relevant
for later immediate interaction; an approximate transform must still match the
engine's flip, quadrant, inscribed-rectangle and crop semantics on release.
darktable documents an [interactive cut-down pipeline](https://docs.darktable.org/usermanual/development/en/darktable_user_manual.pdf#page=35).
This experiment reuses the engine's existing OpenCV geometry rather than adding
a new geometry solver.

## Initial Results

The `performance_rotation.script` workload changes straighten from 0 to 10
degrees in 2-degree steps at approximately 150 ms command intervals, waits,
then resets. Offscreen Release desktop on Ryzen 5 7535HS, Portra 160, 1024-edge
preview. Each configuration below is one run, not an interleaved distribution.

| Input | Baseline geometry worker renders | Checkpoint hits | Matching output |
| --- | --- | --- | --- |
| Sony ARW | 418-537 ms | 44-57 ms | 2, 10 and 0 degrees JPEG SHA-256 |
| Nikon NEF | 505-561 ms | 44-54 ms | 2, 10 and 0 degrees JPEG SHA-256 |

The baseline coalesced intermediate angles, while the checkpoint run rendered
additional angles. Matching hashes refer only to angles present in both runs.
Measurements end at the worker, not the screen; the 90 ms debounce remains.
The checkpoint image alone costs about 8.0 MiB at 683 x 1024 RGB float, before
temporary copies or other caches. Peak process memory was not measured.

Logs: `test-outputs/rotation-baseline-20261210/`,
`test-outputs/rotation-checkpoint-20261210/`,
`test-outputs/rotation-nef-baseline-20261210/`, and
`test-outputs/rotation-nef-checkpoint-20261210/`.

The native `--geometry-checkpoint` regression compares cached and uncached JPEGs
and auto-scan metadata for straighten, flip, quadrant, crop and an upstream
exposure change; it asserts a miss after that change and a subsequent hit.
It passed for Portra 160, CineStill 800T and Gold 200 on generated daylight and
night TIFF fixtures, including misses after stock and source changes. A print/paper combination also
matches, and changing a copied stock profile's tone and saturation values or the
source timestamp forces a miss; the changed profile result matches a fresh
session and differs from the previous look. An explicit native memory budget
disables the experiment. The source test does not replace source pixels. More
RAWs, print/paper profiles, actual source replacement, further profile
replacement, crop and flip combinations, preview
versus export, memory pressure and concurrent interaction require testing.
Additional environment/developer dependencies and aggregate memory accounting
must be reviewed before enabling the checkpoint by default.

## Broader Cost

The initial Portra cold stock render logged approximately 1.19 seconds in
grain-field generation. The grain implementation has a thread-local cache and
notes that retained color octaves can reach about 82 MiB; this is distinct from
the rotation checkpoint and needs peak-memory and cold/warm profiling before
choosing an optimization. Do not sum nested timers or extrapolate these single
measurements into an overall app speedup.

The `performance_threads.script` probe ran the same ARW and Portra 160 with
`DFEE_NATIVE_THREADS=1`, `4`, and `12`, in that order. Four warm exposure and
scan edits took 1750-1886 ms, 763-838 ms, and 553-584 ms respectively in the
worker; corresponding six JPEG hashes per run matched. The cold stock render
was 3218, 1335 and 1798 ms respectively. Evidence is in
`test-outputs/threads-{1,4,12}-probe-20261210/`. Each setting has just one
non-interleaved run, and cold stock generation, CPU scheduling and machine
load can differ. Do not infer a universal thread optimum or change defaults from
these results; use repeated interleaved runs across hardware and input types.

The grain source currently consumes a sequential `std::mt19937_64` and normal
distribution, then applies OpenCV filtering and normalization. Replacing the
generator or splitting its sequence changes the actual grain field, so it is
not an exact speed optimization. Profile generation, filter and normalization
separately first. OpenCV documents both [parallel loops](https://docs.opencv.org/4.13.0/dc/ddf/tutorial_how_to_use_OpenCV_parallel_for_new.html)
and [shared parallel backends](https://docs.opencv.org/4.11.0/de/d55/group__core__parallel__backend.html)
for avoiding competing thread pools; whether either helps this build remains
unmeasured. Preserve the existing generator until output and visual-equivalence
requirements for any alternative have been explicitly reviewed.

## Parallel Preview Conversion Probe

`DFEE_RESEARCH_PARALLEL_PREVIEW_ENCODING=1` parallelizes the existing independent
rows of linear-to-sRGB conversion before JPEG compression, preserving the same
arithmetic and encoder. It is off by default. Split instrumentation in
`test-outputs/rotation-encode-profile-20261210/` measured serial conversion at
roughly 27-55 ms and JPEG compression around 2-3 ms. In a later non-interleaved
Sony rotation run with both experimental flags, conversion was about 3-7 ms and
cached geometry worker renders 29-36 ms. In the corresponding Nikon run they
were about 3-6 ms and 27-40 ms. These are small exploratory samples, not p95,
input-to-screen or isolated interleaved benchmarks. All matching rotation JPEG
hashes in these runs matched the earlier serial results. The native checkpoint
regression also compares serial and parallel JPEGs across three stocks,
geometry variants and print/paper, passing at one and four configured threads.
More images, thread counts, dimensions, concurrent workloads, exports, detailed
preview and peak CPU/memory behavior require qualification before default use.

For 2048-edge detail, a separate synthetic-fixture regression checks RGB bytes
and misses on resolution and grain changes. In a Sony RAW UI run, baseline and
candidate detail RGB SHA-256 hashes matched at 0 and 5 degrees; the 5-degree
worker timings were 2325 ms baseline and 176 ms candidate. Both include optional
diagnostic hashing, and these are individual non-interleaved runs, not display
latency or a p95 claim. Evidence: `rotation-detail-hash-baseline-20261211` and
`rotation-detail-hash-candidate-20261211` under `test-outputs`. Initial detail
generation remains expensive. Aggregate cache accounting, real peak memory,
other aspect ratios and inputs, export parity and photo-switch invalidation are
still qualification gates.

Update 2026-12-11: the preview and detail research checkpoints now share a
32 MiB retained-image limit. Inserting a checkpoint evicts the other when both
would exceed the limit. An explicit `DFEE_NATIVE_CACHE_BUDGET_MB` disables
and clears these checkpoints, including when enabled in an existing session.
The geometry parity test passed with a 128 MiB budget enabled and then removed.
This is a cap on these two retained images, not a bound on temporary allocations,
other caches, grain buffers, or process peak memory. Alternating between preview
and detail can cause checkpoint misses when both images cannot fit.

The original test using a 1 MiB budget failed with
`populate_preview_analysis_cache requires both draft and preview caches` after
budget-driven eviction on a same-photo render. This is an unresolved low-budget
cache lifecycle issue. The preview, detail proxy, auto-grain and export paths
now defer eviction until the operation ends, and a draft cache hit rebuilds a
missing derived preview. Repeated stock and neutral previews, auto-grain and
detail proxy operations passed at 1 MiB with deterministic output where checked.
The budget limits retained caches after an operation; it does not limit the
working memory required during decode or rendering. A 240 x 160 TIFF fixture
also passed two 16-bit PNG exports under the 1 MiB budget; both matched the
unrestricted export pixel-for-pixel. This does not establish peak memory or RAW
export behavior. Evidence: `test-outputs/cache-export-check2-20261211`.

The wider session suite fails its film exposure/halation assertion: measured
positive red differences at 0/+1/+2 EV were 37838/37706/36363, while the test
expects a strict increase. The test and renderer are unchanged in the worktree;
the failure occurs without DFEE environment switches. The cache-budget changes
therefore do not explain it by an enabled budget, but an independently built
baseline has not been run, and the cause remains unverified. Do not weaken the
assertion or change halation appearance to clear an optimization gate.
Evidence: `test-outputs/checkpoint-budget-20261211` and
`test-outputs/checkpoint-budget-128-20261211`.
Follow-up evidence: `test-outputs/checkpoint-budget-paths-20261211`.

Qt's [`frameSwapped`](https://doc.qt.io/qt-6.8/qquickwindow.html#frameSwapped)
signals that a frame has been queued for presentation, not that pixels have
reached the display. Any future frame instrumentation must associate the image
revision with the rendered frame and label the result accordingly. Neither the
existing scripted control changes nor that signal alone establish physical
input-to-display latency.

A separate paired engine assay alternates execution order over 12 angles on a
generated 1024 x 683 TIFF, checks each JPEG byte-for-byte, and retains compact
CSV timings. With serial conversion on both sides, median native render time was
about 385 ms without and 49 ms with the geometry checkpoint. A separate paired
assay kept the checkpoint enabled on both sides and compared conversion: median
native render time was about 65 ms serial versus 33 ms parallel. All pairs
matched. These are single-process synthetic-image measurements of
`render_preview`, not UI or display latency, and not a general p95 claim.
Evidence: `test-outputs/geometry-paired-benchmark-20261210/timings.csv` and
`test-outputs/encoding-paired-benchmark-20261210/timings.csv`. Reproduce via
`dfee_session_tests --geometry-benchmark NEW_DIR` and `--encoding-benchmark`,
launched through the research storage guard.

An encoding recheck on 2026-12-11 again matched all 12 JPEGs, with median
native render times of 60.99 ms serial and 32.96 ms parallel. This synthetic,
checkpoint-enabled assay isolates the conversion option, not a general full
pipeline speedup or interactive latency. Evidence:
`test-outputs/encoding-recheck-20261211/timings.csv`.

Two further Sony runs sampled the desktop process working set every 200 ms:
`rotation-memory-baseline-20261210` peaked at 455,606,272 bytes and
`rotation-memory-candidate-20261210` at 438,263,808 bytes. The latter enabled
both checkpoint and parallel conversion. These are sampled, cumulative,
non-interleaved single-run peaks; the lower candidate number is not evidence of
lower memory use. Sampling can miss short peaks, and other caches and decode
dominate the total. The optional UI-harness switch is
`DFEE_RESEARCH_MEMORY_PROFILE=1`; it does not alter the default harness path.
