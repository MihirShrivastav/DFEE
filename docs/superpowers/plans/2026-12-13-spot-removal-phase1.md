# Spot Removal Phase 1 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Click-to-heal spot removal with physical dust repair, source-patch healing and cloning. It includes a Visualize Spots view and a spot sync action, and runs before the film look, in source coordinates.

**Architecture:**
- **Engine.** A new `dfee/spots` module heals a scene-linear `Image` from a list of `Spot`s. `EngineSession` applies it to the pipeline source before the pre-film sliders, in preview, neutral and export alike, and caches the healed source.
- **Geometry mapping.** A new `dfee/geometry_map` maps points between source and output, matching `apply_geometry` exactly, so the canvas can draw spots on the cropped and rotated view.
- **Desktop.** Spots are stored as a per-photo `spots` control, a list of maps. The canvas gains a Spot tool modelled on Crop.

**Tech Stack:** C++20 with OpenCV (core, imgproc, photo) in `cpp_engine`; Qt 6.8 / QML desktop; `dfee_tests` / `test_session` engine tests; offscreen `DFEE_UI_SCRIPT` UI scripts.

**Spec:** `docs/superpowers/specs/2026-12-13-spot-removal-design.md` (Phase 1 only)

## Global Constraints

- **No learned models.** Use OpenCV only. `cv::inpaint` is allowed only for spots under 3 px radius at the working resolution.
- **Patent caution.** Do not use or port Adobe's PatchMatch code. The heal follows Pérez et al. 2003 (Poisson image editing: guided interpolation of the boundary difference). Dust repair follows Zhou & Lin 2007 (attenuation `I = α·U`, with α colourless and smooth). Cite both in `spots.hpp`.
- **Spot coordinates are normalised to the decoded, oriented source before geometry.**
  - x and y are in [0,1].
  - `radius` is a fraction of the source's long edge.
  - The source offset is (`source_dx`, `source_dy`), also a fraction of the long edge.
- **Modes and defaults.**
  - Modes: `auto` (default), `repair`, `heal`, `clone`.
  - `feather` defaults to 0.5 and `opacity` to 1.0.
  - Auto picks Repair when the estimated α_min ≥ **0.35** and the attenuation is near-colourless (per-channel α spread ≤ **0.08**). Otherwise it picks Heal.
- **Pipeline placement.**
  - Spots apply to `*source.rgb_linear` before `apply_pre_film_preview_sliders`.
  - This holds in `run_neutral_pipeline`, `run_film_pipeline` and both `export_image` pre-film paths.
  - Spots are applied in list order, each to the image as healed so far.
  - Geometry stays last.
- **Determinism and parity.**
  - Every spot parameter is stored, including the source offset, which is chosen once when the spot is placed. Rendering never searches.
  - Preview against export stays within the existing parity budget: mean under 1 and max ≤ 8 on 8-bit, after downscaling.
- **Copy look, presets and Reset leave `spots` alone**, the same as crop.
- **Engine tests use `check(...)`, never a bare `assert`.** UI tests are offscreen scripts. Never inject global input.
- **Desktop.** After desktop changes, rebuild Release. Run desktop ctest with the Qt bin and vcpkg bin directories on PATH.
- **Visual review.** Review renders are ~1024 px preview JPEGs named `<stock>_<subject>.jpg`. Keep verification runs minimal.
- **Git.** Never add Co-Authored-By lines. Stage only this plan's files. Branch `feat/spot-removal` from `perf/interactive-rendering`. Never merge or push without asking.

## Review Focus

1. **Spots at the image edge.** A spot whose ring or source lies partly outside the frame must not crash or smear the frame edge. It heals using the in-frame pixels only. Pinned in Task 3 by `test_spot_edge_is_safe`.
2. **Overlapping spots, and a source over another spot.** Spots apply in order on the progressively healed image, so a later source never copies dust that an earlier spot removed. Pinned in Task 4 by `test_spots_apply_in_order`.
3. **Tiny and huge spots.**
   - A spot under 3 px at the preview scale still heals, using the inpaint micro-fallback.
   - A spot 15% of the long edge heals within the time bound: under 150 ms at 1600 px.
   - Pinned in Task 3 by `test_spot_size_extremes`.
