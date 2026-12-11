# Interactive Latency Benchmark (2026-12-11)

Status: diagnosis, then fixes 1–3 applied the same day (see "Fixes Applied" at the
end). Fixes 4–8 are not implemented.

## Method

- Desktop Release build (`perf/interactive-rendering`, after 62857fe4), offscreen v2 UI,
  `DFEE_PREVIEW_TIMINGS=1`, AMD Ryzen 5 7535HS. The Films strip is visible, as in
  the default layout, so its 19 film tiles render as they would for a user.
- **Drags are simulated at pointer rate.** A new UI-script step,
  `sweep:<control>=<from>,<to>,<steps>,<interval ms>`, sends one value per interval
  (16 ms = 60 Hz) through `setFilmControl`, the same entry point as the sliders.
  The older performance scripts sent one value every 150 ms or more, which cannot
  show how a drag behaves.
- **Latency** is the log clock from an input (`preview revision request`) to the
  preview that reflects it being accepted for display (`preview revision ready`).
  Actual screen presentation is not captured offscreen; add one frame.
- **Variants:** "on" is the shipping defaults; "off" sets every `DFEE_RESEARCH_*`
  kill switch to 0. One run per scenario and variant: differences under ~20% are
  noise.
- **Reproduce:** `tools/interactive-bench/run.sh <browse|rapid|rotate|slider> <on|off>`,
  then `python tools/interactive-bench/analyse.py <desktop.log>` and
  `opens.py` for photo switches. The scripts are `desktop/tests/ui/perf_bench_*.script`.
  Logs from this run are in `test-outputs/perfb-<scenario>-<variant>/`.

New opt-in instrumentation (only with `DFEE_PREVIEW_TIMINGS`): draft decode and
before-preview time on open, and each film tile's render time.

## Results

### Slider drags: no feedback while dragging

One-second drags (60 values at 16 ms) on a Sony ARW with Portra 400:

| Control | Frames shown during drag | Last input to final frame (on / off) | Engine ms per render (on / off) |
|---|---|---|---|
| Film exposure | **0** | 1068 / 807 | 925 / 685 |
| Scan punch | **0** | 1121 / 793 | 999 / 681 |
| Saturation (post-film) | **0** | 912 / 733 | 808 / 618 |
| Exposure (post-film) | **0** | ~830 / ~1000 | 712 / 929 |

- **Cause:** `EngineController::scheduleRender` restarts a 90 ms single-shot debounce
  on every input. At pointer rate the timer never fires until the pointer stops, so
  exactly one render runs, after the drag. The user sees the old image for the whole
  drag and then waits a further 0.7–1.1 s.
- **The post-film checkpoint never hit.** Saturation and exposure should have reused
  the developed film image (270–330 ms in its candidate study) but ran full renders.
  Every render that misses the checkpoint resets it (`session.cpp`, the
  `research_post_film_checkpoint_.reset()` in `run_film_pipeline`), and the film-tile
  renders go through the same function and always miss. After each edit, 19 tiles
  render and wipe the checkpoint before the next edit arrives.
- The on/off engine differences for these controls are single samples and within
  noise; no optimization measurably helped slider edits in this workload.

### Rotation (straighten) drags: frames rendered, then thrown away

| Drag | Variant | Renders | Shown during drag | Discarded | Engine ms per render | Last input to final frame |
|---|---|---|---|---|---|---|
| 0→8°, 60 Hz, 1 s | on | 4 | **0** | 3 | 55 | 64 ms |
| 8→−4°, 30 Hz, 2 s | on | 21 | **0** | 20 | 60 | 72 ms |
| −4→0°, 60 Hz, 0.5 s | on | 6 | **0** | 5 | 55 | 63 ms |
| 0→8°, 60 Hz, 1 s | off | 1 | 0 | 0 | 641 | 748 ms |
| 8→−4°, 30 Hz, 2 s | off | 1 | 0 | 0 | 688 | 794 ms |

- **The geometry checkpoint works:** rotation renders take ~55–60 ms instead of
  ~650 ms, and the frame after release arrives in ~65 ms instead of ~750 ms.
- **But no frame is shown during the drag.** Fast dispatch renders continuously, yet
  `RenderWorker::doRender` only publishes a result whose revision equals the
  *latest* requested revision (`EngineController::isCurrentPreviewRevision`). During
  a drag a newer value always arrives while the previous one renders, so 28 of 31
  completed frames were discarded. The image freezes, then jumps on release. This is
  the reported rotation lag.
