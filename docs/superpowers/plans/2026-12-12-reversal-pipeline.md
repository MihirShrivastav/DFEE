# Reversal Film Pipeline And Kodachrome 64 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Render slide stocks through a positive-transparency density stage (data-sheet layer curves, clear film to D-max, no print-back, Auto scan keeps colour) and give Kodachrome 64 a profile fitted to public reference scans.

**Architecture:** A new `reversal_density` module reuses the Kodak 2383 print-density machinery (monotone layer tables, cross-talk, projection), with the exposure axis mirrored because slide density falls with exposure. The solver turns it on for `color_reversal` stocks that carry `reversal_density.*` tables, wherever the negative stage runs today. A stock without tables keeps today's path, so each stock moves when its data lands. Python tools digitise the data sheets and measure a reference-scan corpus.

**Tech Stack:** C++20 engine (MSVC, OpenMP), Qt 6.8 QML desktop, Python research tools (research venv), PDF rendering as in `tools/print_2383_data.py`.

**Spec:** `docs/superpowers/specs/2026-12-12-reversal-pipeline-design.md`

## Global Constraints

- Negative and monochrome output stays bit-identical: `test_export_fingerprints` (defaults `0x4325bea39179ba7c`, edits `0xfd17728a8f52cd3e`) and the six-RAW open fingerprints must not move.
- Goldens are never rebaselined automatically; Velvia 50 golden changes go to the user for approval.
- Research output goes through `tools/research_storage.py run --output test-outputs/<child>`, within the 1 GiB budget; keep metrics, the provenance register and a few crops, then delete bulk images.
- References are used only to study and measure; no reference image is committed or shipped. Each one's licence/terms is recorded.
- Every number is labelled (manufacturer data, measured here, derived, authored); no accuracy claims.
- Shadows keep D-max black: no floor or fog lift anywhere in the stage.
- The reversal stage costs no more than the negative stage at 1024 px preview.
- Desktop changes: rebuild Release; offscreen UI scripts only; tooltips short and plain.
- Review renders use ~1024 px preview JPEGs named `<stock>_<subject>.jpg`, on the representative 19-RAW set.
- Commits: no Co-Authored-By lines; never commit `docs/film-look-development/stock-character-axes-v1.md`, `0005_A.aDil_The-Kodachrome-Project.jpg`, `highway.jpg` or `test-outputs/`.

## Review Focus

1. Extreme exposure (Film exposure ±3 on a slide): highlights reach clear film smoothly and shadows reach D-max without banding or NaN. Covered in Task 2 (`test_reversal_extremes`).
2. A TIFF (rendered input) on a slide stock: the stage blends by `tone_response_strength` and does not double-apply tone. Covered in Task 2 (`test_reversal_rendered_input_blend`).
3. Switching from a slide to a negative stock and back in one session: the negative path's print-back and Auto scan balance return. Covered in Task 5 (UI script).
4. A reversal stock without `reversal_density` tables (Astia before its data lands): it renders exactly as today. Covered in Task 2 (`test_reversal_without_tables_unchanged`).
5. Export and preview parity on a slide: the export uses the same stage at full size. Covered in Task 2 (the export path goes through the same plan; `test_reversal_export_matches_preview_tone`).

---

### Task 1: Reversal density tables and per-pixel chain

**Files:**
- Modify: `cpp_engine/include/dfee/print_density.hpp`, `cpp_engine/src/print_density.cpp` (expose the table builder)
- Create: `cpp_engine/include/dfee/reversal_density.hpp`, `cpp_engine/src/reversal_density.cpp`
- Modify: `cpp_engine/CMakeLists.txt` (add the source)
- Test: `cpp_engine/tests/test_core.cpp`

**Interfaces:**
- Produces:
  - `PrintDensityTables build_density_tables(std::vector<float> log_h, std::array<std::vector<float>,3> density, std::array<float,3> aim, std::array<float,9> crosstalk)` (print_density.hpp). `load_print_density_tables` becomes a thin wrapper over it; 2383 output stays bit-identical.
  - `struct ReversalDensityTables { PrintDensityTables mirrored; std::array<float,3> aim_u; };` where `u = -log10 H`, so density rises with `u`.
  - `std::optional<ReversalDensityTables> load_reversal_density_tables(const FilmStockProfile&)`: nullopt when `reversal_density.log_h` is absent; throws on malformed tables.
  - `struct ReversalSettings { float contrast = 0; float highlight_rolloff = 0; float push_stops = 0; };` (contrast and rolloff in -1..1, the Film tab controls).
  - `std::array<float,3> reversal_pixel(const ReversalDensityTables&, const ReversalSettings&, float r, float g, float b)`: scene-linear working RGB (mid-grey 0.18) to display-linear RGB.