4. **Clipped or very bright surroundings.**
   - α estimation is invalid when the ring is clipped (any channel ≥ 0.98 of the source maximum on rendered input, or saturated on RAW).
   - Auto must choose Heal there, never divide.
   - Pinned in Task 2 by `test_repair_rejects_clipped_ring`.
5. **Switching photos.** Photo A's spots must never render on photo B. Copy look, presets and Reset must not carry spots. Pinned in Task 6 by the desktop test `spots_are_per_photo`.

---

### Task 1: Spot Model, Request Field and Geometry Mapping

**Files:**
- Create: `cpp_engine/include/dfee/spots.hpp` (types only in this task)
- Create: `cpp_engine/include/dfee/geometry_map.hpp`, `cpp_engine/src/geometry_map.cpp`
- Modify: `cpp_engine/include/dfee/bridge_types.hpp` (`NativePreviewRenderRequest`)
- Modify: `cpp_engine/CMakeLists.txt`
- Test: `cpp_engine/tests/test_core.cpp`

**Interfaces:**
- Produces:
  ```cpp
  namespace dfee {
  enum class SpotMode { Auto, Repair, Heal, Clone };
  struct Spot {
      std::string id; std::string origin = "manual";       // manual | detected
      float x = 0, y = 0, radius = 0;                        // normalized (radius: of long edge)
      SpotMode mode = SpotMode::Auto;
      float source_dx = 0, source_dy = 0;                    // normalized to long edge
      float feather = 0.5F, opacity = 1.0F;
  };
  [[nodiscard]] std::optional<SpotMode> parse_spot_mode(std::string_view);   // "auto"|"repair"|"heal"|"clone"
  [[nodiscard]] std::string_view spot_mode_name(SpotMode);
  // geometry_map.hpp
  struct Point2 { float x = 0, y = 0; };
  [[nodiscard]] Point2 map_source_to_output(const GeometryParams& g, int src_w, int src_h, Point2 src_px);
  [[nodiscard]] Point2 map_output_to_source(const GeometryParams& g, int src_w, int src_h, Point2 out_px);
  [[nodiscard]] std::pair<int,int> geometry_output_size(const GeometryParams& g, int src_w, int src_h);
  }
  ```
  - Pixel coordinates use pixel centres, the OpenCV convention.
  - `NativePreviewRenderRequest` gains:
    - `std::vector<Spot> spots;`
    - `bool visualize_spots = false;`
    - `float visualize_spots_threshold = 0.5F;` (range 0..1)

- [ ] **Step 1: Cut the branch.** `git checkout -b feat/spot-removal`.
- [ ] **Step 2: Write the failing test `test_geometry_map_matches_apply_geometry`.**
  - Build a 301×199 black `Image` with one white pixel at (217, 61).
  - Run each of these `GeometryParams` through `apply_geometry`, then find the brightest output pixel:
    - identity;
    - `flip_h`;
    - `rotate_quadrant=1`;
    - `rotate_quadrant=3` + `flip_v`;
    - `straighten_deg=7.5`;
    - `straighten_deg=-12` + crop (0.1, 0.05, 0.7, 0.8);
    - `rotate_quadrant=2` + `straighten_deg=4` + crop (0.2, 0.2, 0.5, 0.5).
  - Checks:
    - `map_source_to_output` lands within 1.0 px of the brightest output pixel;
    - `geometry_output_size` equals the output's size;
    - `map_output_to_source(map_source_to_output(p))` returns `p` within 0.01 px.
  - Also `test_spot_mode_names`: round-trip all four names; `parse_spot_mode("x")` is nullopt.
- [ ] **Step 3: Build and run.** Run `cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_tests`. Expected: a compile error, because `geometry_map.hpp` doesn't exist yet. That counts as RED.
- [ ] **Step 4: Implement `geometry_map.cpp`.**
  - Mirror `apply_geometry`'s order exactly: flip, quadrant, straighten (rotation about the centre with OpenCV's matrix, then the inscribed-rect offset `rx, ry` from `straightened_inscribed_size`), then `normalized_crop_rect`.
  - If those helpers are file-static in `renderer.cpp`, move them to `geometry_map.cpp` and declare them in `geometry_map.hpp`, so the two can't drift apart.
  - Add the `spots.hpp` types and the request fields. Add `src/geometry_map.cpp` to CMake.
