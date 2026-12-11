# Interactive Rendering Study

## Objective and evidence

Improve photo-open and navigation latency, drag responsiveness and time to the
correct settled preview while preserving the film look, saved edits and export
quality. Measurements below are scoped to the initial offscreen desktop tests on
an AMD Ryzen 5 7535HS, two RAWs and 1024-pixel previews. They are not p95
input-to-screen measurements or a guarantee for other cameras and computers.

The current desktop requests `filmic_v5` and scene analysis v2. Version names
are independent of individual stock-profile versions. The engine already uses
native C++, an OpenMP helper and preview caches; optimize measured behavior rather
than assuming a language rewrite or GPU is required.

## Existing workflow and observed costs

When opening a photo, the worker selects the file, obtains a draft decode,
prepares a neutral before-preview, then renders the selected look. The native
selection path prepares a preview and analysis; `decode_raw` can reuse the draft
already cached in the session. Source: `desktop/src/RenderWorker.cpp` and
`cpp_engine/src/session.cpp`. The first scripted open of one RAW took about
2.6 seconds from the open command to the first worker preview completion, but
this is not an isolated or repeated measurement of each open stage.

Changing photos currently clears the session's decode, preview and analysis
caches when the selected filename changes. Thus A -> B -> A cannot reuse A's
previous native session caches. Library thumbnails are a separate disk cache
derived from embedded previews, not the edited develop image. Verify source file
identity and cache behavior across file and profile changes before modifying it.

The RAW path uses draft/half-size processing and the ordinary editor preview is
1024 pixels on its long edge; the detail path can use 2048. This already reduces
work relative to full-resolution output. RAW development, color conversion,
resize and analysis may still be expensive and need separate open-stage timers.

Follow-up inspection: the default developed-RAW path opens the source for
metadata in `decode_developed_raw`, then `develop_raw_file` invokes its own RAW
decode. This is a potential duplicate-open cost, not a measured bottleneck;
the second path also performs the necessary unpack and development. Measure the
individual operations before changing metadata ownership or decoder behavior.

On the first desktop baseline, repeated exposure and scan-contrast edits took
approximately 433-592 ms in the worker; two stock changes took 1.25-1.35 s.
These totals include native rendering and desktop postprocessing, but not the
complete pointer-to-present time. The app debounces requests by 90 ms and has a
single busy worker with a latest-dirty request, so stale work can delay the next
result even when the UI thread remains responsive.

Additional instrumentation found auto-scan scene balance at about 63-91 ms and
authored stock character around 96-111 ms in the tested cases. A representative
warm preview spent 43.5 ms encoding JPEG. Timers can be nested: do not add all
reported timings together. Stage and end-to-end costs vary with stock, controls,
resolution, data and cache warmth.

## How other editors handle responsiveness

