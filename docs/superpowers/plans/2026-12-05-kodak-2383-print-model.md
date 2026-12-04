# Kodak 2383 Print Model Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace Kodak 2383's positive-domain look with a density-domain print model. The chain:
1. the film output is turned back into negative density;
2. printer lights act in printer points;
3. 2383's per-layer curves from Kodak data;
4. dye cross-talk;
5. projection.

The plan also covers Auto timing, warm default timing, a Print tab that is disabled for
non-negatives, and Editorial Matte moved to a Texture paper finish.

**Architecture:**
- **New engine unit:** `print_density.{hpp,cpp}`, with pure functions plus one image stage.
- **Dispatch:** `apply_print_finish` routes to it when the print stock's `print_pipeline` is
  `print_density_v1`. Other stocks keep `print_v2` unchanged.
- **Gate:** the solver builds a print plan only for colour-negative camera stocks.
- **Desktop controls:** new keys for the density model (`print_density`, `print_light_c/m/y`,
  `print_auto_timing`), stored in printer points. The `print_v2` keys are unchanged.
- **Paper finish:** reuses the `print_v2` renderer with the old Editorial Matte values, loaded from
  `profiles/paper_finishes/matte.yaml`.

**Tech Stack:**
- C++20 engine (`dfee_core`, `dfee_tests`).
- Qt 6.8 / QML desktop.
- Python research venv, for digitising and the offline comparison.

**Spec:** `docs/superpowers/specs/2026-12-05-kodak-2383-print-model-design.md`

## Global Constraints

- Pipeline order is unchanged: film stage → `apply_develop_scan` → print → paper finish →
  post-film colour.
- No spektrafilm code, profiles, tables or LUTs in the product. It is an offline comparison only,
  in an isolated research venv.
- One printer point = 0.025 log₁₀ exposure; 12 points = 1 stop.
- The 2383 LAD aim is Status A 1.09 R / 1.06 G / 1.03 B (visual density 1.0).
- Slider ranges: `print_density` ±24 points; `print_light_c/m/y` ±12 points.
- `print_strength` 0 is exact identity. Stocks on `print_v2` render byte-identical to before.
- Blacks stay true: no floor or fog lift, anywhere. Paper black and Matte act through the toe.
- Engine tests use `check(cond, what)` (test_core.cpp:49), never `assert`.
- Commits:
  - go on `film-stage-completion`;
  - carry **no** Co-Authored-By line;
  - no new branches, pushes or merges.
- Research output:
  - goes through `tools/research_storage.py run --output test-outputs/<new child> -- …`;
  - run `status` before and after;
  - 1 GiB budget.
- Never rebaseline goldens.
- Ask the user before any RAW render or export run, and before UI-script runs.
- Always rebuild Release:
  - engine: `cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release`;
  - desktop: from `desktop/`, `cmake --build out/build --target DFEE --config Release`.
- No PowerShell rewrites of source files. Use Edit, or a Python script file.
- Tooltips are one or two short, plain sentences.
- Core ctest has 4 known pre-existing failures: scene_input, scene_linear, session and
  spatial_session. Anything else failing is new.

## Review Focus

1. **The camera stock is set to "none" while a print stock is saved.** Expected: no print stage
   and no crash. The Print tab is disabled. *(Task 4 test `test_print_gate_non_negative`.)*
2. **Developed TIFF input** (`tone_response_strength` below 1). Expected: the inversion uses the
   same blend, and mid-grey still lands near the LAD. *(Task 2 test
   `test_print_inversion_partial_tone`.)*
3. **Extreme pixels:** pure black, zero channels, very bright values, and NaN-free output.
   Expected: finite output; black stays the darkest value; no channel divides by zero.
   *(Task 3 test `test_print_density_extremes`.)*
4. **A saved edit with `print_stock: editorial_matte`.** Expected: it opens as print None plus
   Paper finish Matte, and renders like before. *(Task 7 desktop test
   `migratesEditorialMatte`.)*