- YAML (per stock): `reversal_density.log_h` (increasing log10 H), `reversal_density.red|green|blue` (Status A, falling), `reversal_density.aim` (Status A of an 18 % grey at normal exposure), `reversal_density.crosstalk` (9 values, rows R G B, columns C M Y).

- [ ] **Step 1: Write the failing tests** `test_reversal_density_tables()` in test_core.cpp, on a synthetic table built in-test (log_h −3..1 step 0.25; densities following `D = 0.15 + 3.35 / (1 + exp(4 * (log_h + 1)))`, the same for all three; identity crosstalk; aim = density at log_h −1):
  - `reversal_pixel(t, {}, 0.18, 0.18, 0.18)` is within 0.01 of 0.18 on each channel;
  - the output is strictly increasing in a neutral input over 0.001..10 (64 samples, log-spaced);
  - `reversal_pixel` at 1e-6 is below 0.01 (D-max black), and at 100 is within 0.03 of the clear-base white (`reversal_pixel` at 1e4);
  - contrast +1 makes 0.36 brighter and 0.09 darker than contrast 0; highlight rolloff +1 makes 1.44 darker than rolloff 0 and leaves 0.18 unchanged within 1e-4;
  - `load_print_density_tables(kodak_2383)` still gives the same `base_log_h` (to 1e-6) as before the refactor.
- [ ] **Step 2: Run, expect failure** — `cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_tests` fails to compile (missing `reversal_density.hpp`).
- [ ] **Step 3: Implement.**
  - Mirror on load: `u = -log_h`, reverse every array so `u` increases, then call `build_density_tables`.
  - `reversal_pixel`: per channel, `x = log10(max(rgb, 1e-7) / 0.18)`.
    - Rolloff for `x > 0` only: `x /= 1 + 0.3 * rolloff`.
    - Slope `g = (1 + 0.15 * contrast) * (1 + 0.12 * push_stops)`.
    - Layer coordinate: `u = aim_u[c] - g * x`.
    - Analytical density per layer; Status A = crosstalk × analytical.
    - Finally `project_print(mirrored, status_a)`.
- [ ] **Step 4: Run** `cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_tests.exe` → `test_reversal_density_tables passed`, the export fingerprints unchanged, `dfee_tests passed`.
- [ ] **Step 5: Commit** `feat(engine): reversal density tables (mirrored print-density core)`.

### Task 2: Reversal stage in the film pipeline; Auto scan keeps slide colour

**Files:**
- Modify: `cpp_engine/include/dfee/solver.hpp` (`FilmResponsePlan`), `cpp_engine/src/solver.cpp:~824` (beside the negative stage)
- Modify: `cpp_engine/src/renderer.cpp` (`apply_film_tone_response`, early branch)
- Modify: `cpp_engine/include/dfee/develop_scan.hpp`, `cpp_engine/src/develop_scan.cpp` (`DevelopScanParams::keep_color`)
- Test: `cpp_engine/tests/test_core.cpp`, fixture `cpp_engine/tests/fixtures/stocks/reversal_fixture.yaml` (the synthetic table from Task 1, `stock_type: color_reversal`)

**Interfaces:**
- Consumes: Task 1 `load_reversal_density_tables`, `reversal_pixel`, `ReversalSettings`.
- Produces:
  - `FilmResponsePlan::use_reversal_stage` (bool) and `std::shared_ptr<const ReversalDensityTables> reversal_tables`, plus `ReversalSettings reversal_settings`.
  - `DevelopScanParams::keep_color` (bool): Auto scan's balance is {0, 0}.
- Rules:
  - `use_reversal_stage = negative-stage pipeline && stock_type == ColorReversal && tables present`. When true, `use_negative_stage = false` and `recentre_ref_ev = 0`.
  - Contrast, rolloff and push come from `film_contrast`, `highlight_rolloff` and Push/Pull.
  - The renderer branch maps every pixel with `reversal_pixel`. It then blends with the input in perceptual tone (pow 1/2.2) by `tone_response_strength`, and applies the existing black-preserving `shadow_lift_norm` toe used by the characteristic-curve path.
  - `keep_color` is set by the solver for every `ColorReversal` stock.

- [ ] **Step 1: Write the failing tests:**
  - `test_reversal_stage_exposure_is_real`: the fixture stock, preview of a synthetic grey ramp TIFF; Film exposure +1 with Auto scan on makes mid-grey brighter by more than 0.05 linear (Portra 400 under the same request stays within 0.02, i.e. printed back).
  - `test_reversal_auto_scan_keeps_color`: a uniform warm-cast frame (R 0.30, G 0.18, B 0.10). With Auto scan, the reported `scan_auto_balance` warmth and tint are 0 for the fixture and non-zero for Portra 400.
  - `test_reversal_extremes`: Film exposure −3 and +3 give finite output, monotone along the ramp, and a min ≥ 0.
  - `test_reversal_rendered_input_blend`: a rendered-input TIFF at `rendered_input` 80 gives output between the input and the full-strength stage at mid-grey.
  - `test_reversal_without_tables_unchanged`: a copy of the fixture without `reversal_density` renders byte-identical to the pre-change path (hash pinned before Step 3).
  - `test_reversal_export_matches_preview_tone`: export and preview means at mid-grey agree within 0.01.
