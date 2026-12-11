# Interactive Performance: Status and Open Work

Last updated 2026-12-12, on branch `perf/interactive-rendering`.

This is the current state of the interactive-latency work: what shipped, what was
deliberately left alone, and what remains in priority order. The measurements,
method and full diagnosis are in the
[interactive latency benchmark](interactive-benchmark-20261211.md).

All timings come from one machine (12 cores) and the RAW fixtures in
`E:/new_raws`, mostly a 61 MP Sony ILCE-7CR ARW with a 1024 px preview. Most
scenarios were run once. Treat the numbers as observations, not guarantees.

## What Users Saw Before This Work

- Dragging any slider showed no new frame until the drag ended. A 90 ms debounce
  restarted on every input.
- Rotation threw away 28 of 31 finished frames.
- Tone and colour edits re-ran the whole film pipeline (~800 ms), because the
  film tiles kept discarding the post-film checkpoint.
- Opening a photo showed an empty canvas for 2.4–5.4 s.
- Switching film stock took 2.2–2.8 s; 1.65 s of that was building the grain field.

## Shipped

| Fix | Commit | Result | Kill switch |
|---|---|---|---|
| 1. Show newer frames during a drag | ed2fc4ce | Rotation shows 20 of 22 frames (~10 fps), none discarded | `DFEE_RESEARCH_PUBLISH_INTERMEDIATE` |
| 2. Throttle instead of a restarting 90 ms debounce | ed2fc4ce | Saturation and exposure show 4 frames per 1 s drag; settle in ~100 ms | `DFEE_RESEARCH_PREVIEW_THROTTLE` |
| 3a. Hold film tiles until 800 ms after the last edit | ed2fc4ce | Tiles no longer compete with the drag | `DFEE_RESEARCH_TILE_HOLD` |
| 3b. Tiles keep the post-film checkpoint; developer identity reused for 2 s | ed2fc4ce | Tone and colour edits render in ~80 ms instead of ~800 ms | (part of `DFEE_RESEARCH_POST_FILM_CHECKPOINT`) |
| 4. Embedded camera preview while a photo opens | 1c049e83 | First pixels in 40–290 ms; the film frame follows 2–4 s later | none (display only) |
| 8. Grain field tiles shaped in parallel | 37af5a1c | Grain field 1.65 s → 0.72–0.87 s; stock switch 1.4–2.0 s | none (bit-identical output) |
| 6a. Cancel the open of a photo the user already left | 31021378 | In rapid switching, the worker is free 190 ms after the last request instead of 990 ms | `DFEE_RESEARCH_CANCEL_OPEN` |
| 6b. Prefetch the next photo while the user looks at this one | 5a799122, bd5bd03b | Next/previous photo shown in 260–350 ms instead of 1.3–1.4 s; on its own thread since the second commit, so edits no longer wait for it | `DFEE_RESEARCH_PREFETCH_NEXT` |
| 9. Parallel developer conversion and faster preview analysis | a144e0e4 | Every new-photo open 460–690 ms faster; analysis ~0.53 s → ~0.22 s | none (bit-identical output) |
| 10. Faster full-resolution export | 41c78a42, 98ff8c48 | 61 MP export 63.1 s → 36–38 s ([details](#full-resolution-export-fix-10-2026-12-12)) | none; scan balance keeps `DFEE_RESEARCH_PARALLEL_SCAN_BALANCE` (bit-identical output) |

**Side fix with fix 4:** portrait RAW previews and library thumbnails were shown
sideways. OpenCV applied the embedded JPEG's EXIF orientation and LibRaw's flip
then rotated it again. The thumbnail cache key is versioned (`v2|`), so old
sideways thumbnails regenerate.

**Why fixes 4, 8 and 9 have no kill switch.**
- Fix 4 only adds a provisional image to the canvas; the render path is untouched.
- Fix 8 produces bit-identical grain. `test_grain_field_fingerprint` in
  `dfee_spatial_tests` pins hashes of the full 61 MP field, recorded from the
  serial builder. The serial path is still reachable with `DFEE_NATIVE_THREADS=1`.
- Fix 9 produces bit-identical decodes, analysis and previews. Per-pixel work is
  parallel; every sum is still accumulated serially in the original order, and the
  parallel reductions are only integer counts, minimum and maximum. Percentiles use
  `std::nth_element`, which returns exactly the value a full sort would.
  `test_open_path_fingerprints` in `dfee_tests` pins a synthetic analysis and a
  TIFF decode; with `DFEE_TEST_RAW` set it also prints decode and preview hashes,
  which matched on six cameras (RW2, NEF, CR3, RAF, ARW, DNG) before and after.

## Deliberately Not Done

### Faster grain noise generation (decided 2026-12-11: keep the current pattern)

After fix 8 the grain field is still about half of a stock switch (~0.45 s). Almost
all of that is the serial random draw: one `std::mt19937_64` stream feeding
`std::normal_distribution`, ~21.5 M values for a colour stock on a large frame.
That stream defines the grain pattern of every photo.

A faster generator, such as a counter-based RNG drawn per tile in parallel, would
save roughly another 0.3–0.4 s per stock switch. The grain would be statistically
the same, but the exact pattern would change on every photo, including re-exports
of photos already edited. On 2026-12-11 the user chose to keep the current pattern.
Revisit only together with an explicit decision to accept that change, and with
review renders.

### Lower-resolution grain field

The preview grain is an exact area average of the export grain. Building the field
at preview resolution would break that preview/export agreement, so it was not
pursued.

### Caching grain fields across stocks

Each stock's grain seed includes the stock name and its grain shape, so one
stock's field can never serve another. A multi-entry cache would only help
switching back to a stock seen recently, and would hold ~82 MB per entry.

## How Cancelling an Open Works (fix 6a)

- **Trigger.** `EngineController::openFile` calls the thread-safe
  `EngineSession::cancel_pending_open()` when a different photo is requested while
  the worker is busy.
- **Where the cancel is noticed.** The session's `CancelToken` reaches every stage
  of `select_file`:
  - LibRaw `unpack()`, through `setCancelFlag`;
  - `dcraw_process()`, through its progress callback;
  - the DCP developer, between its steps;
  - the session, between the decode, the raw preview and the analysis.
- **Result.** A cancelled `select_file` returns status `"cancelled"`. The worker
  then stops without an error message, and the latched photo opens next.
- **No stale cancels.** The token is reset at the start of every `select_file`.
- **Session state.** A draft decode that completed before the cancel stays cached,
  because it is valid.
- **Not stoppable mid-unpack.** In the LibRaw build we use (0.23), Canon CR3
  (`crx.cpp`) and compressed Fuji RAF (`fuji_compressed.cpp`) never poll the
  cancel flag. Our Panasonic RW2 sample also ran its unpack to the end (~1 s), so
  its decoder variant does not poll either. These stop at the next check after
  unpack. LibRaw's documentation does not say where the flag is polled; this
  comes from its source.
- **Tests.**
  - `test_cancel_token` (dfee_tests) covers the token.
  - The `DFEE_TEST_RAW` block covers the decode: pre-cancelled; cancelled from
    another thread at 150 ms; and identical pixels after a reset.
  - The same block covers a cancelled then repeated `select_file`.
  - Cancel at 150 ms → returned after:

    | Sample | Returned after | Full decode |
    |---|---|---|
    | ARW | 164 ms | 2.3 s |
    | NEF | 165 ms | 1.2 s |
    | DNG | 159–195 ms | 3.0 s |
    | CR3 | 422 ms | 1.3 s |
    | RAF | 330 ms | 1.2 s |
    | RW2 | 974 ms | 2.3 s |

  - The UI script `v2_cancel_open` checks that the next photo opens, with no
    error message.

## How Prefetching Works (fix 6b)

- **Which photo.** QML (`MainV2.prefetchNeighbour`) names the neighbour of the open
  photo in the library, in the direction the user last stepped (Right by default),
  through `EngineController::setPrefetchHint`. With no library folder selected there
  is no hint and no prefetch.
- **Where it runs.** On its own thread (`prefetchThread_`, `QThread::LowPriority`),
  never on the render worker, so edits, renders and film tiles run beside it. It
  starts 300 ms after a photo is shown; each (open photo, neighbour) pair is tried
  once, unless cancelled.
- **Core budget.** A build caps its parallel loops at a third of the cores, between 1
  and 4 (`DFEE_PREFETCH_THREADS` overrides). The cap is per thread
  (`dfee::ScopedThreadBudget`, applied through OpenMP's `num_threads` clause), so it
  holds on MSVC's OpenMP 2.0 runtime and never shrinks the render thread's loops
  (`test_parallel_thread_budget`). `develop()`'s two row loops moved from
  `cv::parallel_for_` to `parallel_for_rows` for this, because OpenCV's thread count is
  process-wide; output is bit-identical on all six test cameras. LibRaw here is
  single-threaded. OpenCV's own small internal parallel calls (resize, colour
  conversion) are not capped.
- **Thread safety.** The work is split in two halves:
  - `EngineSession::build_prefetch` is thread-safe. It reads only the session's fixed
    paths and the prefetch token, and produces a standalone result: decode, preview,
    1024 px JPEG and analysis, through the same functions an open uses.
  - `install_prefetch` stores the result into `prefetched_photo_` and runs on the
    render worker, the session's thread.

  The decode, developer and analysis code holds no mutable static state (audited).
  The linked LibRaw is the thread-safe `raw_r`; per its documentation, parallel
  decodes are safe when each LibRaw object stays on one thread, which ours do.
  `test_prefetch_next_photo` builds on another thread while the session renders the
  open photo, and checks that both outputs are unchanged.
- **Opening the photo being built.** The open waits for the build instead of
  decoding it a second time beside it (`postOpenToWorker`, `deferredOpen_`), then uses
  it. If the user moves on again meanwhile, the waiting open is dropped.
- **Cancelling.** Opening a different photo cancels a build of a now-wrong guess; an
  export cancels any build, which is retried after the export. Edits do not cancel:
  they run beside the build. `allow_prefetch()` arms the token only while no build
  runs, so a cancel is never undone. On quit, the build is cancelled and its thread
  joined before the render worker stops.
- **Matching.** `select_file` takes the slot only when the file name, size,
  modification time, file identity, developer identity and colour space all match;
  otherwise the slot is dropped. A photo that is already open by the time its build
  is installed is discarded. The prefetched open renders bit-identically to a fresh
  one.
- **Memory.** One prefetched photo (~90 MB for a 61 MP RAW). It is dropped first
  when all session caches exceed 512 MB, and it is disabled with the recent-photo
  cache or under `DFEE_NATIVE_CACHE_BUDGET_MB`. Measured session caches with current,
  recent and prefetched photos: 274 MB.

## Full-Resolution Export (fix 10, 2026-12-12)

The export of the 61 MP ARW (Portra 400, JPEG) fell from **63.1 s to 36–38 s**.
Every change is bit-identical. `test_export_fingerprints` in `dfee_tests` exports a
1.5 MP synthetic TIFF through the desktop's pipeline, once with defaults and once
with the post-film edits on, and pins both hashes from the code before the work.

| Stage | Before | After | Change |
|---|---|---|---|
| Full decode (`ensure_full_cache`) | 15.5–16.3 s | 7.8–8.5 s | LibRaw built with OpenMP (below) |
| Scan balance | 7.1 s | 1.6 s | Per-block candidate lists, joined in order; parallel sort of equal-valued keys |
| Scan baseline | 4.1 s | 0.6 s | Per-block histograms, summed |
| Tonal cast | 2.9 s | 1.2 s | Parallel rows |
| Acutance | 2.5 s | 1.7 s | Parallel rows for each of its four passes |
| Stock character | 10.1 s | 7.5 s | Parallel input check; the per-pixel exposure the local map replaces is no longer computed |
| Curves, HSL, colour grading, gamma | (with edits) | — | Parallel rows |

**LibRaw with OpenMP.** At full size `dcraw_process` took 8.5 s on one core, almost
all of it in the AHD demosaic. The vcpkg port's `openmp` feature is now on
(`cpp_engine/vcpkg.json`, `desktop/vcpkg.json`), and `dcraw_process` takes 1.85 s.
AHD works on independent tiles with their own buffers, so its output does not
depend on the thread count. The overlay port carries one patch,
`cpp_engine/vcpkg-overlays/libraw/openmp-qualified.patch`, which:
- keeps the half-size copy (`copy_bayer`, `copy_fuji_uncropped`) serial. When it
  shrinks, several same-colour X-Trans photosites write one pixel channel, and with
  parallel rows the last writer changed from run to run. A Fuji RAF draft differed in
  ~80% of its pixels between two decodes of the same file. Bayer sensors were
  unaffected;
- keeps the file decoders (CR3, compressed RAF, Nikon HE, Panasonic v8) serial, as
  a precaution. They are a small part of the time (unpack is 1.7 s here) and were
  not qualified on their own.

The draft decode, the preview and the full decode matched the single-threaded LibRaw
on all six cameras (ARW, CR3, DNG, NEF, RAF, RW2). Set `DFEE_TEST_RAW` and
`DFEE_TEST_RAW_FULL=1` to print the full-decode hash. Half-size decodes (opens and
prefetch) run no LibRaw OpenMP loop at all, so a prefetch cannot occupy every core.
`vcomp140.dll` already ships with the app.

**Side fix: thread stack.** `decode_raw_image_from_file`, `read_raw_metadata_from_file`
and `extract_thumbnail_jpeg` each kept a whole `LibRaw` (~750 KB) on the stack. MSVC
reserves that frame on entry, even for a TIFF, so these calls used three quarters of
a 1 MB thread stack, the default on Windows for the main, render and prefetch
threads. The prefetch work added a few KB elsewhere, which was enough to make
`dfee_session_tests` overflow (0xC00000FD). The three instances now live on the heap,
as `decode_developed_raw`'s already did, and each frame is under 4 KB (51237730).

**Where the remaining time goes** (36–38 s):
- full decode, 8 s: unpack 1.7 s, demosaic 1.9 s, `develop()` 1.9 s, conversions;
- stock character, 7.5 s: double-precision colour maths for every pixel (twelve
  hue-weight `exp(cos)` terms, three colour-space round trips). It is already
  parallel. Making it cheaper changes output: a lookup table or single-precision
  maths would need a visual sign-off.
- about fifteen film stages at 1–2.4 s each, already parallel per pixel;
- post-film stages and writing the file, ~2.5 s.

## Where an Open's Time Goes (re-measured 2026-12-11, after fix 9)

`select_file` per new photo in the browse benchmark (`run.sh browse on`). LibRaw
unpack and process are third-party and unchanged; the rest is our code.

| Photo | `select_file` before fix 9 | After | Of which analysis (before → after) |
|---|---|---|---|
| RW2 | 3331 ms | 2815 ms | ~540 → 226 ms |
| NEF | 2163 ms | 1596 ms | ~540 → 215 ms |
| CR3 | 2153 ms | 1692 ms | ~530 → 217 ms |
| RAF | 2012 ms | 1547 ms | ~520 → 211 ms |
| ARW | 3596 ms | 2906 ms | ~560 → 227 ms |
| DNG | 4377 ms | 3817 ms | ~510 → 217 ms |

Step-by-step profile of our share (temporary timers, removed after measuring):

| Step | Before | After | Notes |
|---|---|---|---|
| Camera-float conversion after `dcraw_make_mem_image` | 79–200 ms | 22–79 ms | now parallel by rows |
| Clip statistics in `fill_decoded_image_from_float_rgb` | 103–116 ms | 19–84 ms | now parallel by rows |
| `analyze_color` | 232–267 ms | 66–75 ms | parallel per-pixel maps; percentiles by selection, not a full sort |
| `analyze_tonal` | 70–83 ms | ~30 ms | selects only the needed ranks |
| `generate_zone_masks` | 41–81 ms | ~16 ms | parallel |
| `analyze_spatial` | 112–130 ms | 75–91 ms | unchanged code; less contention |
| `develop()` | 160–470 ms | same | already parallel |
| `dcraw_make_mem_image` (LibRaw) | 28–98 ms | same | third-party |
| sRGB conversion and resize to 2048 | ~30 ms | same | |
| DCP lookup, DCP load, exposure table, Adobe Color preset | ~10 ms total | same | not ~150 ms as estimated earlier |
| Session bookkeeping (`select_cache_session_state`) | 160–250 ms | same | fix 5 |

What remains in an open is mostly LibRaw (unpack plus process: 0.5–2.4 s
depending on the format), `develop()`, the session bookkeeping and
`analyze_spatial`. Prefetching (fix 6b) is the way to hide the LibRaw part.

## Open Work, in Priority Order

1. **Fix 7: lower resolution while dragging film-stage controls.** Film exposure
   and scan punch still show no frame during a 1 s drag, because one render takes
   650–970 ms. Rendering at reduced size during the drag, then full size on
   release, would give a few frames per second. It does not shorten the settle
   time.
2. **Stock-switch remainder.** `ensure_preview_cache` (~120 ms) and the grain area
   projection (~100 ms) on every stock switch. These are small; investigate only
   after 6 and 7.
3. **Fix 5: cheaper recent-photo cache bookkeeping.** 140–250 ms on every new
   photo. The developer-identity check is not the cause (measured after 3b); the
   cause is not yet identified.
4. **Export remainder (36–38 s).** The stock character stage (7.5 s) is the largest;
   a lookup table or single-precision maths would change output and needs a visual
   sign-off. Then the full decode (~8 s, no step above 2 s) and fifteen parallel
   film stages at 1–2.4 s each. See
   [Full-Resolution Export](#full-resolution-export-fix-10-2026-12-12).

## Known Unrelated Failures

These fail identically with every optimization off and predate this work:
- **Engine:** `dfee_scene_input_tests`, `dfee_scene_linear_tests`, the session
  halation check ("film exposure must grow halo beyond normalization/display
  clamps"), and `dfee_spatial_session_tests`.
- **Desktop:** `v2_inspector` expects a film card label without the "  V2" badge.

## How to Re-measure

- Benchmark scenarios: `tools/interactive-bench/run.sh <browse|browse_next|export|prefetch_yield|rapid|rotate|slider> <on|off> [tag]`.
  - `browse_next` steps through E:/new_raws with the arrow keys (prefetch);
    `prefetch_yield` edits while a prefetch runs; `prefetch_navigation` steps to a
    photo while its build runs and steps again quickly. For a prefetch-only baseline,
    export `DFEE_RESEARCH_PREFETCH_NEXT=0` and run `on`.
  - `export` exports the opened ARW at full size with Portra 400; set
    `DFEE_EXPORT_DIR` to a scratch folder under `test-outputs`. Stage times are
    logged as `DFEE export stage <name> ms=`.
  - `on` uses the shipped defaults.
  - `off` sets every `DFEE_RESEARCH_*` kill switch to 0.
- Analysis:
  - `python tools/interactive-bench/analyse.py <desktop.log>` for drag and
    settle latency;
  - `python tools/interactive-bench/opens.py <desktop.log>` for open-to-shown
    times.
- **Logging.** With `DFEE_PREVIEW_TIMINGS=1`, the app logs each preview revision
  and render stage, `DFEE open decode_raw`, `DFEE open before_preview`,
  `DFEE open embedded_preview`, `DFEE prefetch status= ms= session_mb=`,
  `DFEE open from_prefetch=1` and per-tile timings.
- **Grain build time.** `dfee_spatial_tests` prints `grain field build <case> ms=`.