- [ ] **Step 5: Run dfee_tests.** Expected: PASS, with both new tests printing `passed`.
- [ ] **Step 6: Commit.** `feat(engine): spot model and source/output geometry mapping`.

### Task 2: Dust Repair (Attenuation Model)

**Files:**
- Create: `cpp_engine/src/spots.cpp`
- Modify: `cpp_engine/include/dfee/spots.hpp`, `cpp_engine/CMakeLists.txt`
- Test: `cpp_engine/tests/test_core.cpp`

**Interfaces:**
- Produces:
  ```cpp
  struct SpotPx { float cx, cy, r; float feather; };          // pixel units on the working image
  struct DustEstimate { bool valid = false; float alpha_min = 1; float alpha_spread = 0; std::vector<float> alpha; }; // alpha: per-pixel (luma) in the spot's bounding box, row-major
  [[nodiscard]] SpotPx spot_to_pixels(const Spot&, int width, int height);
  [[nodiscard]] DustEstimate estimate_dust(const Image& linear, const SpotPx&, float clip_level);
  void repair_dust(Image& linear, const SpotPx&, const DustEstimate&, float opacity);
  ```

**Algorithm.** Pin these; the tests don't determine them:
1. The working box is the spot's bounding box grown to `1.6·r`. The ring is `r ≤ d ≤ 1.6·r`.
2. Take a low-pass of each channel: a Gaussian with σ = max(1, r/4).
3. **Background.** Inside the disk, fill the low-passed image harmonically from the ring: a membrane solution of Laplace's equation with the ring as Dirichlet data. Solve it with the coarse-to-fine Gauss-Seidel helper `solve_membrane` that Task 3 reuses. That helper lives in `spots.cpp` and is declared in an internal detail namespace.
4. Raw per-pixel α per channel = low-pass ÷ background, clamped to [0.05, 1.2].
5. **Colourless check.** `alpha_spread` is the 90th-percentile spread of per-pixel max−min α across channels. Repair uses the luma α for all three channels.
6. **Smoothing.** Make the luma α radially smooth: the median over 16 angular bins at each radius step, with monotone non-decreasing smoothing outward to α=1 at `d = r`.
7. **Validity.** The estimate is invalid when:
   - any ring pixel has a channel ≥ `clip_level`; or
   - the ring has fewer than 12 in-frame pixels; or
   - the ring's coefficient of variation exceeds 0.6, which means the background is too busy for the membrane.
8. **Repair.** `U = I / α`, blended by `opacity` and by a feather weight that is 1 inside `r·(1−feather·0.5)` and falls with a smoothstep to 0 at `r`.

- [ ] **Step 1: Write the failing tests.** Use a seeded RNG. The texture is sum-of-sines plus Gaussian noise with σ=0.004, at mean 0.18 linear.
  - **`test_repair_recovers_texture_under_dust`.** Apply α(d) = 1 − 0.3·smoothstep falloff (α_min 0.7) at r=24 px. Then:
    - `estimate_dust` is valid, with `alpha_min` in [0.62, 0.78] and `alpha_spread` < 0.03;
    - after `repair_dust`, the RMS error against the clean texture inside the disk is < 2.5 × the noise σ;
    - the correlation of the high-pass inside the disk with the clean texture is > 0.9, which shows detail was recovered rather than filled.
  - **`test_repair_rejects_coloured_or_clipped`.**
    - A disk with α = (0.7, 0.9, 0.9) gives `alpha_spread` > 0.08.
    - A ring set to 1.0 with `clip_level` 0.98 gives `valid == false`. This is `test_repair_rejects_clipped_ring`, Review Focus 4.
  - **`test_repair_identity_on_clean`.** A spot on clean texture gives `alpha_min` > 0.95, and repair changes the RMS by < 0.5 × σ.
- [ ] **Step 2: Run.** Expected: a compile failure (RED).
- [ ] **Step 3: Implement** the interfaces and algorithm above in `spots.cpp`.
- [ ] **Step 4: Run dfee_tests.** Expected: PASS.
- [ ] **Step 5: Commit.** `feat(engine): dust repair by attenuation estimate (Zhou & Lin model)`.

### Task 3: Heal, Clone, Auto Source and the Spot Applier

**Files:**
- Modify: `cpp_engine/src/spots.cpp`, `cpp_engine/include/dfee/spots.hpp`
- Test: `cpp_engine/tests/test_core.cpp`

