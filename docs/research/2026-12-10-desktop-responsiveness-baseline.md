# Desktop Responsiveness: Initial Baseline and Optimization Plan

Status: preliminary evaluation, not a performance certification. The aim is
responsive interactions and materially faster accurate previews without silently
changing the film look or saved edits. No renderer changes were made in this
evaluation. Values below are provisional targets until measured on a wider corpus.

## Reproduction

Hardware: AMD Ryzen 5 7535HS, 6 cores / 12 logical processors. Active desktop
Release executable: `desktop/out/build/Release/DFEE.exe`. UI runs offscreen;
source `E:/new_raws/3071874357.arw` is read-only. The workload opens one image,
switches to Portra 160, adjusts film exposure and scan contrast, switches to
CineStill 800T and adjusts exposure again. Each action is separated by four
seconds. Preview size in these runs: 683 x 1024 pixels.

```powershell
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/desktop-preview-baseline-NEW --limit-mib 30 -- powershell -NoProfile -File tools/desktop-preview-baseline.ps1 -Output test-outputs/desktop-preview-baseline-NEW -InputPhoto E:/new_raws/3071874357.arw
python tools/research_storage.py status
```

Use a new output directory each run. The wrapper keeps UI test temporary files
under the output directory; Qt writes the app log to the standard Windows
application-data location and the wrapper copies it into the output after the
run. It does not copy the optional TIFF fixture. Workload:
`desktop/tests/ui/performance_baseline.script`.

The first attempt exceeded its 30 MiB guard because the existing UI harness
automatically copied an unused TIFF. Only the generated 345 MiB copy in that
run's output was removed; the source was untouched. A second run completed the
workload but the wrapper looked for the Qt log in the wrong location, so the
guard reports failure. Its log was inspected but not retained in that run. The
corrected retained run is `test-outputs/desktop-preview-baseline-20261210c/`;
its `desktop.log` and guard manifest contain the evidence.

## Results

| Action | Worker elapsed ms | Native engine ms |
| --- | ---: | ---: |
| Initial no-stock preview | 88 | 75.0 |
| Select Portra 160 | 1254 | 1241.9 |
| Portra film exposure +0.5 / -0.5 / 0 | 457 / 433 / 582 | 444.4 / 420.0 / 568.5 |
| Portra scan contrast +20 / -20 | 577 / 514 | 562.7 / 500.7 |
| Select CineStill 800T | 1347 | 1332.5 |
| 800T film exposure +0.5 / -0.5 / 0 | 592 / 558 / 547 | 577.4 / 541.0 / 532.2 |

Worker time is `RenderWorker::doRender` through engine render, JPEG decode,
provider update and scopes, before the queued preview-ready callback. It excludes
the debounce, time spent waiting behind another job and actual screen presentation.
Engine time is the reported `render_preview_total`, not a breakdown of stages.
These ten observations are too few for meaningful p95, do not cover dragging,
rotation, zoom, export or other images, and do not establish a CPU bottleneck at
any particular stage. The script exercises actual app requests but runs offscreen.

The small worker-minus-engine gap in this sample (about 12-17 ms) suggests
that removing only desktop-side JPEG decode and scope calculation would not by
itself remove the roughly half-second render. JPEG *encoding* is included in
the engine total and has not been isolated. This is a hypothesis to test, not a
stage attribution. Stock switches are slower in this sample; cold caches and
stock-dependent work are possible causes, not yet identified.

## Goals and gates

Provisional goals for this laptop, at the same 1024-edge workload:

- Geometry drag: target 60 Hz visual feedback, with a geometry-correct final
  frame and no stale-frame flash. Report frame pacing and p95, not only FPS.
- Scalar edits: target p95 <= 200 ms from the last input to presentation of
  the final matching preview, with a stretch goal of <= 100 ms for output-only
  edits. This is not yet measured and may require revising after instrumentation.
- Preserve exact output for cache/scheduling changes; where an optimized math
  path is not bit-exact, define tolerances before testing and review tone,
  color, shadows/highlights, grain and halation crops. No silent golden updates.
- Maintain deterministic grain, crop/rotation correctness, stock switching,
  stale-result protection, saved edits and preview/export behavior. Report
  memory and responsiveness regressions as well as speedups.

## Execution plan

1. Instrument input, enqueue/start/end, preview publication and presented frame
   with revision IDs. Capture p50/p95/p99 and dropped/superseded requests;
   expose native stage timings and peak working set. Compare 1024 and 2048,
   cold/warm caches, sustained drags, stock selection and geometry. Use RAW and
   rendered inputs, portraits, landscapes and night lights. Keep compact JSON
   evidence and operate under `tools/research_storage.py` limits.
2. Map dependencies from each control to decode, analysis, solver and render
   stages. Measure actual cache hits. Prioritize exact reuse of upstream stages,
   bounded by explicit memory budgets and complete invalidation keys including
   image, profile, control state, dimensions and geometry.
3. Implement latest-request scheduling and cooperative cancellation only at safe
   stage boundaries. Ensure an old photo or state can never overwrite a new one;
   preserve settled final output even if intermediate work is discarded.
4. Correct geometry interaction: cache the appropriate pre-geometry image,
   represent the existing inscribed-crop geometry accurately during drag and
   perform the authoritative final render after release. Test existing crop,
   nonzero angles, flips, quadrant rotations, cancel, undo and export.
5. Profile native hot stages and test proven CPU techniques: eliminate copies,
   reuse allocations, fuse compatible passes, vectorize and tune threading only
   where measured. Compare direct preview buffers against JPEG only after checking
   pixel/display differences. GPU work is a separate optional experiment; do not
   make it a prerequisite for a usable app.
6. Run repeated before/after trials on identical fixtures and controls. Keep a
   no-change control, inspect actual imagery and report performance, fidelity,
   memory, failures and noise. Do not attribute a speedup to one change when
   multiple changes or builds differ.

## Open measurements

Per-stage cost, input-to-present latency, frame pacing, sustained-drag request
behavior, memory peaks, 2048-edge behavior, night scenes and export costs have
not yet been measured here. The existing 90 ms preview debounce and worker
busy/coalescing behavior are documented in `desktop/src/EngineController.cpp`.
The renderer's native timing metadata provides a starting point; desktop stage
logging is opt-in as described below. Rotation remains unfixed.

## Stage Attribution Follow-up

The desktop can now log native stage timings when `DFEE_PREVIEW_TIMINGS` is
set; the baseline wrapper enables this only for its benchmark process. The
retained follow-up run is `test-outputs/preview-stage-profile-20261210b/`.
New timers isolate automatic scene balance and authored stock character in the
preview pipeline. These are instrumentation changes, not an optimization.

On the same one-image workload, Portra 160 preview measurements included roughly
82-91 ms for auto-scan scene balance and 96-111 ms for authored character. These
are separate stages, but nested timers elsewhere must not be summed as though
independent. The earlier stage run measured a representative 43.5 ms JPEG
encoding stage and 397.9 ms film-pipeline stage for one warm Portra exposure
edit. Machine load and code instrumentation differ between runs, so do not use
these numbers as a before/after speedup.

The two scan-contrast edits both repeated the expensive upstream work. This
motivates an exact upstream-cache investigation, but does not establish that a
particular cache key is correct or that the same work repeats for every control.
Any implementation must account for image content, pre-film adjustments,
geometry, stock, profile changes and scan parameters, and measure memory.
Eight desktop CTest targets passed after the instrumentation build.
