# Black-and-White Negative Stage And V2 Profiles Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A table-driven black-and-white negative stage. Data-sheet curve families give the curve shape, push/pull and exposure response. The grey weights come from spectral sensitivity. Tri-X 400, T-Max 100 and HP5 Plus are brought to v2 on it.

**Architecture:**
- A new engine unit, `bw_negative_density`, loads a stock's `bw_negative_density` YAML block and interpolates the curve for the selected development time.
- When the plan is built, the solver turns that curve into a shared "developed curve" with the scan settings: one shared grade, the mid-grey pin and the Auto scan offset.
- The renderer runs the stage in place of the characteristic curve for these stocks, and blends it in perceptual tone as the slide stage does.
- Offline Python tools trace the data sheets, derive the grey weights and measure the reference corpora.

**Tech Stack:**
- C++20 engine (`cpp_engine`, MSVC + vcpkg, `dfee_tests`) and YAML profiles.
- Python 3: PyMuPDF and numpy in the research venv; colour-science after its licence check.
- Release desktop build.

**Spec:** `docs/superpowers/specs/2026-12-20-bw-negative-stage-design.md`

## Global Constraints

- **Scope:** only `tri_x_400`, `tmax_100` and `hp5_plus` get a `bw_negative_density` block. The other eight monochrome stocks and all colour stocks stay byte-identical.
- **Push/Pull:** clamped to −2..+2 stops. It is development only and never changes midtone brightness, with Auto scan on or off.
- **Scan grade:** one density-to-display contrast shared by every black-and-white stock, never set per stock. It is calibrated once to a reference negative contrast index of 0.56–0.58 (Kodak's normal-printing aim).
- **Auto scan:** recentres Film exposure only, within today's latitude limits (−0.3·lat..+0.4·lat, capped at ±3). It never changes contrast.
- **Blacks:** no floor anywhere. Shadow Lift is the existing black-preserving `shadow_toe`.
- **Rendered/RAW input** uses the stage at the existing monochrome strength (`kMaxToneAttenMono` 0.45, so 0.55 at Rendered Input 100). Do not change the attenuation. If the stock's directions do not show at that strength, report it to the user.
- **The tone curve is not applied twice.** For the three stocks the stage replaces the characteristic curve and the generic negative curve.
- **Number labels:** every number in YAML and data notes is labelled as manufacturer data, derived, inferred, measured here, or authored. Make no accuracy or parity claims.
- **Tracing:** values come from the tool, never read by hand. Each figure gets an overlay PNG.
- **Research runs:** at most about 5–6 minutes each (about 150 items, 0.3 s pause, one request at a time). Run them through `python tools/research_storage.py run --output test-outputs/<new> -- …`. Downloads are untrusted: put each in its own directory and run Python on them with `python -I`.
- **Lomography and non-CC sources:** keep only links, metadata and metrics.
- **Fit scope:** at most 4 rounds per stock. A round touches only grain values and documented grey-weight adjustments, never the traced curves or the scan grade.
- **Old tests:** never rebaseline; report failures. The known one is `test_negative_stage_latitude`.
- **Source edits:** use Edit or Python script files, never PowerShell `Set-Content`.
- **Commits:** no `Co-Authored-By` line. Stage only this plan's files. Never stage `docs/film-look-development/stock-character-axes-v1.md`, `*.jpg` at the repo root or `test-outputs/`.
- **Integration** (push, V2 badge, installer) waits for the user's approval after review. It is not in this plan.

## Review Focus

1. **Pre-film placement for a monochrome RAW at Film exposure ±2.** Mid-grey must land on the speed anchor through `scene_exposure_shift` exactly as it does on the slide stage. A double exposure shift would show as the stage tracking Film exposure twice. Test: `test_bw_stage_film_exposure_once` (Task 4).
2. **Push at the table ends (+2 when the latest published time is +1.5 stops, −2 with no pull time).** Extrapolation must stay monotone and capped, never produce a curve that crosses itself, and never invert. Test: `test_bw_extrapolation_capped_monotone` (Task 3).
3. **A rendered TIFF that is already black and white.** With an R=G=B input, the grey weights must give the same grey; the weights must sum to 1. Test: `test_bw_weights_sum_to_one` (Task 3, on the loaded YAML).
4. **Very dense or very thin negatives** (scene ±8 EV around mid-grey). The output must stay finite, monotone in input and within [0,1], with no NaN from log10 of zero. Test: `test_bw_stage_extremes_finite` (Task 4).
5. **A stock YAML with a malformed block** (row length mismatch, `push_minutes` not 5 long, minutes not increasing). Loading must throw `std::runtime_error` with the key named, not render garbage. Test: `test_bw_tables_reject_malformed` (Task 3).

---

### Task 1: Trace black-and-white data-sheet curve families and spectral curves

**Files:**
- Create: `tools/bw_datasheet_data.py`
- Create: `docs/film-look-development/tri-x-400-bw-negative-data.md`, `tmax-100-bw-negative-data.md`, `hp5-plus-bw-negative-data.md` (sources and trace sections only; Task 2 adds weights, Task 8 adds HP5's push)
- Create (committed, small): `docs/film-look-development/bw-traces/<stock>_<figure>.png` overlays

**Interfaces:**
- Consumes: the vector-path and raster helpers in `tools/reversal_datasheet_data.py`. Import them; do not copy.
- Produces: `python tools/bw_datasheet_data.py STOCK PDF OUTDIR` prints a `bw_negative_density` YAML block (keys below) and a `spectral:` list of `[nm, log_sensitivity]`, and writes the overlay PNGs into OUTDIR. `python tools/bw_datasheet_data.py --self-test` must pass.
- **YAML block** (all `numeric_arrays`/`numeric_values` after flattening, so the C++ loader reads flat keys):
  - `bw_negative_density.log_h`: increasing absolute log10 lux-s.
  - `bw_negative_density.development_minutes`: increasing.
  - `bw_negative_density.density`: row-major, `len(minutes) × len(log_h)`, diffuse density including base + fog.
  - `bw_negative_density.base_fog`.
  - `bw_negative_density.normal_minutes`.
  - `bw_negative_density.push_minutes`: exactly 5 values, for stops −2,−1,0,+1,+2.
  - `bw_negative_density.speed_iso`.
  - `bw_negative_density.reference_developer` and `bw_negative_density.grey_weights_source` (strings).

Steps:

- [ ] **Step 1: Write `--self-test`.** Build a synthetic vector figure in memory with PyMuPDF: 3 polylines with dash patterns `[]`, `[6 3]` and `[2 2]`, known axes and legend order. Assert that `separate_by_dash(paths)` returns the three curves in legend order, and that the resampled densities match the synthetic ones within 0.005. Also assert that `resample_common_axis(curves, step=0.05)` gives one shared `log_h` grid clipped to the overlap of all curves.
- [ ] **Step 2: Run the self-test and watch it fail.** Run `<venv python> -I tools/bw_datasheet_data.py --self-test`. Expected: FAIL (functions missing).
- [ ] **Step 3: Implement the tool.**
  - `SHEETS` entries: tri_x_400 (F-4017 p. 8 T-Max developer 6/7/9/11 min 35 mm, p. 9 D-76 as evidence); tmax_100 (F-4016 p. 8 T-Max developer 6/7/10/12 min); hp5_plus (2004 edition p. 5, one curve).
  - Separate curves with PyMuPDF `get_drawings()` path `dashes`, then legend order.
  - For HP5, place the relative axis so that its speed point (base + fog + 0.10) sits at `log10(0.8/speed_iso)` (ISO 6 speed relation). Record this in the data note.
  - Spectral figures: Tri-X p. 8 and T-Max 100 p. 8 as vector. Trace HP5's 2018 tungsten wedge with the existing raster mode; it emits the log sensitivity of the wedge outline.
- [ ] **Step 4: Run the self-test and watch it pass.** Same command as Step 2. Expected: PASS.
- [ ] **Step 5: Trace the real sheets.** Run the tool on the three scratchpad PDFs (each in its own untrusted directory) and look at every overlay.
  - Expected: the curves sit on the printed lines, there are 4 rows for Tri-X and T-Max 100 and 1 for HP5, and density increases monotonically in log H.
  - Write the three data notes: source URL, page and figure, method, overlay links, and a trust label per number.
- [ ] **Step 6: Commit.** `git add tools/bw_datasheet_data.py docs/film-look-development/*-bw-negative-data.md docs/film-look-development/bw-traces/`, then `git commit -m "research: trace black-and-white data-sheet curve families"`.

### Task 2: Grey weights from spectral sensitivity

**Files:**
- Create: `tools/bw_grey_weights.py`
- Modify: the three data notes from Task 1 (add a "Grey weights" section)

**Interfaces:**
- Consumes: the `spectral:` lists from Task 1.
- Produces: `python tools/bw_grey_weights.py STOCK SPECTRAL_YAML [--tungsten-2850]` prints `pan_weight_r/g/b`, summing to 1 to within 1e-6.

Steps:

- [ ] **Step 1: Check colour-science.** Check its licence (expect BSD-3) and that `colour.recovery.RGB_to_sd_Mallett2019` and `colour.SDS_ILLUMINANTS["D65"]` exist in the version installed into the research venv. Record the version, licence and API page in the Tri-X data note.
  - If the licence or the API does not match, stop and report to the user.
- [ ] **Step 2: Write `--self-test`.**
  - A flat sensitivity gives the same weights as integrating the three upsampled primaries under D65, normalised. Assert they sum to 1.
  - A sensitivity that is zero above 600 nm gives `w_r < 0.05`.
  - With `--tungsten-2850`, a wedge equal to the 2850 K Planck SPD gives the flat-sensitivity weights back.
- [ ] **Step 3: Run the self-test and watch it fail.** Run `<venv python> -I tools/bw_grey_weights.py --self-test`. Expected: FAIL.
- [ ] **Step 4: Implement the tool.** For each primary, `w_c = Σ S(λ)·R_c(λ)·E_D65(λ)` over 380–720 nm at 5 nm, where:
  - `S` is `10**log_sensitivity`, interpolated;
  - `R_c` is the Mallett-Yuksel spectrum for the unit primary;
  - for HP5, the wedge is first divided by the Planck 2850 K SPD.

  Then normalise the weights to sum to 1.
- [ ] **Step 5: Run the self-test and watch it pass, then run the three stocks.** Expected: PASS. Record each stock's weights and method in its data note.
- [ ] **Step 6: Commit.** `git commit -m "research: black-and-white grey weights from spectral sensitivity"`.

### Task 3: Engine tables, development interpolation and developed curve

**Files:**
- Create: `cpp_engine/include/dfee/bw_negative_density.hpp`, `cpp_engine/src/bw_negative_density.cpp`
- Modify: `cpp_engine/CMakeLists.txt:34` (add the source next to `src/reversal_density.cpp`)
- Test: `cpp_engine/tests/test_core.cpp` (new tests registered in `main()` next to `test_reversal_density_tables()`)

**Interfaces:**
- Produces:
  ```cpp
  struct BwNegativeTables {
      std::vector<float> log_h;                  // increasing, absolute log10 lux-s
      std::vector<float> minutes;                // increasing
      std::vector<std::vector<float>> density;   // [time][log_h], base+fog included
      float base_fog = 0.0F;
      float normal_minutes = 0.0F;
      std::array<float, 5> push_minutes{};       // stops -2..+2
      float speed_iso = 100.0F;
  };
  std::optional<BwNegativeTables> load_bw_negative_tables(const FilmStockProfile& profile); // nullopt without the block; throws std::runtime_error naming the key if malformed
  BwNegativeTables build_bw_negative_tables(std::vector<float> log_h, std::vector<float> minutes,
                                            std::vector<std::vector<float>> density, float base_fog,
                                            float normal_minutes, std::array<float, 5> push_minutes, float speed_iso);
  float bw_development_minutes(const BwNegativeTables& t, float push_stops);   // piecewise linear through push_minutes
  float bw_density_at(const BwNegativeTables& t, float minutes, float log_h);  // see Step 3
  float bw_contrast_index(const BwNegativeTables& t, float minutes);          // Kodak CI: mean gradient between the points 0.1 above base+fog and 2.0 log H further on (ANSI/ISO method), documented in the header
  float bw_grey_log_h(const BwNegativeTables& t);                              // log10(0.8/speed_iso) + kGreyAboveSpeedPoint
  ```
  - `kGreyAboveSpeedPoint` is a named constant in the `.cpp`, about 1.0 log H (mid-grey about 3⅓ stops above the ISO 6 speed point).
  - The builder confirms the source for it (ISO 6 / ISO 2720 meter calibration) and records it in the header comment. If the source gives a different value, rule and ledger it.

Steps:

- [ ] **Step 1: Write the failing tests** in `test_core.cpp`, on a synthetic two-time family: straight lines of slope 0.50 and 0.70, base + fog 0.25, with a toe.
  - `test_bw_tables_round_trip`: at each published time, `bw_density_at` equals the row at the table points to within 1e-4.
  - `test_bw_interpolation_between_times`: at the mid time, density lies between the two rows at every `log_h`, and `bw_contrast_index` lies strictly between the two times' CI.
  - `test_bw_extrapolation_capped_monotone`: at the minutes for +2 when +2 lies beyond the last row, density is non-decreasing in log H and CI ≤ 1.25 × the last row's CI. Below the first row, CI ≥ 0.75 × the first row's CI and density ≥ base_fog.
  - `test_bw_tables_reject_malformed`: row length mismatch, `push_minutes` of size 4, and non-increasing minutes each throw `std::runtime_error` whose `what()` contains `bw_negative_density`.
  - `test_bw_weights_sum_to_one`: for each of `tri_x_400`, `tmax_100` and `hp5_plus` that has the block, `pan_weight_r + pan_weight_g + pan_weight_b` is within 1e-4 of 1. Skip with a printed note until Task 6, 7 or 8 adds the block.
  - `test_bw_untouched_stocks_have_no_block`: `load_bw_negative_tables` returns nullopt for the other 8 monochrome stocks.
- [ ] **Step 2: Build and run, and watch the new tests fail to compile.** Run `cmake --build . --config Release --target dfee_tests`. Expected: fails to compile (header missing). Apply the `test_negative_stage_latitude` workaround from earlier runs whenever the full suite must run.
- [ ] **Step 3: Implement the header and source.**
  - Each row is a monotone cubic over `log_h`, flat beyond the ends, the same as `print_density_at`. Reuse that helper through a one-channel `PrintDensityTables`, or factor out the private monotone-cubic routine it uses; do not write a second one.
  - Between times, interpolate linearly in minutes at constant log H.
  - Beyond the published range, scale the nearest row's density above base_fog about `bw_grey_log_h` by the CI ratio, extrapolated linearly in minutes from the last two rows. Cap the ratio at 1.25 (above) and 0.75 (below), and clamp density ≥ base_fog.
  - The loader reads `numeric_arrays` and `numeric_values` as `reversal_density.cpp`'s `read_array` does.
- [ ] **Step 4: Run the tests and watch them pass.** Expected: the new tests pass; the only failure is the known `test_negative_stage_latitude`.
- [ ] **Step 5: Commit.** `git add cpp_engine/include/dfee/bw_negative_density.hpp cpp_engine/src/bw_negative_density.cpp cpp_engine/CMakeLists.txt cpp_engine/tests/test_core.cpp`, then `git commit -m "feat(engine): black-and-white negative density tables"`.

### Task 4: Scan, renderer stage and solver wiring

**Files:**
- Modify: `cpp_engine/include/dfee/bw_negative_density.hpp`, `cpp_engine/src/bw_negative_density.cpp` (scan)
- Modify: `cpp_engine/include/dfee/solver.hpp:202-210` (plan fields)
- Modify: `cpp_engine/src/solver.cpp:829-862` (a monochrome branch beside the reversal one)
- Modify: `cpp_engine/src/renderer.cpp:1464-1534` (`apply_bw_negative_stage`, dispatched next to `apply_reversal_stage`)
- Test: `cpp_engine/tests/test_core.cpp`

**Interfaces:**
- Consumes: Task 3's API.
- Produces:
  ```cpp
  struct BwScanSettings {
      float contrast = 0.0F;           // -1..1, scales the grade by ±15 %
      float highlight_rolloff = 0.0F;  // -1..1, as ReversalSettings
      float push_stops = 0.0F;         // -2..2
      float recentre_ev = 0.0F;        // Auto scan; 0 when off
  };
  struct BwDevelopedCurve {            // built once per plan
      std::vector<float> log_h, density;   // the curve at the selected development time
      float pin_density = 0.0F;            // density printed at display mid-grey
      float grade = 0.0F;                  // kBwScanGrade * (1 + 0.15 * contrast)
      float highlight_rolloff = 0.0F;
      float grey_log_h = 0.0F;
  };
  BwDevelopedCurve bw_develop(const BwNegativeTables& t, const BwScanSettings& s);
  float bw_scan_pixel(const BwDevelopedCurve& c, float grey_linear_rel_mid); // scene grey/0.18 -> display linear in [0,1]
  ```
  `FilmResponsePlan` gains `bool use_bw_negative_stage = false; std::shared_ptr<const BwDevelopedCurve> bw_curve;`.
- **Scan, decided:**
  - `log_h = grey_log_h + log10(grey_linear_rel_mid)`.
  - `D = density(log_h)`.
  - `pin_density = density(grey_log_h + log10(2)·recentre_ev)`, on the developed curve.
  - Print density `P = grade·(D − pin_density)`, and `display = 0.18·10^(−P)`. Above 0.18, the highlight rolloff is `x/(1+0.30·rolloff)` in log display, as the reversal stage does. Clamp to [0,1].
  - `kBwReferenceCI = 0.57F` and `kBwReferencePrintGradient` are named constants with a cited source (paper-grade data for a grade 2 / ISO R 110 paper); `kBwScanGrade = kBwReferencePrintGradient / kBwReferenceCI`.

Steps:

- [ ] **Step 1: Capture byte-identity hashes at BASE (before any edit).** Write `test_bw_stage_leaves_other_stocks`. It renders a synthetic 64×16 log ramp, R≠G≠B, through `FilmRenderer::render` with a filmic_v5 plan for each of the 8 untouched monochrome stocks and for `portra_400`, `provia_100f` and `kodachrome_25`, and FNV-1a hashes the floats. Run it once on BASE, paste the printed hashes into the test as expected values, then commit only the test. This is a new golden captured from unchanged code, not a rebaseline.
- [ ] **Step 2: Write the failing behaviour tests.** Use Task 3's synthetic family with base + fog 0.25. Run the stage at full strength (`tone_response_strength = 1`).
  - `test_bw_scan_reference_slope`: a straight-line negative of CI 0.57 at grade 1 gives a mid-grey display slope `d log10(display)/d log10(H)` equal to `kBwReferencePrintGradient` to within 1e-3.
  - `test_bw_push_raises_upper_contrast`: at push +1 compared with 0, `D(+2 EV) − D(−2 EV)` grows, and `D(−3 EV)` grows by less than that growth.
  - `test_bw_midgrey_pinned_across_push`: for push −2,−1,0,+1,+2, with `recentre_ev` 0 and also −1, `bw_scan_pixel(c, 2^recentre_ev)` is equal across push values to within 1e-4.
  - `test_bw_auto_scan_recentres_not_contrast`: −1 EV with `recentre_ev = −1` prints mid-grey at 0.18 ± 1e-3. The slope at mid-grey at push +1 stays above the slope at push 0, with Auto scan on.
  - `test_bw_no_floor_and_shadow_lift`: display at −8 EV is < 0.002 and strictly decreasing toward darker input. With `shadow_lift_norm = 0.5`, an input of 0 still outputs 0.
  - `test_bw_stage_extremes_finite`: inputs 0, 1e-12, 0.18·2^±8 and 1e6 give finite values in [0,1], monotone in input.
  - `test_bw_stage_film_exposure_once`: a plan built by the solver for `tri_x_400` (with the block from Task 6, else a synthetic profile) at Film exposure +1 with Auto scan off prints scene mid-grey one stop of the developed curve brighter, not two.
- [ ] **Step 3: Build and run, and watch them fail.** Expected: compile failure, then the new tests FAIL.
- [ ] **Step 4: Implement.**
  - `bw_develop` and `bw_scan_pixel` as decided above.
  - **Solver:** inside the negative-stage branch, when `stock_type == Monochrome` and `load_bw_negative_tables` gives tables, set:
    - `use_negative_stage = false` and `recentre_ref_ev = 0`;
    - `use_bw_negative_stage = true`;
    - `tone_response_strength = clamp(profile_strength)`, as the reversal branch does;
    - `bw_curve` from `bw_develop` with `contrast`/`highlight_rolloff` mapped as for `ReversalSettings`, `push_stops = push.stops`, and `recentre_ev = scan_auto ? clamp(film_exposure_ev, lo, hi) : 0`.
    - Do not apply `apply_development_push` to this path.
  - **Renderer:** `apply_bw_negative_stage(rgb_linear, response)` reads channel 0 (the panchromatic conversion already ran), uses the same `scale` placement and a 4096-entry LUT over −6..+3 log units, the same perceptual-tone blend by `tone_response_strength`, and `shadow_toe`. It writes grey to all three channels.
  - **Dispatch:** in `apply_film_tone_response`, before `toned`: `if (response.use_bw_negative_stage && response.bw_curve)`.
  - Leave grain, halation and acutance unchanged.
- [ ] **Step 5: Run the tests and watch them pass.** Expected: every new test passes, `test_bw_stage_leaves_other_stocks` matches the BASE hashes, and the only failure is the known `test_negative_stage_latitude`.
- [ ] **Step 6: Commit.** `git commit -m "feat(engine): black-and-white negative stage with shared scan grade"`.

### Task 5: Monochrome tone metrics and corpus entries

**Files:**
- Modify: `tools/reversal_reference_metrics.py` (`--mono` measure mode, three `FILMS` entries, self-test)
- Modify: `tools/lomography_reference_register.py` (film slugs for the three stocks, pushed tags)

**Interfaces:**
- Produces:
  - `measure --stock STOCK --mono` writes `docs/film-look-development/<stock>-reference-metrics.json` with per-image and aggregate (median and IQR) metrics:
    - `black_p1`, `black_p5`, `hi_p95`, `hi_p99`, `top_decile_sep`;
    - `mid_slope_25_75`, `local_gradient`;
    - `band_occupancy[5]`, `shadow_gradient_energy`, `residual_chroma`.
  - Records with `pushed: true` are aggregated separately.
  - Records with `filter_tag` (red or orange filter) are left out of the main aggregate.
  - Images with `residual_chroma` above a threshold (pick and document it, about 4 OKLab chroma units at the 95th percentile) are dropped as not black and white.
  - `select()` and caps are reused unchanged.

Steps:

- [ ] **Step 1: Extend `--self-test` with failing cases.**
  - A synthetic linear ramp image gives five equal band occupancies within 0.02 and `mid_slope_25_75` within 2 % of the analytic value.
  - A sepia-toned ramp is rejected by `residual_chroma`.
  - `film_re` for each new entry matches "Kodak Tri-X 400", "TMax 100", "T-Max 100" and "HP5+" but not "Tri-X 320", "T-Max 400" or "HP5 Plus 400 xp2".
  - The pushed regex matches "pushed to 1600", "@3200", "+2" and "EI 800".
- [ ] **Step 2: Run the self-test and watch it fail.** Run `<venv python> -I tools/reversal_reference_metrics.py --self-test`. Expected: FAIL.
- [ ] **Step 3: Implement.**
  - Metrics on OKLab L. `local_gradient` is the mean Sobel magnitude at 512 px long edge.
  - The `FILMS` entries have `exclude_re` covering: digital simulations (the K25 list), toning/sepia/lith/cyanotype, XP2/BW400CN/chromogenic, other films, infrared, film soup, and cross-processing.
  - Totals: about 150 per source per stock, within the 5–6 minute limit.
- [ ] **Step 4: Run the self-test and watch it pass.** Expected: PASS.
- [ ] **Step 5: Commit.** `git commit -m "research: monochrome tone metrics and black-and-white corpus entries"`.

### Task 6: Tri-X 400 v2 profile, corpus, guide and review

**Files:**
- Modify: `profiles/stocks/tri_x_400.yaml` (the `bw_negative_density` block from Task 1; derived `pan_weight_*` from Task 2; grain only in fit rounds)
- Create: `docs/film-look-development/tri_x_400-reference-{register,metrics}.json`
- Create: `docs/scene-to-film/tri-x-400-tone-character-guide.md`
- Create: `docs/film-look-development/tri-x-400-bw-review-01.md`
- Modify: `docs/film-look-development/tri-x-400-bw-negative-data.md` (push table section)

**Interfaces:**
- Consumes: the outputs of Tasks 1–5.
- Produces: a profile on which `load_bw_negative_tables` succeeds, with `push_minutes` from Kodak's normal time and its EI 800/1600/3200 T-Max developer times. Pull times come from the CI-against-time chart, as the spec says.

Steps:

- [ ] **Step 1: Write the block and push table into the YAML,** with a trust label comment per key. Run `dfee_tests`. Expected: `test_bw_weights_sum_to_one` and `test_bw_stage_film_exposure_once` now run against Tri-X and pass.
- [ ] **Step 2: Corpora.** Run Openverse and Lomography through `research_storage.py`, each run ≤ 6 min, then `measure --mono`. Expected: ≥ 60 measured main and ≥ 10 pushed, or a recorded shortfall.
- [ ] **Step 3: Write the tone guide.** Cover what the data and corpus say about:
  - black depth;
  - highlight end;
  - mid contrast;
  - shadow detail;
  - skies, skin and reds.

  Include failure criteria tied to the anti-goals: milky blacks, push as a contrast slider, Auto scan undoing push, digital black and white.
- [ ] **Step 4: Render r0 and r1, and score them.** r0 is the old profile from git (`git show BASE:profiles/stocks/tri_x_400.yaml`); r1 is the new one. Use `bash test-outputs/k64-review/render.sh tri_x_400 /abs/out` for the 19 photos.
  - For the sweep, run `dfee_bespoke_portra800.exe` with argv[9] = Film exposure −2..+2 and `DFEE_PUSH` = −1..+2, on `portrait_window` and `skyline_a`.
  - Score with a scratchpad script that applies the Task 5 metrics.
  - Expected: all four directions hold (underexposure loses shadow separation; highlights compress over; push raises mid/upper contrast more than shadows; pull flattens).
  - If a direction is too weak at strength 0.55, report it to the user rather than changing the attenuation.
- [ ] **Step 5: Fit rounds r2–r4 if needed,** grain and documented weights only. Write the review record: rounds, metrics against the corpus, sweep table, accepted deviations, and contact sheets named `tri_x_400_<subject>.jpg`.
- [ ] **Step 6: Commit.** `git commit -m "feat(profiles): Tri-X 400 black-and-white v2, review 01"`.

### Task 7: T-Max 100 v2 profile, corpus, guide and review

Same as Task 6 for `tmax_100`, with these differences:
- the reference developer is T-Max developer, 6/7/10/12 min;
- push times come from F-4016's processing tables;
- the files are `tmax_100-*` and `tmax-100-*`.

Expected sweep direction: highlights hold at +2, with no shoulder compression. This is the contrast with Tri-X; record it.

- [ ] **Step 1: Write the YAML block and push table.** Run `dfee_tests`. Expected: PASS except the known test.
- [ ] **Step 2: Build the corpora and measure.**
- [ ] **Step 3: Write the guide.**
- [ ] **Step 4: Render and score r0/r1, and run the sweep.** Also score separation from Tri-X: mid slope and highlight end differ in the direction the curves predict.
- [ ] **Step 5: Run fit rounds if needed, then write the review.**
- [ ] **Step 6: Commit.** `git commit -m "feat(profiles): T-Max 100 black-and-white v2, review 01"`.

### Task 8: HP5 Plus v2 profile with inferred push

**Files:** as in Task 6 for `hp5_plus`, plus a `tools/bw_datasheet_data.py` subcommand `infer-push`.

**Interfaces:**
- Consumes:
  - the Tri-X tables (Task 6) for the time-to-CI relationship, in the Kodak developer closest to Ilfotec HC. Use the HC-110 CI curve from F-4017 p. 9, and record the choice;
  - Ilford's per-EI Ilfotec HC 1+31 times.
- Produces: `python tools/bw_datasheet_data.py infer-push hp5_plus` prints the HP5 rows per push. Each row is HP5's normal curve with its above-fog density reshaped so that:
  - its CI equals the target CI;
  - the slope change is distributed along log H in the same proportion as the Tri-X family's change between its normal and pushed rows (little in the toe, most in the upper straight line).

  Every row is labelled `inferred`.

Steps:

- [ ] **Step 1: Add the failing self-test cases.**
  - Inferring Tri-X's own +1 row from its normal row, with Tri-X's distribution, reproduces the published +1 row within 0.03 density.
  - Inferred rows are monotone and ordered by push.
- [ ] **Step 2: Run the self-test and watch it fail.** Expected: FAIL.
- [ ] **Step 3: Implement `infer-push`.**
- [ ] **Step 4: Run the self-test and watch it pass.** Expected: PASS.
- [ ] **Step 5: Do the Task 6 steps 1–5 for HP5.** In the data note and the guide, state plainly that the push is inferred. In the sweep, record HP5's softer normal curve against Tri-X.
- [ ] **Step 6: Commit.** `git commit -m "feat(profiles): HP5 Plus black-and-white v2 with inferred push, review 01"`.

### Task 9: Release build and final checks

- [ ] **Step 1: Rebuild Release.** Run `cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release` and `cmake --build desktop/out/build --config Release --target DFEE stock_catalog_tests`. Expected: success.
- [ ] **Step 2: Run the tests.** Run `dfee_tests` with the latitude workaround (restore afterwards), and `stock_catalog_tests` with Qt and vcpkg on PATH. Expected: PASS except the known test. Report any other failure by name; do not rebaseline.
- [ ] **Step 3: Check the preview timing.** Time one 1024 px Tri-X preview against the same image on `delta_100` (still on the old path). Expected: within 10 %.
- [ ] **Step 4: Stop the processes you started** and prune regenerable bulk under `test-outputs/` per AGENTS.md (dry-run first).
- [ ] **Step 5: Hand the review sheets and sweep tables to the user** for approval. The V2 badges, push and installer follow only after their approval.