- [ ] **Step 2: Run, expect failures** (the stage is absent: exposure is printed back; the balance is non-zero).
- [ ] **Step 3: Implement** the plan fields, the solver rule, the renderer branch (parallel rows, per-render 3-channel LUT over `x` in −6..3 at 4096 samples), and `keep_color` in `estimate_scan_baseline` / `grey_balance`.
- [ ] **Step 4: Run** the full `dfee_tests` and `ctest -C Release` in `cpp_engine/out/build/windows-msvc-vcpkg`.
  - Expected: the new tests pass and the fingerprints are unchanged.
  - Only the four known failures remain (scene_input, scene_linear, session halation check, spatial_session).
- [ ] **Step 5: Commit** `feat(engine): reversal stage for slide stocks; Auto scan keeps slide colour`.

### Task 3: Kodachrome 64 data-sheet curves

**Files:**
- Create: `tools/reversal_datasheet_data.py` (generalised from `tools/print_2383_data.py`: page, frame axes, curve colours/order and D range as arguments, writing a YAML block and an overlay PNG)
- Modify: `profiles/stocks/kodachrome_64.yaml` (`reversal_density.*`)
- Create: `docs/film-look-development/kodachrome64-reversal-data.md` (sources, page/figure, method, trust per number)
- Test: `cpp_engine/tests/test_core.cpp` (`test_reversal_stock_tables_load`: every reversal stock with tables loads; D-max ≥ 3.0, D-min ≤ 0.3, monotone)

- [ ] **Step 1:** Fetch Kodak E-55 (and E-88 for cross-check) through `tools/research_storage.py run --output test-outputs/reversal-data-k64 -- ...`. Record the URL, page and figure.
- [ ] **Step 2:** Write the failing `test_reversal_stock_tables_load` (K64 has no tables yet, so it fails). Run it and see it fail.
- [ ] **Step 3:** Digitise the characteristic curves (Status A R, G, B) and estimate cross-talk from the spectral dye density figure.
  - Write the YAML block.
  - Keep the overlay PNG in `docs/film-look-development/` (one small image).
  - Write the data note.
- [ ] **Step 4:** The test passes. Render K64 on 3 photos of the review set (preview JPEGs) and check D-max blacks, clear highlights, and no milky shadows.
- [ ] **Step 5: Commit** `feat(profiles): Kodachrome 64 reversal density from Kodak E-55`.

### Task 4: The other five slide stocks' curves

**Files:**
- Modify: `profiles/stocks/{ektachrome_100,provia_100f,velvia_50,velvia_100,astia_100}.yaml`
- Create: `docs/film-look-development/<stock>-reversal-data.md` (one per stock)

- [ ] **Step 1:** Fetch each manufacturer data sheet (Kodak E100; Fujifilm Provia 100F, Velvia 50, Velvia 100, Astia 100), verify the URLs and record page and figure.
- [ ] **Step 2:** Digitise each with `tools/reversal_datasheet_data.py`. Overlay PNGs and data notes as in Task 3.
- [ ] **Step 3:** `test_reversal_stock_tables_load` covers all six. Run it.
- [ ] **Step 4:** Toned-down first colour pass: where the density model already adds saturation, reduce each stock's `hue_saturation_response.saturation_boost` toward 1.0 so its look stays near today's character. One review sheet per stock (3 photos).
- [ ] **Step 5:** Run the engine suite. Velvia 50 golden diffs are written to `test-outputs/reversal-goldens/` for the user; nothing is rebaselined.
- [ ] **Step 6: Commit** `feat(profiles): data-sheet reversal curves for Ektachrome, Provia, Velvia, Astia`.

### Task 5: Desktop — slide exposure caption and Auto scan wording

**Files:**
- Modify: `desktop/qml/v2/inspector/FlDevelopTab.qml` (the `scanPrintBack` caption, the Auto scan tip), possibly `FlFilmTab.qml` (the exposure caption location)
- Create: `desktop/tests/ui/v2_reversal_controls.script`

