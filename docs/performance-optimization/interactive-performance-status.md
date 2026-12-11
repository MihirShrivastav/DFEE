# Interactive Performance: Status and Open Work

Last updated 2026-12-11, on branch `perf/interactive-rendering`.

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
| 9. Parallel developer conversion and faster preview analysis | (this commit) | Every new-photo open 460–690 ms faster; analysis ~0.53 s → ~0.22 s | none (bit-identical output) |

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

1. **Fix 6b: prefetch the next photo.** Fix 9 trimmed our own share of every
   open; what is left is mostly LibRaw, which only prefetching can hide.
   - **Problem.** A new photo still takes 1.5–3.8 s before the film frame appears.
     Fix 4 hides the blank canvas, but not the wait.
   - **Prefetch (6b).** Decode the next photo in the roll while the user edits
     the current one, so a sequential "next" opens like a revisit (~0.3 s). It can
     reuse the 6a cancel token, so an interactive open always stops the prefetch.
   - **Prefetch risks.** Extra CPU and memory while editing; it pays off only when
     the next photo is guessed correctly; it must yield to interactive renders.
2. **Fix 7: lower resolution while dragging film-stage controls.** Film exposure
   and scan punch still show no frame during a 1 s drag, because one render takes
   650–970 ms. Rendering at reduced size during the drag, then full size on
   release, would give a few frames per second. It does not shorten the settle
   time.
3. **Stock-switch remainder.** `ensure_preview_cache` (~120 ms) and the grain area
   projection (~100 ms) on every stock switch. These are small; investigate only
   after 6 and 7.
4. **Fix 5: cheaper recent-photo cache bookkeeping.** 140–250 ms on every new
   photo. The developer-identity check is not the cause (measured after 3b); the
   cause is not yet identified.

## Known Unrelated Failures

These fail identically with every optimization off and predate this work:
- **Engine:** `dfee_scene_input_tests`, `dfee_scene_linear_tests`, the session
  halation check ("film exposure must grow halo beyond normalization/display
  clamps"), and `dfee_spatial_session_tests`.
- **Desktop:** `v2_inspector` expects a film card label without the "  V2" badge.

## How to Re-measure

- Benchmark scenarios: `tools/interactive-bench/run.sh <browse|rapid|rotate|slider> <on|off> [tag]`.
  - `on` uses the shipped defaults.
  - `off` sets every `DFEE_RESEARCH_*` kill switch to 0.
- Analysis:
  - `python tools/interactive-bench/analyse.py <desktop.log>` for drag and
    settle latency;
  - `python tools/interactive-bench/opens.py <desktop.log>` for open-to-shown
    times.
- **Logging.** With `DFEE_PREVIEW_TIMINGS=1`, the app logs each preview revision
  and render stage, `DFEE open decode_raw`, `DFEE open before_preview`,
  `DFEE open embedded_preview` and per-tile timings.
- **Grain build time.** `dfee_spatial_tests` prints `grain field build <case> ms=`.