5. **Switching print stocks back and forth.** Expected: the 2383 timing sliders take the stock's
   defaults, and choosing a `print_v2` stock leaves `print_c/m/y` untouched. *(Task 6 desktop test
   `printStockAppliesDefaultTiming`.)*

---

### Task 1: 2383 data from Kodak H-1-2383t

**Files:**
- Create: `tools/print_2383_data.py`. It digitises the curves from the rendered datasheet pages,
  computes the cross-talk, and prints the YAML block.
- Modify: `profiles/print_stocks/kodak_2383.yaml`. Add the `density:` block and `default_timing:`;
  leave `print_pipeline: print_v2` for now.
- Create: `docs/film-look-development/kodak-2383-print-data.md`, recording the sources, the
  digitised points, the method and the uncertainty.
- Test: `cpp_engine/tests/test_core.cpp`, new test `test_print_2383_density_tables`.

**Interfaces:**
- **Produces these YAML keys**, flattened with dots as the loader already does:
  - `density.log_h`: N ≥ 20 increasing relative log₁₀ exposures (Kodak's abscissa);
  - `density.red`, `density.green`, `density.blue`: N Status A densities each, non-decreasing;
  - `density.lad`: `[1.09, 1.06, 1.03]`;
  - `density.crosstalk`: 9 values, row-major, Status A → analytical density;
  - `default_timing.density`, `default_timing.c`, `default_timing.m`, `default_timing.y`, in
    printer points. Start at 0; Task 8 tunes them.

- [ ] **Step 1: Get the data sheet and render its pages.**
  - Run `python tools/research_storage.py status`.
  - Download the H-1-2383t PDF into `test-outputs/print-2383-data-20261205/` through
    `research_storage.py run`.
  - Render the sensitometry and spectral-dye pages to PNG with PyMuPDF, using the research venv
    python (`cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe`).
- [ ] **Step 2: Write the failing test.** Load `profiles/print_stocks/kodak_2383.yaml` with
  `load_print_stock_profile`, then check:
  - all of `density.log_h/red/green/blue` exist and have equal length of 20 or more;
  - `log_h` is strictly increasing;
  - each density row is non-decreasing;
  - the D-max of every row is above 3.0, and the D-min of every row is below 0.15;
  - `density.lad == {1.09, 1.06, 1.03}`, within 1e-6;
  - `density.crosstalk` has 9 values, and its diagonal lies in [0.8, 1.2].
- [ ] **Step 3: Build and run; confirm the new test fails.**
  - Build: `cmake --build cpp_engine/out/build/windows-msvc-vcpkg --target dfee_tests --config Release`.
  - Run `Release/dfee_tests.exe` from the build dir.
  - Expected: it throws on "2383 density tables present".
- [ ] **Step 4: Digitise and compute the data.** Write `tools/print_2383_data.py`.
  - Read the curve points from the rendered graphs. Record the pixel-to-axis calibration in the
    doc.
  - Interpolate onto a shared `log_h` grid.
  - Compute the cross-talk: for each dye, divide its spectral density weighted by the Status A
    responses by its own channel's weighted density.
  - Emit the YAML block.
  - Paste the block into `kodak_2383.yaml`, and write the data doc.
- [ ] **Step 5: Run the tests again.** Expected: the new test passes, and nothing other than the
  known 4 fails.
- [ ] **Step 6: Commit.**
  `git add tools/print_2383_data.py profiles/print_stocks/kodak_2383.yaml docs/film-look-development/kodak-2383-print-data.md cpp_engine/tests/test_core.cpp`
  `git commit -m "feat(profiles): Kodak 2383 per-layer density tables from H-1-2383t"`

### Task 2: Density model core (pure functions)

**Files:**
- Create: `cpp_engine/include/dfee/print_density.hpp` and `cpp_engine/src/print_density.cpp`.
- Modify: `cpp_engine/CMakeLists.txt`, adding the source to `dfee_core`.
- Test: `cpp_engine/tests/test_core.cpp`.

**Interfaces (produces):**
```cpp
namespace dfee {
struct PrintDensityTables {            // from the YAML density.* keys
    std::vector<float> log_h;
    std::array<std::vector<float>, 3> density;   // Status A, R G B
    std::array<float, 3> lad{1.09F, 1.06F, 1.03F};
    std::array<float, 9> crosstalk{1,0,0, 0,1,0, 0,0,1};
};
PrintDensityTables load_print_density_tables(const PrintStockProfile&);  // throws std::runtime_error if invalid
float print_density_at(const PrintDensityTables&, int channel, float log_h); // monotone cubic (Fritsch–Carlson), clamped at the ends
float print_log_h_for_density(const PrintDensityTables&, int channel, float density); // inverse, bisection

struct NegativeInversion {             // the camera stock's tone, from the film plan
    CharacteristicCurve curve;
    float scene_midtone_anchor = 0.18F;
    float scene_exposure_shift = 0.0F;
    float tone_strength = 1.0F;        // FilmResponsePlan::tone_response_strength
    float gamma_negative = 0.60F;
};
// Film-output linear luminance -> scene log2 exposure (stops), inverting the same
// blend apply_film_tone_response used: out = in + k*(curve - in) in perceptual tone.
float invert_film_tone(const NegativeInversion&, float luma_linear);
// Per-channel negative density, D0 chosen so mid-grey sits at 0: returns gamma_neg*log10(E_c/E_mid).
std::array<float, 3> negative_density(const NegativeInversion&, float r, float g, float b);

struct PrintSettings {
    float density_points = 0, light_c = 0, light_m = 0, light_y = 0;   // printer points
    std::array<float, 3> auto_log_h{0, 0, 0};    // from Task 3 auto timing; 0 when off
    float contrast = 0;      // -100..100 -> print slope about LAD ×(1 ± 0.15)
    float paper_black = 0;   // -100..100, toe reshaping; never a floor
};
// One pixel: negative density -> print Status A density.
std::array<float, 3> print_status_a(const PrintDensityTables&, const PrintSettings&, std::array<float, 3> neg_density);
// Status A -> cross-talk -> transmittance relative to clear base -> display linear,
// with visual density 1.0 at LAD mapped to 0.18 and D-max approached by a smooth toe.
std::array<float, 3> project_print(const PrintDensityTables&, std::array<float, 3> status_a);
}
```

Light sign convention: **positive `light_c/m/y` adds that colour to the print.**
- +C means more red light reaches the print, so the cyan layer is denser.
- +density gives a darker print.

So `log_h_c = base_c − neg_density_c + 0.025·(density_points + light_c[for R], light_m[for G], light_y[for B]) + auto_log_h_c`.

`base_c` = `print_log_h_for_density(tables, c, lad[c])`. That is the exposure that prints a
mid-grey negative at LAD.

- [ ] **Step 1: Write the failing tests:**
  - `test_print_density_interpolation`: values equal the table at its knots; the curve is
    monotone between them; the inverse recovers `log_h` within 1e-3.
  - `test_print_inversion_roundtrip`: for k = 1.0, `invert_film_tone` of
    `curve_eval(curve, s)` mapped back to linear recovers s within 0.02 stops, for s in [−4, 4].
  - `test_print_inversion_partial_tone` (Review Focus 2): the same for k = 0.6, using the blend
    formula.
  - `test_print_mid_grey_hits_lad`: a mid-grey negative (density {0,0,0}) with zero settings
    gives `print_status_a` within 0.01 of LAD.
  - `test_print_points_scale`: +12 density points raises every channel's print log H by 0.30
    ±1e-4. +M points raise green more than red and blue.
  - `test_print_projection_grey`: `project_print(lad)` gives a luminance within 0.01 of 0.18,
    and output is monotone in density.
  - `test_print_density_extremes` (Review Focus 3): inputs of 0, 1e-8, a single non-zero
    channel and 64.0. Outputs are finite and ≥ 0, and black stays the darkest output.
- [ ] **Step 2: Build; confirm the build fails** with unknown `dfee/print_density.hpp`. Add the
  header stub and CMake entry, then rebuild and confirm the checks fail.
- [ ] **Step 3: Implement the header's functions in `print_density.cpp`.**
  - Scene stops: use the `scene_logE` convention from renderer.cpp (log2). Convert to log10 with
    ×0.30103.
  - Contrast scales `(log_h − base_c)` about the LAD exposure. Clamp it to ±0.15.
  - Paper black remaps density near D-max: `D' = Dmax·f(D/Dmax)`, with f a toe that keeps f(1)
    within 0.10 of 1 for a negative black and is softer for a positive one. Never add a constant.
  - Projection: treat the cross-talk-corrected density as analytical density. Then
    `T = 10^−(D − Dmin)`, scaled by `0.18 / 10^−(1.0 − Dmin_visual)`. Then a smooth toe as T
    approaches `10^−(Dmax − Dmin)`, mapping it to display 0. The builder documents the exact
    toe in the header comment.
- [ ] **Step 4: Run the tests.** Expected: all new tests pass; only the known 4 fail.
- [ ] **Step 5: Commit.** `feat(engine): density-domain print model core for 2383`.

### Task 3: Image stage, Auto timing, and renderer dispatch

**Files:**
- Modify: `print_density.{hpp,cpp}`, adding the stage and auto timing.
- Modify: `cpp_engine/include/dfee/solver.hpp`, adding `PrintFinishPlan` fields.
- Modify: `cpp_engine/src/renderer.cpp:2925`, dispatching in `apply_print_finish`.
- Test: `test_core.cpp`.

**Interfaces:**
- Consumes: Task 2.
- Produces:
```cpp
// print_density.hpp
std::array<float, 3> auto_timing_log_h(const PrintDensityTables&, const NegativeInversion&, const Image& film_output);
Image apply_print_density(const Image& film_output, const PrintDensityTables&, const NegativeInversion&,
                          const PrintSettings&, float strength);
// solver.hpp PrintFinishPlan additions
bool use_print_density = false;
std::optional<PrintDensityTables> density_tables;
NegativeInversion negative;          // filled from the camera stock's film plan
bool auto_timing = true;
float density_points = 0, light_c = 0, light_m = 0, light_y = 0;
```
- **Auto timing:**
  - Mean negative density per channel over the frame, on a ≤256-px-long-edge subsample.
  - Pixel weights: a centre-weighted Gaussian (σ = 0.35 of the short side), times
    `1 / (1 + 4·chroma)` with chroma the negative-density spread, to damp dominant colour areas.
  - The returned `auto_log_h` makes that weighted mean print at LAD.
- **Strength:** blend in perceptual tone (`pow(x, 1/2.2)`), `out = in + s·(print − in)`, per
  channel.

- [ ] **Step 1: Write the failing tests:**
  - `test_print_density_identity_at_zero_strength`: output bytes equal the input.
  - `test_print_v2_unchanged`: render a fixed 16×16 ramp through `apply_print_finish` with a
    `print_v2` plan before and after this task. Compare it to stored expected values, captured in
    the test from the current code before editing; all must match exactly.
  - `test_print_auto_timing_exposure_invariance`: the same synthetic scene, rendered through
    Vision3 250D's curve at 0 EV and at +1 EV, gives printed mid-grey luminances within 15% of
    each other with Auto on. With Auto off, the +1 EV frame is clearly brighter, by more than
    40%.
  - `test_print_density_dispatch`: a plan with `use_print_density` routes to the new stage. The
    output is not equal to the `print_v2` output for the same input.
- [ ] **Step 2: Run; confirm the tests fail.**
- [ ] **Step 3: Implement** the stage, auto timing, the plan fields and the dispatch
  (`use_print_density` is checked before `use_print_v2`).
- [ ] **Step 4: Run the tests.** Expected: they pass; only the known 4 fail.
- [ ] **Step 5: Commit.** `feat(engine): 2383 print stage with auto timing`.

### Task 4: Solver wiring, negative-only gate, pipeline switch

**Files:**
- Modify: `cpp_engine/src/solver.cpp` (~1027).
- Modify: the controls struct `cpp_engine/include/dfee/solver.hpp:76`.
- Modify: `cpp_engine/include/dfee/bridge_types.hpp:311`, both `NativePrintStockSummary` and the
  request.
- Modify: `cpp_engine/src/session.cpp`:
  - request → controls, at 1048 and 2909;
  - plan JSON, at 2008;
  - the summary, at 2406.
- Modify: `profiles/print_stocks/kodak_2383.yaml`. Set `print_pipeline: print_density_v1`, and
  remove the `print_v2`-only `tone.*` and `color.*` keys and the `grain` block.
- Test: `test_core.cpp`.

**Interfaces:**
- **Produces controls and request fields:** `bool print_auto_timing = true;`,
  `float print_density = 0, print_light_c = 0, print_light_m = 0, print_light_y = 0;`.
- **Produces summary fields:** `std::string pipeline;` and
  `std::array<float,4> default_timing{};` (density, c, m, y).
- **The solver builds `print_finish` only when all of these hold:**
  - `stock_profile.stock_type == StockType::ColorNegative`;
  - the camera stock isn't "none";
  - a print stock is set.
- **For `print_density_v1`, the solver fills:**
  - `density_tables` via `load_print_density_tables`;
  - `negative` from the film plan's characteristic curve, scene anchor, exposure shift and
    `tone_response_strength`.
- **Plan JSON:** prints `"pipeline": "print_density_v1"` plus the new fields.

- [ ] **Step 1: Write the failing tests:**
  - `test_print_gate_non_negative` (Review Focus 1): solving with `velvia_50` + `kodak_2383`,
    `kodachrome_64` + 2383, and a monochrome stock + 2383 gives no `print_finish`. Vision3 250D
    + 2383 gives a plan with `use_print_density` set.
  - `test_print_summary_pipeline`: the profiles response lists 2383 with pipeline
    `print_density_v1`, and `fuji_3510` with `print_v2`.
- [ ] **Step 2: Run; confirm the tests fail.**
- [ ] **Step 3: Implement the wiring and switch the YAML pipeline.**
- [ ] **Step 4: Run the full core suite.** Expected: only the known 4 fail.
- [ ] **Step 5: Goldens.** Run `grep -rl "kodak_2383\|editorial_matte"` over the golden and
  fixture directories, and list the hits in the ledger. If any render-compare test drifts, report
  it. **Do not rebaseline.**
- [ ] **Step 6: Commit.** `feat(engine): 2383 on the density print pipeline; print only from colour negatives`.

### Task 5: Probe support for print stocks

**Files:**
- Modify: `cpp_engine/tools/dfee_grain_structure_assay.cpp:1340`. `--character-probe-preview`
  accepts an optional 7th argument, the print stock id.
- Modify: `tools/stock_character_probe.py`. Add `--print-stock ID`, passed through and recorded
  in the report.

- [ ] **Step 1: Make the probe report the print stock.** With `--print-stock kodak_2383` the
  report JSON must have `"print_stock": "kodak_2383"`, and its neutral ramp must differ from a run
  without it. Run the probe both ways through `research_storage.py run --output
  test-outputs/print-2383-probe-20261205/`; first see it fail (unknown argument).
- [ ] **Step 2: Implement the argument.** Rebuild Release.
- [ ] **Step 3: Rerun.** Expected: the report records the print stock, and the ramps differ.
- [ ] **Step 4: Commit.** `feat(tools): character probe can print through a print stock`.

### Task 6: Desktop Print tab

**Files:**
- Modify: `desktop/src/EngineController.{h,cpp}`:
  - defaults at 184;
  - ranges at 430;
  - `setFilmControl` at 524;
  - the print group at 700;
  - the request at 1164;
  - friendly labels at 1591.
- Modify: `desktop/qml/v2/inspector/FlPrintTab.qml`.
- Modify: `desktop/DESIGN.md`.
- Test: `desktop/tests/`. Add `print_timing_test.cpp`, or extend the existing controller test
  target if there is one.

**Interfaces:**
- **New film-control keys and defaults:**
  - `print_auto_timing: true`;
  - `print_density: 0` (range −24..24);
  - `print_light_c`, `print_light_m`, `print_light_y: 0` (range −12..12).
  They are added to the `print` group list and the request.
- **New QML API:**
  - `Q_PROPERTY(bool currentStockIsNegative …)`: catalog group == "negative"; "none" → false.
  - `Q_PROPERTY(QString printPipeline …)`: the current print stock's pipeline, or "".
  - `Q_PROPERTY(QVariantMap printDefaultTiming …)`: {density, c, m, y} for the current print
    stock.
- **Choosing a `print_density_v1` stock** writes `printDefaultTiming` into `print_density` and
  `print_light_*`, in one history entry. `resetControlGroup("print")` uses those defaults for the
  timing keys.

**QML:**
- **When `!engine.currentStockIsNegative`:** the card and controls are disabled. A caption reads:
  "Print films print from colour negatives."
- **When `printPipeline === "print_density_v1"`:**
  - Strength;
  - Auto timing (`FlSwitch`, or the existing toggle row control). Tip: "Times the print so a
    normal frame prints at the lab's standard grey.";
  - Density: −24..24, suffix " pt", `neutral` = default; from "Darker" to "Lighter";
  - Contrast;
  - Paper black, with labels "Deep" and "Softer";
  - Color head: `print_light_c/m/y`, ±12 " pt", `neutral` = the stock default, with a zero tick
    if `FlSliderRow` supports one (if not, skip the tick and ledger it).
- **Light tips:**
  - Cyan: "Adds cyan or red to the print, in printer points."
  - Magenta: "Adds magenta or green to the print, in printer points."
  - Yellow: "Adds yellow or blue to the print, in printer points."
- **When `print_v2`:** the existing controls, unchanged.

- [ ] **Step 1: Write the failing desktop tests:**
  - `printStockAppliesDefaultTiming` (Review Focus 5): set the stock to 2383 (stub defaults
    {1, 2, 3, 4}). The keys read 1/2/3/4. Switch to `fuji_3510`, and `print_c/m/y` are unchanged.
    Reset the print group on 2383, and the keys return to 1/2/3/4.
  - `printDisabledForSlide`: with `velvia_50`, `currentStockIsNegative` is false; with
    `vision3_250d` it is true; with `none` it is false.
- [ ] **Step 2: Run the desktop ctest.** From PowerShell, with
  `$env:PATH = "C:\Qt\6.8.3\msvc2022_64\bin;" + $env:PATH`. Confirm the new tests fail.
- [ ] **Step 3: Implement** the controller and QML, and update DESIGN.md.
- [ ] **Step 4: Rebuild desktop Release and run ctest.** Expected: all pass.
- [ ] **Step 5: Commit.** `feat(desktop): 2383 print timing controls; Print disabled for non-negatives`.

### Task 7: Paper finish (Texture) and Editorial Matte migration

**Files:**
- Move: `profiles/print_stocks/editorial_matte.yaml` → `profiles/paper_finishes/matte.yaml`.
  Use `git mv`; set id `matte` and name `Matte`.
- Modify: engine:
  - `session.cpp`: a `paper_finishes_dir_`, and `paper_profile(id)` cloned from
    `print_profile`;
  - `solver.hpp/.cpp`: `std::optional<PrintFinishPlan> paper_finish`, built from the paper
    profile exactly as a `print_v2` plan, with strength 1 and the timing/contrast/black controls
    at 0;
  - the controls and request: `std::string paper_finish = "none"`;
  - `session.cpp` ~3103 and ~3911: apply `paper_finish` after print, before post-film colour,
    through `renderer.apply_print_finish`.
- Modify: desktop:
  - `EngineController`: the key `paper_finish` (default "none") in the `texture` group;
  - migration in `ScanControls.cpp` (or next to `migrateStoredScan`): stored
    `print_stock == "editorial_matte"` becomes `print_stock = "none"` and
    `paper_finish = "matte"`;
  - `FlTextureTab.qml`: a "Paper finish" `FlSegmented` [None, Matte]. Tip: "Sets the paper
    surface. Matte gives softer blacks and gentler colour.";
  - `DESIGN.md`.
- Test: `test_core.cpp`, and the desktop tests.

- [ ] **Step 1: Write the failing tests:**
  - **Core `test_paper_finish_matches_editorial_matte`:** render a fixed ramp through
    `print_stock = editorial_matte` on the current code. Store the expected values in the test
    first, while that stock still exists. Then `paper_finish = matte` with no print gives the
    same values within 1e-5.
  - **Core `test_paper_finish_keeps_black`:** a black input maps to the darkest output, and the
    darkest output is unchanged from the Editorial Matte reference. No new lift.
  - **Desktop `migratesEditorialMatte`** (Review Focus 4): a stored map with
    `print_stock: editorial_matte` loads as `print_stock: none`, `paper_finish: matte`.
- [ ] **Step 2: Run; confirm the tests fail.**
- [ ] **Step 3: Implement**, and do the `git mv`. The print list no longer shows Editorial Matte.
- [ ] **Step 4: Rebuild engine and desktop Release; run both suites.** Expected: only the known
  4 fail.
- [ ] **Step 5: Commit.** `feat: Matte paper finish on Texture; Editorial Matte migrates from the print list`.

### Task 8: Tune the default timing, compare, document

**Files:**
- Modify: `profiles/print_stocks/kodak_2383.yaml`, `default_timing.*`.
- Create: `docs/film-look-development/kodak-2383-print-guide.md`, with evidence, model,
  measurements, timing and what is not established.
- Modify: the `docs/film-look-development/README.md` index.
- Modify: the Readout section of `vision3-250d-character-guide.md`, linking the guide.

- [ ] **Step 1: Probe 250D + 2383 through `research_storage.py`.** Run a neutral ramp and a
  colour atlas:
  - at neutral timing, Auto on;
  - at neutral timing, Auto off.
  Record:
  - mid-grey Status A against LAD;
  - system slope at mid-grey;
  - the black level;
  - the per-family chroma ratio against `vision3_250d` alone.
- [ ] **Step 2: Offline comparison with spektrafilm.**
  - Use a separate venv under `test-outputs/`.
  - Run the same 250D grey ramp and patches through its 2383 path.
  - Compare direction only: slope, the effect of +C/+M/+Y timing, and saturation.
  - Record the differences in the guide; copy no data.
- [ ] **Step 3: Ask the user before rendering.** Render the RAWs used before
  (`3071874357.arw`, `P1011077.RW2`, `1959333264.arw`) on 250D + 2383 at:
  - neutral timing;
  - a candidate warm timing;
  - Auto off.
- [ ] **Step 4: Tune `default_timing` toward the Hollywood look:** warm highlights, golden skin,
  dense slightly cool blacks. Use at most two iterations per issue, then show the user the
  sheets and the probe table. **Their approval is the gate.**
- [ ] **Step 5: Finish up.**
  - Write the guide.
  - Run storage `status`; remove regenerable bulk and keep the sheets and JSON.
  - Rebuild engine and desktop Release; run both suites.
- [ ] **Step 6: Commit.** `feat(profiles): 2383 default Hollywood timing; print guide`.