- At 60 Hz, only 4 renders ran in 1 s, because film tiles take the idle worker in the
  16 ms gaps between inputs (50–140 ms each) and the next rotation render waits.

### Photo switching

Open to first film preview, browsing six RAWs with 2.5 s pauses:

| Photo | Open → shown (on) | Draft decode | Preview analysis | Recent-cache bookkeeping |
|---|---|---|---|---|
| Panasonic RW2 | 3880 ms | 2895 | 607 | 236 |
| Nikon NEF | 2640 | 1662 | 610 | 231 |
| Canon CR3 | 2873 | 1866 | 619 | 240 |
| Fuji RAF | 2476 | 1527 | 595 | 210 |
| Sony ARW | 4144 | 3194 | 633 | 212 |
| Leica DNG | 5429 | 4442 | 627 | 217 |
| Back to ARW (recent) | **338** | 0 | 10 | 202 |
| Back to DNG (recent) | **343** | 0 | 10 | 202 |
| Back to RAF (not recent) | 2435 | 1482 | 602 | 212 |

With every optimization off, new photos took the same 2.4–5.3 s, and the two
revisits took 4.2 and 5.4 s.

- **Every new photo costs 2.4–5.4 s, with or without the optimizations.** The draft
  RAW decode is 60–80% of it; [raw-open-stage-screen.md](raw-open-stage-screen.md)
  shows that is LibRaw's single-threaded unpack. Preview analysis adds ~0.6 s.
  Nothing is shown during that time.
- **The recent-photo cache works for returning to the previous photo** (~340 ms
  instead of 4–5 s), and only for that one photo.
- **It costs ~200–260 ms on every new photo** (`select_cache_session_state`, against
  5–8 ms with it off), so forward browsing through new photos is slightly slower.
- **Rapid switching waits on abandoned work.** Opening four photos 250 ms apart, the
  last one appeared after 4.6 s, against ~3.2 s for its own open: the decode of a
  photo the user had already left ran to completion first. Skip-obsolete-open only
  skips that photo's render, not its decode or analysis.
- After every open, 19 film tiles render (~1 s of worker time); a new open waits for
  the tile in flight (16–26 ms measured here).

### Film switches

Selecting Portra 400 took 2.2–2.8 s; Gold 200, 2.5 s. 1.65 s of the Portra render
was `grain_source_field`: the grain field is generated at the photo's full source
resolution, and its seed includes the stock, so every first visit to a stock builds
a new one.

## Diagnosis Summary

| Symptom | Main cause | Evidence |
|---|---|---|
| Sliders feel dead while dragging | Trailing debounce restarts on every input | 0 frames during 1 s drags |
| Slider edits slow to settle | Full 0.7–1.0 s render; post-film checkpoint wiped by tile renders | No checkpoint hits logged |
| Rotation laggy | Completed intermediate frames discarded as "stale" | 28 of 31 rotation frames discarded |
| Photo switch slow | Single-threaded RAW unpack + analysis, nothing shown meanwhile | 2.4–5.4 s per new photo |
| Rapid switching slower still | In-flight decode of an abandoned photo is not cancelled | 4.6 s vs 3.2 s |
| Film switch slow | Full-resolution grain field per stock | 1.65 s of 2.4 s |

## Candidate Fixes (ranked by benefit for effort)

1. **Publish newer-than-shown frames.** Accept a completed preview when it belongs
   to the current open and is newer than the last frame shown, instead of only the
   latest request. The final request still renders and replaces it. Desktop only.
   Expected: rotation shows ~10–15 frames/s during the drag, using the checkpoint
   that already works.
2. **Throttle instead of debounce.** Dispatch the first input of a drag at once and
   keep latest-wins coalescing (`dirty_`) while the worker is busy. Expected: slider
   feedback at the render rate during a drag, and no added 90 ms on the first input.
3. **Hold film tiles while the user is editing**, for example until ~1 s after the
   last input, and **reset the post-film checkpoint only on preview misses**, not on
   tile or proxy renders. Expected: the post-film checkpoint starts hitting, and
   drag renders stop queuing behind tiles.
4. **Show something at once on open.** Display the embedded JPEG or the library
   thumbnail scaled up while the RAW decodes, the way Lightroom and darktable show
   embedded previews. This hides most of the 2.4–5.4 s without touching the decoder.
