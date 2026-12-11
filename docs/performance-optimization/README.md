# FilmLab Performance Research

This folder is the entry point for performance work on the
`perf/interactive-rendering` branch. The goal is responsive photo navigation and
editing while preserving the approved film appearance and full-quality exports.

- **[Interactive performance: status and open work](interactive-performance-status.md):
  start here.** What shipped (fixes 1–4 and 8), what was deliberately not done
  and why (including keeping the current grain pattern), and the remaining fixes
  in priority order.
- [Interactive rendering study](interactive-rendering-study.md): current system,
  external research, optimization options, risks and evaluation plan.
- [Photo-switch baseline](photo-switch-baseline.md): A -> B -> A measurements
  and the same-photo cache-hit opportunity ceiling.
- [Core optimization roadmap](core-optimization-roadmap.md): work order,
  measurement rules and release gates.
- [Interactive latency benchmark, 2026-12-11](interactive-benchmark-20261211.md): drag, rotation and photo-switch latency at pointer rate; why rotation and sliders show no frames while dragging.
- [Post-film checkpoint candidate](post-film-checkpoint-candidate.md): reuse of the developed film image for downstream tone and colour edits.
- [Initial desktop baseline](../research/2026-12-10-desktop-responsiveness-baseline.md):
  recorded workload, timings and reproduction.
- [Parallel auto-scan candidate](../research/2026-12-10-parallel-scan-balance-candidate.md):
  experiment, results and release gates (now on by default).

## Shipped defaults (2026-12-11)

These optimizations are now on by default. Each keeps its research variable as a
kill switch: set it to `0` to return to the plain path.

| Optimization | Kill switch |
|---|---|
| Rotation and crop checkpoint (preview and detail proxy) | `DFEE_RESEARCH_GEOMETRY_CHECKPOINT` |
| Immediate dispatch of straighten and crop previews (desktop) | `DFEE_RESEARCH_GEOMETRY_FAST_DISPATCH` |
| Post-film checkpoint for tone and colour edits | `DFEE_RESEARCH_POST_FILM_CHECKPOINT` |
| Recent-photo cache for A -> B -> A | `DFEE_RESEARCH_RECENT_PHOTO_CACHE` |
| Parallel auto-scan balance | `DFEE_RESEARCH_PARALLEL_SCAN_BALANCE` |
| Parallel preview sRGB encoding | `DFEE_RESEARCH_PARALLEL_PREVIEW_ENCODING` |
| Skipping the render of a photo the user already left (desktop) | `DFEE_RESEARCH_SKIP_OBSOLETE_OPEN` |
| Showing newer-than-shown frames during a drag (desktop) | `DFEE_RESEARCH_PUBLISH_INTERMEDIATE` |
| Throttled preview dispatch instead of a 90 ms debounce (desktop) | `DFEE_RESEARCH_PREVIEW_THROTTLE` |
| Holding film tiles until 800 ms after the last edit (desktop) | `DFEE_RESEARCH_TILE_HOLD` |
| Cancelling the open of a photo the user already left (desktop) | `DFEE_RESEARCH_CANCEL_OPEN` |
| Prefetching the next photo in the library (engine and desktop; core budget `DFEE_PREFETCH_THREADS`) | `DFEE_RESEARCH_PREFETCH_NEXT` |

Two later changes have no kill switch:
- the embedded camera preview shown while a photo opens, which is display only;
- the parallel grain-field build, whose grain is bit-identical and pinned by
  `test_grain_field_fingerprint`. `DFEE_NATIVE_THREADS=1` restores the serial
  build.

See the [status page](interactive-performance-status.md).

Setting `DFEE_NATIVE_CACHE_BUDGET_MB` still turns off all retained checkpoints and
the recent-photo cache. Their memory counts toward the session cache estimate, and
the recent-photo entry is dropped once the session holds more than 256 MiB.

The post-film checkpoint is taken before geometry, and its key ignores crop,
straighten, rotation and flips. It now serves edits that miss the rotation
checkpoint, so the two checkpoints work together. Before this change each one
switched the other off.

Verification:
- `dfee_session_tests` now runs the geometry, post-film and recent-photo
  exactness tests in its regular suite. Each compares exact JPEG bytes from a
  session with every optimization off against a session with the shipping
  defaults, across invalidation by source, profile, stock, print, scan and budget.
- `dfee_develop_scan_tests` compares parallel and serial scan balance exactly.
- Two failures in that binary predate this change, and both fail identically with
  every optimization off:
  - the scene-emitter halation exposure check;
  - the `ramp/portra_400` preview golden, which drifts by max 46 and mean 6.40.
  Goldens were not rebaselined.
- Timing evidence is in the candidate documents. No new interleaved timing run
  was made for the defaults change.

Treat reported measurements as observations on the stated machine and fixtures,
not performance guarantees. Do not rebaseline visual tests automatically.