**Interfaces:**
- Produces:
  ```cpp
  [[nodiscard]] Point2 find_spot_source(const Image& linear, const SpotPx& spot);  // returns pixel offset (dx, dy)
  void heal_spot(Image& linear, const SpotPx& spot, Point2 offset_px, float opacity);
  void clone_spot(Image& linear, const SpotPx& spot, Point2 offset_px, float opacity);
  struct SpotApplyReport { int repaired = 0, healed = 0, cloned = 0, skipped = 0; std::vector<std::string> modes; };
  SpotApplyReport apply_spots(Image& linear, const std::vector<Spot>& spots, float clip_level);
  ```

**Algorithm:**
- **`find_spot_source`.** Pick the candidate offset whose source disk best matches the spot's ring and the source's own ring.
  - Candidates: 24 angles × 3 distances (2.2r, 3r, 4.5r), all in frame.
  - Score: the SSD over the ring (1.0–1.4·r) of the candidate against the target ring, on a Gaussian low-pass (σ=1) plus gradient magnitude. Lower is better.
  - Penalise sources overlapping the target by more than 0.
  - Ties go to the nearest.
- **`heal_spot`** (Pérez 2003):
  - Copy the source disk.
  - Add the membrane `M` that solves Laplace's equation inside the disk with boundary value `target − source` on the disk edge. This is `solve_membrane`, per channel.
  - Blend with the feather weight and the opacity.
- **`clone_spot`.** Copy the source with the feather weight. No membrane.
- **`apply_spots`** walks the list in order on `linear`:
  - Convert each spot with `spot_to_pixels`.
  - Skip a spot if `r < 0.5` px or it lies entirely outside the frame.
  - If `r < 3`, use `cv::inpaint(TELEA)` on that box, at float precision through a 16-bit round trip, and count it as healed.
  - For `Auto`: run `estimate_dust`. If it is valid and `alpha_min` ≥ 0.35 and `alpha_spread` ≤ 0.08, Repair. Otherwise Heal.
  - Out-of-frame parts of the ring and source are ignored; only in-frame pixels count.

- [ ] **Step 1: Write the failing tests.**
  - **`test_heal_has_no_seam`.** Synthetic dust disk at α 0.2, opaque, on texture with a linear gradient; r=20. After Auto:
    - the report says `healed == 1`;
    - the mean |∇| on the disk boundary circle is within 1.5× the mean |∇| on the ring;
    - the mean difference between the inside and the ring is < 0.01.
  - **`test_heal_keeps_grain`.** Texture plus i.i.d. noise with σ=0.02 (the grain). After Heal, the high-pass variance inside the disk is within ±10% of the ring's. This is the spec's quality bar 2.
  - **`test_clone_copies_source`.** In the disk core (d < 0.5r), the pixels equal the source pixels exactly.
  - **`test_find_source_prefers_matching_texture`.**
    - The left half is horizontal stripes and the right half is noise; a spot on the stripes near the centre line.
    - The chosen source centre lies in the stripes half.
  - **`test_spot_edge_is_safe`** (Review Focus 1). A spot centred 5 px from the corner with r=30, then a spot with the source off-frame. Checks:
    - no exception;
    - all output is finite;
    - pixels outside the disk are unchanged.
  - **`test_spot_size_extremes`** (Review Focus 3).
    - r=2 px: the disk changes (Telea) and the output is finite.
    - r = 0.15 × 1600 on a 1600×1067 image: `apply_spots` runs in < 150 ms (Release; time it with `steady_clock`).
- [ ] **Step 2: Run.** Expected: RED.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run dfee_tests.** Expected: PASS.
- [ ] **Step 5: Commit.** `feat(engine): source-patch healing (Poisson), clone, auto source and spot applier`.

### Task 4: Session Integration, Healed-Source Cache, Visualize Spots and the Source API

**Files:**
- Modify: `cpp_engine/src/session.cpp`, `cpp_engine/include/dfee/session.hpp`, `cpp_engine/include/dfee/bridge_types.hpp`
- Modify: the Python/pybind bridge, if requests are marshalled there. Run `grep -rn "film_character_edit" cpp_engine/` to find every marshaller, and give `spots` the same treatment.
- Test: `cpp_engine/tests/test_session.cpp`