Adobe describes a Camera Raw cache that can reuse early processing and a preview
cache with different sizes. Its Smart Preview option can improve editing speed
at the cost of editing-preview quality; final output remains full size.
[Lightroom performance](https://helpx.adobe.com/be_en/lightroom-classic/desktop/technical-support/performance-guidelines/optimize-performance-lightroom.html),
[Smart Preview editing](https://helpx.adobe.com/in_hi/lightroom-classic/desktop/process-and-develop-photos/develop-module-options.html).

darktable documents separate thumbnail, interactive and export pipelines, a
pixelpipe cache, and region-of-interest processing. Some interactive paths omit
expensive operations temporarily. Its manual explicitly notes that spatial
processing can differ between interactive and full-resolution export.
[Pixelpipe types](https://docs.darktable.org/usermanual/development/en/darktable_user_manual.pdf#page=35),
[pixelpipe cache](https://docs.darktable.org/usermanual/development/en/special-topics/program-invocation/darktable/).
These are published designs, not claims that FilmLab has identical internals or
that their quality/performance choices can be copied without validation.

## Candidate opportunities

1. **Recent-photo cache.** Keep a bounded set of decoded/developed previews and
   analysis, rather than dropping all previous-photo state. Evaluate A -> B -> A
   and nearby-photo prefetch. Distinguish a correct cached edit from an embedded
   camera thumbnail; invalidate on source identity, file change, developer and
   profile version, decode options and relevant geometry. Bound memory and disk,
   avoid evicting user data and avoid foreground contention.
2. **Pipeline checkpoints.** Map each control to its earliest affected stage and
   retain selected exact intermediate results. An output-only scan adjustment
   should reuse upstream work only when its dependencies, auto-analysis inputs,
   grain seed, geometry, resolution and profile all match. Full-image caches can
   be expensive: e.g. a 683 x 1024 RGB float buffer is about 8 MiB before copies.
   Multiple resolutions and photos multiply the cost.
3. **Latest-request scheduling.** Cancel or supersede obsolete work at safe
   stage boundaries; identify requests by photo and revision so an old result can
   never replace the latest one. Avoid starvation and guarantee a final settled
   render. Measure latency through actual presentation, not merely worker finish.
4. **Geometry interaction.** Use a suitable pre-geometry image for immediate
   canvas rotation and preserve the engine's inscribed crop, quadrant and flip
   semantics; commit an authoritative render after interaction. Existing
   straighten lag remains open.
5. **Math and memory.** Profile the actual hot loops. Test fewer allocations,
   pass fusion, parallelism and SIMD with source-level equivalence checks.
   Compiler vectorization of floating-point reductions may reorder operations and
   change results; see [LLVM vectorizer documentation](https://llvm.org/docs/Vectorizers.html).
   CPU-specific paths require runtime feature detection and a portable fallback.
   Do not enable global fast-math without measured image-quality evidence.
6. **Preview transport and quality levels.** Measure removing the 1024-path JPEG
   encode/decode round trip; the 2048 path already transports raw RGB8. A direct
   buffer can change quantization/compression appearance, so test the actual
   displayed image. Consider immediate cached, interactive, settled/detail and
   export modes, clearly distinguishing temporary approximations.
7. **Optional GPU.** Investigate only after profiling and only with a complete
   CPU fallback. Transfer costs, limited GPU memory and numerical differences
   can erase theoretical gains. Avoid GPU-only functionality.

## Rust assessment

Rust can improve ownership and concurrency boundaries for a specific component,
but a rewrite of equivalent C++ image math has no automatic speed advantage.
Both can use optimized native code, parallelism and SIMD. Rewriting the full
pipeline adds parity, maintenance and integration risk before the bottleneck is
known. Compare a targeted Rust kernel against equivalently optimized C++ only if
profiling justifies it; test the same data, output and CPU feature settings.
[Rust CPU feature and SIMD guidance](https://doc.rust-lang.org/std/arch/).

## First candidate and limits

The opt-in parallel auto-scan classification experiment preserves the original
candidate order before reduction. On the two tested RAWs its stage median fell
from 85.47 to 37.37 ms and 62.86 to 28.13 ms. Eleven corresponding preview JPEGs
per photo had matching SHA-256 hashes. This is a stage saving, not a demonstrated
whole-app p95 improvement. The experimental per-pixel buffer is unbounded at
large sizes; numerical edge cases, multiple thread counts, peak memory and export
still need validation. It is disabled unless
`DFEE_RESEARCH_PARALLEL_SCAN_BALANCE=1` is set. See the
[candidate report](../research/2026-12-10-parallel-scan-balance-candidate.md).

## Experimental program and acceptance

1. Instrument open request, selection, decode, preview, analysis, queue wait,
   render, publication and actual presentation with photo/revision identifiers.
   Measure A -> B -> A, rapid switching, stock changes, sustained slider drags,
   straighten, zoom and export on multiple RAW and rendered inputs.
2. Record cold/warm distributions, p50/p95/p99, dropped/stale requests, CPU
   usage and peak memory. Alternate comparison order and record hardware,
   build, resolution, controls, fixture and cache state.
3. Prototype one exact checkpoint and one bounded recent-photo cache separately.
   Measure hit rate, latency, memory and invalidation correctness before
   combining them. Preserve a no-change control and retain compact reports.
4. For exact changes, compare intermediate and final buffers byte-for-byte where
   applicable; for unavoidable numeric/resolution differences, define tolerances
   ahead of time and visually review skin, neutrals, toe/shoulder, vivid hues,
   grain and light-source halos. Verify export and saved edits, and never
   automatically accept changed golden images.
5. Use provisional goals of 60 Hz geometry feedback and p95 <= 200 ms from last
   scalar edit to matching displayed preview, with <= 100 ms as a stretch goal
   for output-only edits. Revise only against measured baseline and hardware;
   do not claim these goals have been met.

Run research producers via `tools/research_storage.py`, retain the configured
storage reserve, and use existing source photos read-only. Record any removed
evidence; do not clone build trees or RAW collections.
