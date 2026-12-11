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

**Side fix with fix 4:** portrait RAW previews and library thumbnails were shown
sideways. OpenCV applied the embedded JPEG's EXIF orientation and LibRaw's flip
then rotated it again. The thumbnail cache key is versioned (`v2|`), so old
sideways thumbnails regenerate.

**Why fixes 4 and 8 have no kill switch.**
- Fix 4 only adds a provisional image to the canvas; the render path is untouched.
- Fix 8 produces bit-identical grain. `test_grain_field_fingerprint` in
  `dfee_spatial_tests` pins hashes of the full 61 MP field, recorded from the
  serial builder. The serial path is still reachable with `DFEE_NATIVE_THREADS=1`.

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

## Open Work, in Priority Order

1. **Fix 6: cancel abandoned opens, then prefetch the next photo.**
   *Recommended next.*
   - **Problem.** Opening a new photo still takes 2–4 s before the film frame
     appears (draft decode 1.5–4.4 s, analysis ~0.6 s). Fix 4 hides the blank
     canvas but not the wait. Rapid switching also waits for the decode of a photo
     already left: 4.6 s against 3.2 s.
   - **Step 1: cancellation.** Stop an abandoned decode through LibRaw's progress
     callback or cancel flag. Before relying on it, check which unpackers actually
     honour it mid-decode.
   - **Step 2: prefetch.** Decode the next photo in the roll while the user edits
     the current one, so a sequential "next" opens like a revisit (~0.3 s).
   - **Risks.** Extra CPU and memory while editing; it pays off only when the next
     photo is guessed correctly; it must yield to interactive renders.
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