**Interfaces:**
- Consumes: `apply_spots`, `find_spot_source`, `spot_to_pixels`, and the request fields from Task 1.
- Produces:
  ```cpp
  struct NativeSpotSourceRequest { std::string filename; Spot spot; };
  struct NativeSpotSourceResponse { bool ok = false; float source_dx = 0, source_dy = 0; NativeError error; };
  NativeSpotSourceResponse EngineSession::suggest_spot_source(const NativeSpotSourceRequest&);
  ```
  - This runs on the draft or preview source of the file and returns a normalised offset.
  - **Resolved modes.** `NativePreviewRenderResponse` gains `std::vector<std::string> spot_modes`: the mode each spot actually used (`repair`, `heal`, `clone` or `skipped`), in list order. `apply_spots` returns the same in `SpotApplyReport::modes`.
  - **Visualize Spots.** When `request.visualize_spots` is set, `render_preview` returns a grey visualisation instead of the film render. It is computed from the healed source:
    1. Compute luma L, then `hp = (L − G(L, σ = 0.01·long_edge)) / (G(|L − G|, σ) + 1e-4)`.
    2. Display `0.5 + 0.5·tanh(hp · (0.5 + 4·threshold))` as neutral grey.
    3. Apply geometry.

**The healed-source cache, `healed_source_cache_`:**
- Key: filename, source width, source height, and a canonical serialisation of `spots`, with all fields at fixed 6-digit precision.
- Value: the healed `Image`.
- It is used only when `spots` is non-empty. An empty list uses the source pointer as today.
- Export heals the full-resolution or reduced pre-film source directly and doesn't use the cache.

**Analysis stays unhealed.** Scene analysis, zone masks and spatial masks keep using the cached, unhealed analysis. The spec calls for analysis to see the healed image, but these masks are low-resolution and smooth, dust covers under 0.1% of the frame, and re-analysing per spot edit would break interactivity. Ledger this as a deviation ruling.

- [ ] **Step 1: Write the failing tests** in `test_session.cpp`, on the existing fixture RAW used by the other session tests:
  - **`test_spot_heals_locally`.** Render a preview with no spots. Then render with one `clone` spot (r=0.02, source 0.06 to the right) on a textured area. Checks:
    - the pixels outside a 1.3r disk differ by ≤ 1 (8-bit);
    - inside the disk, the mean difference is > 3.
  - **`test_spots_apply_in_order`** (Review Focus 2).
    - Spot A at P, `clone` from Q. Spot B at Q, `clone` from R.
    - The list order [B, A] must make A copy the healed Q, which equals R's content.
    - Check this by comparing A's core against R's core within 2 (8-bit).
  - **`test_spot_geometry_invariance`** (quality bar 3).
    - Render a spot with identity geometry and with crop (0.1, 0.1, 0.8, 0.8) + `straighten_deg` 5.
    - Render the identity case with `apply_geometry` off. Apply `apply_geometry` with the same params to that render.
    - Its mean absolute difference from the geometry render must be < 1 (8-bit). That proves the heal is fixed to the source and moves with geometry.
  - **`test_spot_preview_export_parity`.** One `auto`, one `heal` and one `repair` spot. Export the JPEG and downscale it to the preview size. Mean < 1 and max ≤ 8, the same budget as `test_reversal_slide_session`.
  - **`test_visualize_spots`.** The output is neutral (|R−G| ≤ 1 everywhere) and its mean is within [118, 138].
  - **`test_suggest_spot_source`.** It returns `ok`, and the offset keeps the source disk inside the frame.
- [ ] **Step 2: Run.** Expected: RED, because `spots` is ignored or the API is missing.
- [ ] **Step 3: Implement.**
  - Call `apply_spots` at the four pre-film points. Use `clip_level` = 0.98 × the source's maximum channel value for rendered input, and 0.98 × the decoded white level for RAW (use the session's existing clip metadata).
  - Add the cache and include `spots` in the research checkpoint keys. Find every place `request == ...` compares requests; the comparison must see `spots`.
  - Add Visualize Spots and `suggest_spot_source`.
- [ ] **Step 4: Run the session tests.** Expected: the 6 new tests pass. The known pre-existing failures (halation check and later) are unchanged. Record that in the ledger.
- [ ] **Step 5: Commit.** `feat(engine): apply spots before the film stages; healed-source cache; visualize spots; source suggestion`.