**Interfaces:**
- Consumes: `engine.currentStockIsNegative`, `engine.currentStockMonochrome`, `engine.filmControls.film_exposure_ev`.
- Slide caption (`objectName: "slideExposureNote"`), shown when the stock is reversal and `|film_exposure_ev| ≥ 0.05`:
  - "Slide ⅓ stop dense" (negative EV) or "Slide 1 stop thin" (positive EV);
  - thirds as fraction glyphs, otherwise one decimal.
  - The negative "Prints back" caption is hidden on slides.
- Auto scan tip on slides: "Sets the black and white points from the slide. The slide's colour is kept."

- [ ] **Step 1:** Write the UI script:
  - `stock:kodachrome_64`, then Film exposure −⅓, +1 and +1.5; expect the captions "Slide ⅓ stop dense", "Slide 1 stop thin" and "Slide 1.5 stops thin";
  - expect `scanPrintBack.visible=false` and the Auto scan tip text;
  - `stock:portra_400` with exposure +1 and Auto scan: `scanPrintBack.visible=true` and `slideExposureNote.visible=false`;
  - back to `kodachrome_64`: the slide caption returns;
  - end with `quit`.
- [ ] **Step 2:** Run it with `powershell -NoProfile -File desktop/tests/run_ui.ps1 -Script desktop/tests/ui/v2_reversal_controls.script` and expect it to fail.
- [ ] **Step 3:** Implement the caption and tip.
- [ ] **Step 4:** The script passes. Rebuild Release; run `v2_develop_tab`, `v2_develop_looks` and desktop `ctest` (Qt bin on PATH).
- [ ] **Step 5: Commit** `feat(desktop): slide exposure caption; Auto scan wording for slides`.

### Task 6: Kodachrome reference corpus and metrics

**Files:**
- Create: `tools/reversal_reference_metrics.py` (fetch from the register, measure, write metrics JSON, delete images except chosen crops)
- Create: `docs/film-look-development/kodachrome64-reference-register.json` (provenance per item)
- Create: `docs/film-look-development/kodachrome64-reference-metrics.json`

**Interfaces:**
- Produces: `measure(image) -> dict`. The same function is used for renders in Task 7.
  - Per guide family: OKLCH chroma and L percentiles (10/50/90), with families defined by OKLab hue sectors plus skin and earth by L/C bands, documented in the script.
  - The neutral-axis cast (a, b medians where C < 0.02) in shadows (L < 0.35), midtones and highlights (L > 0.75).
  - Shadow depth: the L of the darkest 5 % at p50.
  - Highlight roll-off: median C in L bins 0.75–0.95.
- Aggregate: median and IQR across the corpus, per era label.

- [ ] **Step 1:** Build the register.
  - Web-search Flickr Kodachrome 64 groups, Lomography, the Library of Congress FSA/OWI colour collection and the Cushman collection.
  - Target 60–100 items, K64 era weighted, with subject spread as in the spec.
  - Record the URL, owner, licence/terms, claimed film/era, scanner and subject tags.
  - Flag faded or edited scans.
- [ ] **Step 2:** Write a unit check in the script (`--self-test`): a synthetic image with known patches returns the expected family assignments and percentiles. Run it; it fails before `measure` exists.
- [ ] **Step 3:** Implement `measure`, then run the corpus through `research_storage.py run --output test-outputs/k64-corpus --limit-mib 512 -- python tools/reversal_reference_metrics.py ...`.
- [ ] **Step 4:** Commit the register and metrics JSON. Keep ≤ 12 small crops in the research folder (not committed); delete the bulk images; run `research_storage.py status`.
- [ ] **Step 5: Commit** `research: Kodachrome reference register and metrics`.

### Task 7: Fit Kodachrome 64 colour character and review

**Files:**
- Modify: `profiles/stocks/kodachrome_64.yaml` (`color_response`, `hue_saturation_response`, `density` / `compression` / `color_character`, the authored character)
- Modify: `docs/scene-to-film/kodachrome64-color-character-guide.md` (Implementation State)
- Create: `docs/film-look-development/kodachrome64-reversal-review-01.md`

- [ ] **Step 1:** Render K64 on the 19-RAW set (preview JPEGs, readable names) and measure with `measure`. Write a delta table against the corpus medians, per family.
- [ ] **Step 2:** Rounds of authored adjustments (at most 4) to the existing colour parameters. Each round targets the largest family deltas and checks the guide's failure criteria (red folds stay dark, greens restrained, blues not all aqua, skin quiet, no milky shadows). This is hand-authored, not a solver.
- [ ] **Step 3:** Engine suite unchanged except K64-specific outputs; fingerprints unchanged.
- [ ] **Step 4:** Review sheets (`kodachrome_64_<subject>.jpg`), plus the review doc with deltas before and after and what is still off.
- [ ] **Step 5: Commit** `feat(profiles): Kodachrome 64 colour character fitted to reference metrics`, then present the sheets and the Velvia golden diffs to the user.