5. **Make the recent-photo bookkeeping cheap** (move rather than copy the outgoing
   photo's buffers); it now taxes every new photo by ~200 ms.
6. **Cancel abandoned opens.** LibRaw supports cancellation via the progress callback
   or `setCancelFlag()`; which unpackers check it mid-decode must be qualified per
   format. Prefetching the next photo in the strip is a larger follow-up with its own
   memory budget.
7. **Drag-time preview resolution** for film-stage controls (render at a reduced edge
   during a drag, full 1024 on release) if 0.7–1.0 s renders are still too slow after
   1–3. This changes the image during the drag and needs its own fidelity check.
8. **Grain field per stock:** investigate caching or preview-resolution generation;
   it must keep grain identical in the final preview and export.

Fixes 1–3 are desktop scheduling changes with no effect on the rendered pixels.

## Limits

- One run per scenario and variant on one laptop. The large effects (0 frames
  during drags, 28 of 31 frames discarded, 2.4–5.4 s opens, ~340 ms revisits) are far
  outside run-to-run noise; small on/off differences are not.
- Offscreen: QML paint and the compositor are not measured.
- The sweep step calls the engine's control setter directly, as a slider drag does,
  but does not go through the slider's own event handling.

## Fixes Applied (2026-12-11)

| Fix | Change | Kill switch |
|---|---|---|
| 1 | A finished preview is shown when it belongs to the current photo and is newer than the frame on screen (`PreviewScheduling.h`) | `DFEE_RESEARCH_PUBLISH_INTERMEDIATE` |
| 2 | Previews dispatch on the next event-loop turn instead of after a restarting 90 ms debounce; a busy worker keeps only the latest request | `DFEE_RESEARCH_PREVIEW_THROTTLE` |
| 3a | Film tiles wait until 800 ms after the last edit | `DFEE_RESEARCH_TILE_HOLD` |
| 3b | Only a checkpoint-eligible preview resets the post-film checkpoint; tiles and other look proxies leave it | (with `DFEE_RESEARCH_POST_FILM_CHECKPOINT`) |
| — | The RAW developer identity (an enumeration of every Adobe Standard DCP, ~150 ms) is reused for 2 s within a session | none |

The last row was needed by 3b. Once the post-film checkpoint survived, every preview
re-validated it, and that validation enumerated Adobe's camera profiles on each
render (~150 ms), which slowed rotation frames from ~55 to ~180 ms. The same
enumeration already ran inside every eligible film render and twice on each photo
open. A change to Adobe's profiles is now noticed within 2 seconds instead of on the
next render; the source file's identity is still checked on every render.

Results, same scripts and machine, shipping defaults (`test-outputs/perfb-fix2-*`,
`perfb-fix3-browse-on`):

| Interaction | Before | After |
|---|---|---|
| Rotation 2 s drag at 30 Hz: frames shown during drag | 0 of 21 (20 discarded) | 20 of 22 (0 discarded), ~10 frames/s |
| Rotation 1 s drag at 60 Hz: frames shown | 0 | 6 |
| Rotation: last input to final frame | 63–72 ms | 54–253 ms |
| Saturation 1 s drag: frames shown / settle after last input | 0 / 912 ms | 4 / 98 ms |
| Exposure (post-film) 1 s drag: frames shown | 0 | 4 |
| Saturation render, engine | 808 ms (checkpoint never hit) | 77–80 ms typical (hits) |
| Film exposure 1 s drag: frames shown / settle | 0 / 1068 ms | 0 / 682 ms |
| Scan punch 1 s drag: frames shown / settle | 0 / 1121 ms | 0 / 673 ms |
| New photo open → shown | 2.4–5.4 s | 2.0–4.2 s (decode varies run to run; not claimed) |
| Return to previous photo | 338–343 ms | 329–348 ms |

- **Film-stage controls** (film exposure, scan punch) still show no frame during a
  1 s drag: a full film render takes 650–970 ms, so the first frame lands after the
  drag. They settle ~0.4 s sooner because nothing waits behind tiles or a debounce.
  Fix 7 (drag-time preview resolution) is the next step for them.
- **Settling** can take up to one extra render: the final value waits for the render
  in flight. For rotation that is ~55–250 ms.
- One browse run had two opens at 21 s and 29 s with every stage 5–7× slower,
  followed by unusually fast opens; a repeat run was normal. It was treated as
  transient machine load, not attributed to the change.

Verification: `preview_scheduling_tests` (new, 6 cases); the post-film session test
gained "film tile between edits, then an edit still hits, with exact JPEG parity"
(failed before 3b, passes after); `dfee_session_tests` optimization exactness tests
pass; desktop CTest 9/9; UI scripts `performance_*`, `smoke`, `v2_canvas`, `v2_crop`,
`v2_crop_mode`, `v2_films_live`, `v2_looks`, `v2_tray`, `v2_develop_looks`, `v2_peek`,
`v2_tray_scene_light`, `v2_exposure_compare`, `v2_grain_loupe`, `v2_develop_scan`,
`v2_boot` and `gallery` pass. `v2_inspector` fails on a film card label (it expects
the name without the "  V2" badge), which predates this change. The engine's
pre-existing failures (scene_input, scene_linear, the session halation check,
spatial_session) are unchanged.

## Fix 4: Embedded Preview While a Photo Opens (2026-12-11)

While a photo opens, the canvas now shows the camera's embedded JPEG. The film
frame replaces it when the decode and first render finish. Until now the canvas
showed "Open a photo" for the whole open.

- **How it works.** `provisionalPreview` in `FlCanvas.qml` loads
  `image://embedded/<path>` asynchronously on Qt's image threads, so it never
  waits on the render worker. It is unedited and uncropped by design, and is
  hidden for files without an embedded preview. The provider is the library
  thumbnail provider without its disk cache: these images are large and seen
  once per open.
- **Signal order.** `openFile` now emits `hasImageChanged` only after
  `currentFile` names the new photo. Before this, the stand-in first asked for
  the photo being left, so every open extracted two previews.
- **Orientation bug, also in library thumbnails.** `extract_thumbnail_jpeg`
  rotated portrait previews twice: OpenCV applied the JPEG's own EXIF
  orientation, then LibRaw's flip was applied again. It now decodes with
  `IMREAD_IGNORE_ORIENTATION`, so LibRaw's flip is the only rotation. Thumbnail
  cache keys gained a `v2|` prefix so sideways cached thumbnails regenerate.
  - The env-gated RAW test in `test_core` now checks that the embedded preview
    has the developed frame's orientation. It failed before the fix and passes
    after, on ARW, RW2, NEF, CR3, RAF and DNG samples.
- **Reduced-scale decode.** Many cameras embed a full-size JPEG (the ILCE-7CR's
  is 6336 × 9504). libjpeg now decodes at ½, ¼ or ⅛ scale when that still
  covers the requested edge (`IMREAD_REDUCED_COLOR_*`).

Browse benchmark (`perf_bench_browse`, one run). Times are measured from the
`open` step. For "embedded preview shown", the log line marks when extraction
finished.

| Photo | Embedded preview shown | Film frame shown |
|---|---|---|
| P1000486.RW2 | 40 ms | 3518 ms |
| 8194916651.nef | 56 ms | 2180 ms |
| 3176300982.cr3 | 119 ms | 2785 ms |
| 1357382037.raf | 92 ms | 2311 ms |
| 3183888274.arw | 88 ms | 3612 ms |
| 0481027099.dng | 289 ms | 4073 ms |

Before the reduced-scale decode, the same opens took 46–635 ms to the embedded
preview. On a revisit served by the recent-photo cache, the film frame (250–300 ms)
can arrive first; the stand-in is then never shown.

Verification:
- new UI script `v2_provisional_preview` (failed before, passes);
- `dfee_tests` with `DFEE_TEST_RAW` on six cameras;
- desktop CTest 9/9;
- UI scripts `smoke`, `v2_canvas`, `v2_crop`, `v2_crop_mode`, `v2_boot` and
  `gallery`.

## Fix 8: Grain Field Build on Film Switches (2026-12-11)

A film switch rebuilds the grain field. The field's seed includes the stock and its
grain shape, so no stock can reuse another stock's field. On large frames the field
is not full-resolution: it is six repeating noise tiles (three at 2048 px, three at
1728 px) that are drawn, filtered to the grain cell, and shaped. Profiled at
6336 × 9504, a colour stock's field took ~1.2 s:

- ~0.45 s drawing the noise (one serial random stream);
- ~0.7 s filtering the six tiles (each `filter2D` with a 21 × 21 kernel runs on one core);
- the rest normalising and mixing.

**Change:** every tile's noise is drawn first, in the original stream order, and the
six tiles are then filtered and shaped in parallel through `parallel_for_index`,
which honours `DFEE_NATIVE_THREADS`. Each tile goes through exactly the same
arithmetic, so the grain is bit-identical.

- **Exactness test.** `test_grain_field_fingerprint` (dfee_spatial_tests) pins
  hashes of the full 61 MP field for three cases: colour, B&W, and colour with
  correlated grain on the negative (including the coarse plane). The hashes were
  recorded from the serial builder and pass unchanged on the parallel one.
- **Memory.** All six tiles are drawn before shaping, which adds up to ~100 MB of
  transient memory during the build. The retained field is unchanged.

| 61 MP field (test, 12 cores) | Before | After |
|---|---|---|
| Colour stock | 1017 ms | 599–671 ms |
| Colour, correlated, on-negative | 1100 ms | 617–626 ms |
| B&W stock (two tiles) | 329 ms | 275–321 ms |

The app was timed on the ILCE-7CR ARW at a 1024 px preview, one run:

| Switch | Grain field | Whole stock switch |
|---|---|---|
| → Portra 400 | 870 ms | 2040 ms |
| → Gold 200 | 763 ms | 1688 ms |
| → Reala 100 | 715 ms | 1442 ms |

Before this change the benchmark measured 1.65 s for the field and 2.2–2.8 s for a
switch, on a different run.

**What remains.** The grain field is still about half of a stock switch, and most
of it is the serial noise draw. Speeding up the draw would change the random
stream, and with it the grain pattern of every photo and export; that is a product
decision, not a free optimisation. The next costs are `ensure_preview_cache`
(~120 ms) and the grain area projection (~100 ms).

Verification:
- `dfee_spatial_tests`, including the new fingerprint test;
- engine CTest, where the four known failures (scene_input, scene_linear, the
  session halation check, spatial_session) are unchanged;
- desktop CTest 9/9;
- UI scripts `v2_grain_controls`, `v2_correlated_grain`, `v2_grain_loupe`,
  `v2_grain_detail`, `v2_films_live` and `smoke`.

## Fix 6a: Cancelling the Open of a Photo Already Left (2026-12-11)

How it works, where cancellation is noticed, and the per-format limits are on the
[status page](interactive-performance-status.md#how-cancelling-an-open-works-fix-6a).

`perf_bench_rapid` (one run each) opens four photos 400 ms apart after the first
photo. The second run only sets `DFEE_RESEARCH_CANCEL_OPEN=0`; every other default
is on.

| | Cancel on | Cancel off |
|---|---|---|
| Worker free after the last request | 190 ms | 990 ms (finished the NEF open: 2.2 s) |
| Abandoned opens | 3 cancelled after 403–557 ms of work | 1 ran to the end; its render was skipped |
| Last photo shown after its request | 3.90 s | 4.64 s |

The saving per skipped photo is the remaining decode of the photo the user left.
It is largest for slow files and for skips early in an open.

**Measured on the way: where an open's time goes.** Unpack and process are LibRaw;
"developer" is our own work after LibRaw. Analysis is ~0.5 s on every format.

| Photo | Unpack | Process | Developer |
|---|---|---|---|
| RW2 | 991 ms | 620 ms | ~920 ms |
| NEF | 584 ms | 193 ms | ~670 ms |
| CR3 | 478 ms | 236 ms | ~720 ms |
| RAF | 133 ms | 325 ms | ~830 ms |
| ARW | 1491 ms | 416 ms | ~925 ms |
| DNG | 1895 ms | 549 ms | ~1230 ms |

Our own share of every open is as large as LibRaw's. It is the next profiling
target; see the status page.

## Fix 9: Our Share of an Open (2026-12-11)

**Profile.** Temporary timers inside the developer, the decode fill and the
analysis, on six cameras. The largest costs of our own were `analyze_color`
(232–267 ms, mostly a full sort per percentile), the clip statistics
(103–116 ms), the camera-float conversion (79–200 ms), `analyze_spatial`
(112–130 ms) and `analyze_tonal` (70–83 ms). DCP lookup and preset loading were
~10 ms in total, not the ~150 ms estimated earlier.

**Changes, all exact.**
- Camera-float conversion and clip statistics: parallel by rows through
  `dfee/parallel.hpp`; per-row integer counts and min/max combined in order.
- `analyze_color`: per-pixel lightness, chroma, hue and EV maps computed in
  parallel, then accumulated serially in the original order.
- `percentile()` and `analyze_tonal`: `std::nth_element` selection instead of a
  full sort.
- `generate_zone_masks`: parallel.

**Exactness.** Decode and Portra 400 preview hashes identical before and after on
RW2, NEF, CR3, RAF, ARW and DNG; pinned synthetic analysis and TIFF fingerprints
in `test_open_path_fingerprints`.

**Browse benchmark** (`run.sh browse on`), `select_file` per new photo:

| Photo | Before | After |
|---|---|---|
| RW2 | 3331 ms | 2815 ms |
| NEF | 2163 ms | 1596 ms |
| CR3 | 2153 ms | 1692 ms |
| RAF | 2012 ms | 1547 ms |
| ARW | 3596 ms | 2906 ms |
| DNG | 4377 ms | 3817 ms |

Analysis per open fell from ~0.53 s to ~0.22 s. Revisits are unchanged (~0.2 s).

## Fix 6b: Prefetching the Next Photo (2026-12-11)

`run.sh browse_next`: open 0481027099.dng, pause 7 s, step Right three times and
Left once through E:/new_raws (CR3 files). Baseline: shipped defaults with only
`DFEE_RESEARCH_PREFETCH_NEXT=0`.

| Step | Prefetch off | Prefetch on |
|---|---|---|
| Next photo 1 | 1227 ms | 274 ms (from prefetch) |
| Next photo 2 | 1124 ms | 256 ms (from prefetch) |
| Next photo 3 | 1427 ms | 255 ms (from prefetch) |
| Back one photo | 229 ms | 261 ms (recent-photo cache) |

Each prefetch took 0.9–1.2 s and started ~1.7 s after the photo was shown. Session
caches peaked at 274 MB.

**Cost: an edit during a running prefetch** (`run.sh prefetch_yield`: a sweep starts
2.1 s after the photo is shown, inside the prefetch):

| Sweep | Prefetch off: first frame | Prefetch on: first frame |
|---|---|---|
| Saturation | 91 ms | 207 ms |
| Exposure | 67 ms | 181 ms |

The prefetch was cancelled after 487–544 ms of work and finished at the next quiet
moment. The extra ~110 ms is LibRaw reaching a cancel point in the CR3 decoder; for
RW2 it can be up to ~1 s. Moving the decode off the worker thread is listed as the
follow-up. Random-order opens (`run.sh browse`) are unchanged: no library folder is
selected there, so nothing is prefetched.

### Fix 6b, second commit: the prefetch on its own thread

The first version ran on the render worker, so an edit during it waited for LibRaw
to reach a cancel point. The build now runs on a low-priority thread with a per-thread
core budget; only the install runs on the render worker.

`run.sh prefetch_yield` with the sweep 0.9 s after the photo is shown, inside the
build (a build starts at 0.3 s and runs ~1.8–3 s). First-frame latency of the sweep:

| Configuration | Saturation | Exposure | Build time |
|---|---|---|---|
| Prefetch off | 93–98 ms | 83–85 ms | |
| On the render worker (first commit, sweep at 2.1 s) | 207 ms | 181 ms | ~1.0 s |
| Own thread, 2 cores | 127–139 ms | 128–202 ms | 2.0–3.3 s |
| Own thread, 4 cores (default on 12 cores) | 96–113 ms | 80–83 ms | ~1.8 s |

Settle times (`first_input_to_final_shown`) were unchanged in every configuration
(saturation 5.2–5.3 s with prefetch, 6.2–6.3 s without; exposure 1.03–1.11 s). With
2 cores the build lasts longer, so it overlaps the edit for longer; 4 cores was
better on both counts. The default is a third of the cores, between 1 and 4.

`run.sh browse_next` (4 cores): next photo shown in 278–337 ms from the prefetch,
against 1346–1420 ms with only `DFEE_RESEARCH_PREFETCH_NEXT=0`.

`run.sh prefetch_navigation`:
- **Right 0.9 s after a photo is shown, while its neighbour is still building.** The
  open waited for the build and used it (`select_file` 147 ms; shown after 1.48 s,
  about what a fresh decode takes). No second decode ran beside it.
- **Right twice 150 ms apart.** The stale build was cancelled and stopped ~100 ms
  later; the waiting open was dropped and the second photo opened.
- **Left during a build.** The wrong guess was cancelled; the photo opened normally.

All steps ended on the expected photo with an empty status.