### Task 5: Desktop Model (Controller and Persistence)

**Files:**
- Modify: `desktop/src/EngineController.h`, `desktop/src/EngineController.cpp`
- Test: `desktop/tests/` (the controller test target that covers copy/paste look; find it with `grep -rn "pasteLook" desktop/tests`)

**Interfaces:**
- Consumes: `EngineSession::suggest_spot_source`, `dfee::map_source_to_output` / `map_output_to_source` / `geometry_output_size`.
- Produces (QML-facing):
  ```cpp
  Q_PROPERTY(QVariantList spots READ spots NOTIFY filmControlsChanged)
  Q_PROPERTY(QStringList spotModes READ spotModes NOTIFY spotModesChanged)   // from the last preview response
  Q_PROPERTY(bool visualizeSpots READ visualizeSpots WRITE setVisualizeSpots NOTIFY visualizeSpotsChanged)
  Q_PROPERTY(double visualizeSpotsThreshold READ ... WRITE ... NOTIFY visualizeSpotsChanged)
  Q_INVOKABLE QString addSpot(double x, double y, double radius);       // normalized source coords; returns id; suggests source
  Q_INVOKABLE void updateSpot(const QString& id, const QVariantMap& fields); // x,y,radius,mode,source_dx,source_dy,feather,opacity
  Q_INVOKABLE void removeSpot(const QString& id);
  Q_INVOKABLE void clearSpots();
  Q_INVOKABLE int syncSpotsTo(const QStringList& photoPaths);           // returns photos updated; replaces their spots
  Q_INVOKABLE QPointF sourceToView(double x, double y) const;            // normalized source -> normalized output (after geometry)
  Q_INVOKABLE QPointF viewToSource(double x, double y) const;
  Q_INVOKABLE double sourceLongEdgeToViewWidth(double r) const;          // radius fraction -> fraction of output width
  ```
  - **Storage.** `filmControls_["spots"]` is a `QVariantList` of `QVariantMap` with keys `id, origin, x, y, radius, mode, source_dx, source_dy, feather, opacity`. Mode is a string.
  - **History.** Each mutation calls `recordHistory("Spot", "spots")` once. During a drag, QML calls `updateSpot` with `"commit": false`, which renders without recording. On release it calls `updateSpot(..., {"commit": true})`, which records one step. `addSpot`, `removeSpot`, `clearSpots` and `syncSpotsTo` always record.
  - **Excluded from looks.** Add `"spots"` to the keys that Copy look, presets and group Reset exclude. Extend `isGeometryKey`, renamed `isPerPhotoKey` with every call site updated.
  - **Render request.** `buildPreviewRequestFrom` serialises `spots` into `request.spots` and copies `visualizeSpots` and its threshold. Visualize is view state: it is never persisted or exported.

- [ ] **Step 1: Write the failing desktop tests.**
  - **`spots_round_trip`.** `addSpot` then `updateSpot` then reload from the catalogue keeps every field.
  - **`spots_are_per_photo`** (Review Focus 5).
    - Photo A has a spot and photo B has none.
    - `copyLook` on A then `pasteLook` on B leaves B with no spots.
    - Applying a preset leaves the spots unchanged.
    - Resetting the Develop group leaves the spots unchanged.
  - **`sync_spots_replaces`.** `syncSpotsTo([B, C])` returns 2, and B and C get A's spots with fresh ids.
  - **`spots_request_serialises`.** `buildPreviewRequest().spots` matches the stored list. `visualize_spots` follows the property.
  - **`view_mapping_round_trips`.** With crop and straighten set, `viewToSource(sourceToView(p)) ≈ p` within 1e-4.
- [ ] **Step 2: Build and run desktop ctest**, with the Qt and vcpkg directories on PATH. Expected: FAIL.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run desktop ctest.** Expected: all pass (previously 9/9, plus the new cases).
- [ ] **Step 5: Commit.** `feat(desktop): per-photo spots model, sync, view mapping and visualize state`.

### Task 6: Spot Tool UI

**Files:**
- Create: `desktop/qml/v2/canvas/FlSpotToolbar.qml`, `desktop/qml/v2/canvas/FlSpotOverlay.qml`
- Modify: `desktop/qml/v2/canvas/FlCanvas.qml`, `desktop/qml/v2/shell/FlToolbar.qml` (tool button), `desktop/qml/v2/tray/FlRollStrip.qml` (context menu), `desktop/qml/v2/dialogs/FlShortcutsSheet.qml`, the QML resource list
- Create: `desktop/tests/ui/v2_spot_tool.script`

**Behaviour (from the spec):**
- **Spot mode.** Activated by the toolbar button or the `Q` key; it is mutually exclusive with Crop mode.
- **Placing spots.** Click places a spot at the current brush size. Click-and-drag sets the radius while placing.
- **Brush size.** `[` and `]` scale the brush by ×0.85 and ×1.18. The current size shows in source pixels.
- **Overlay.**
  - Each spot is a white circle (1.5 px, dark outer stroke). The selected spot is accent-coloured.
  - Its source is a dashed circle with a connecting line.
  - Drag a circle to move the spot; drag the source to move the source.
  - Delete or Backspace removes the selected spot.
  - A mode badge shows `R`, `H` or `C`. Under Auto it shows the mode Auto resolved to, taken from the preview response's `spot_modes` (Task 4), as `engine.spotModes`.
- **Toolbar strip** (styled like `FlCropToolbar`):
  - Size (px);
  - Mode segmented control (Auto / Repair / Heal / Clone), applying to the selected spot or to new spots;
  - Feather;
  - Opacity;
  - a Visualize switch with a Threshold slider;
  - Clear spots;
  - Done.
- **Copy rules.**
  - Tooltips are one or two short sentences.
  - The tool icon is Phosphor's `bandaids`.
  - The filmstrip context menu gets "Sync spots to selected", enabled when the current photo has spots and others are selected.
- **Geometry.** The overlay maps through `sourceToView` and `viewToSource`. Spots stay put when the crop changes.

- [ ] **Step 1: Write the failing UI script `v2_spot_tool.script`**, offscreen, using the existing script verbs. It must:
  - open a fixture photo;
  - press `Q` and expect `canvas.spotMode=true`;
  - click at the image centre and expect `engine.spots.length=1`;
  - press `]` and expect the brush to have grown;
  - set the mode to Heal and expect the stored spot's mode to be `heal`;
  - toggle Visualize and expect `engine.visualizeSpots=true`;
  - press Delete and expect `engine.spots.length=0`;
  - press `Q` again to leave Spot mode;
  - take a screenshot `spot_tool.png` with two spots.
- [ ] **Step 2: Run it** through `desktop/tests/run_ui.ps1`. Expected: FAIL.
- [ ] **Step 3: Implement the QML.**
- [ ] **Step 4: Rebuild Release** (`cmake --build desktop/out/build --config Release --target DFEE`). Run the script, then the existing `v2_sheets`, `gallery` and `v2_looks` scripts. Expected: all pass.
- [ ] **Step 5: Critique the screenshot** against DESIGN.md before committing:
  - the circles are legible on light and dark areas;
  - the strip aligns with the crop strip;
  - there are no clipped labels.
- [ ] **Step 6: Commit.** `feat(desktop): spot removal tool, overlay, visualize spots and sync`.

### Task 7: Real-Photo Review and Docs

**Files:**
- Create: `docs/film-look-development/spot-removal-review-01.md`
- Modify: `desktop/DESIGN.md` (the Spot tool entry), `docs/film-look-development/controls-guide.md` (Spot removal section)

- [ ] **Step 1: Make the review sheet.**
  - Use two review RAWs, `skyline_b` (sky) and `portrait_market` (texture and skin).
  - Add synthetic dust: 6 attenuation discs at α 0.55–0.9 and r 0.004–0.012, and one opaque blemish.
  - Render the photos in three states: with dust, with Auto spots, and the clean original.
  - Render under `velvia_100` and `portra_400`, as ~1024 px preview JPEGs named `<stock>_<subject>_{dust,healed,clean}.jpg`, plus 4× crops of two spots.
  - Report the per-spot RMS against the clean original and the grain-variance ratio. Expected: the RMS is within 2.5× noise on Repair, and grain is within ±10%.
- [ ] **Step 2: Write the review doc and the docs updates.** Include the "Controls guide" entry: what the tool does, its modes, Visualize, and Sync.
- [ ] **Step 3: Run the engine and desktop test suites.** Expected: all green, apart from the known pre-existing failures.
- [ ] **Step 4: Commit.** `docs: spot removal review and controls guide`.
