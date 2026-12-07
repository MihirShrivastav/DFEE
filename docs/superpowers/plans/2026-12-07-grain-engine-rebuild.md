# Grain Engine Rebuild Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Under `filmic_v5`, replace display-space grain with one correlated grain generated
in negative density at the real exposure, with controls relative to the film (100 = this
film's own grain).

**Architecture:**
- The existing tiled grain field gains a quarter-resolution coarse plane.
- `apply_film_tone_response` takes an optional `NegativeGrain`. It perturbs each channel's
  display log exposure by σ_D(p)·noise, where p is the fraction of the negative's density
  range in use. The scan re-centring and the stock curve then carry the grain to the output
  as a per-channel multiplier.
- The solver resolves relative controls (`grain_amount_rel`, `grain_size_rel`,
  `grain_character`) against the stock. It migrates old absolute values and keeps
  `filmic_v4` byte-identical.

**Tech Stack:** C++20, OpenCV, MSVC/vcpkg (`cpp_engine`); Qt 6 / QML (`desktop`); Python 3
with numpy, cv2 and matplotlib (measurement).

**Spec:** `docs/superpowers/specs/2026-12-07-grain-engine-rebuild-design.md`

## Global Constraints

- **Pipeline.** New behaviour only under `filmic_v5` (`FilmResponsePlan::use_negative_stage`).
  `filmic_v4` renders stay byte-identical.
- **Build and test.**
  - Build: `cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release`, from the
    repo root.
  - Engine tests: `cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_tests.exe`.
  - Suite: `ctest -C Release -j6` in the build directory. The known pre-existing failures
    are `dfee_scene_input_tests`, `dfee_scene_linear_tests`, `dfee_session_tests` and
    `dfee_spatial_session_tests`; no new failures are allowed.
- **Tests.** Use throwing `check(...)`. Never use `assert`, which is compiled out in
  Release.
- **Memory.** Grain field memory stays within today's bound (≈82 MiB for two colour
  octaves) plus at most 1/16 for the coarse plane.
- **Performance.** Preview grain plus tone time is no more than 20% slower than today on the
  same frame.
- **Research renders** run through
  `python tools/research_storage.py run --output test-outputs/<new> --limit-mib <N> -- ...`
  inside the 1 GiB budget. Bulk exports are deleted after measurement.
- **Goldens.** No golden is rebaselined.
- **Commits.** Only on `film-stage-completion`. No Co-Authored-By lines. No pushes.
- **Source edits.** Never rewrite source with PowerShell `Get-Content`/`Set-Content`; use
  Edit or a Python script.
- **Copy rules.** UI tooltips are one or two short, plain sentences. The control copy:
  - Amount: "Sets how strong the grain is. 100 is this film's own amount."
  - Size: "Sets the size of the grain. 100 is this film's own size."
  - Character: "Makes the grain smoother or rougher. 50 is this film's own character."
- **Rebuild Release** (engine and desktop) after the last change.

## Review Focus

1. **A view region away from the frame's origin** (preview zoomed into the corner, export
   crop). Grain must line up with the same frame coordinates as the full render. Task 6
   adds an origin test.
2. **Pure-black and pure-white pixels** (0 and 1 after the tone stage, and luma ≤ 1e-4).
   No NaN, no speckle, no lifted mean. Task 5 tests the black branch.
3. **Old saved edits holding absolute `grain_strength` from v4 days.** They must not jump
   to 3× grain. Task 2 tests the migration.
4. **A monochrome stock** (zero chroma): the three channels must get identical grain.
   Task 5 tests it.
5. **Auto scan off (Fixed scan) and EV ±3 at the re-centring clamp.** Grain stays finite
   and monotonic in its amount. Task 5 tests EV −3 Fixed.

---

### Task 1: Wedge measurement tool and baseline

**Files:**
- Create: `tools/grain_wedge.py`. This is the committed version of the analysis script
  (scratchpad `grain/grain_wedge.py`), parameterised.
- Output: `test-outputs/grain-baseline-v5-20261207/grain_wedge.json`

**Interfaces:**
- Produces:

  ```
  python tools/grain_wedge.py <outdir> --stocks a,b --evs -2,0,2 [--correlated 1] [--pipeline filmic_v5]
  ```

  It writes `<outdir>/grain_wedge.json`, shaped
  `{label: [{"L_out","grain_L_1to1","grain_L_fit1600","grain_L_thumb500","grain_ab_1to1"}...]}`
  with `label = "<stock> EV<ev>"`, plus `grain_vs_tone.png` and `grain_crops_1to1.jpg`.
  Later tasks consume the JSON.

- [ ] **Step 1:** Port the scratch script.
  - Arguments via `argparse`; the output path made absolute.
  - Exports go to `<outdir>/tmp` and are removed per configuration.
  - The 4000×2667 wedge with 14 bands keeps its current construction (display OKLab L
    0.08–0.96).
- [ ] **Step 2:** Run the baseline for the 9 V2 stocks at EV 0 with `--correlated 1`
  (today's display-space grain).

  ```
  python tools/research_storage.py run --output test-outputs/grain-baseline-v5-20261207 --limit-mib 400 -- python tools/grain_wedge.py test-outputs/grain-baseline-v5-20261207 --stocks portra_160,portra_400,portra_800,gold_200,ultramax_400,vision3_250d,cinestill_800t,superia_400,kodachrome_64 --evs 0 --correlated 1
  ```

  Expected: the JSON has 9 labels. Portra 400's `grain_L_fit1600` peak is about 0.0095,
  matching the analysis.
- [ ] **Step 3:** Commit `tools/grain_wedge.py`. The baseline JSON stays in `test-outputs`
  as a reference, not committed.

### Task 2: Relative grain controls and migration (solver)

**Files:**
- Modify: `cpp_engine/include/dfee/bridge_types.hpp` (`NativePreviewRenderRequest`, near
  `grain_correlated`)
- Modify: `cpp_engine/include/dfee/solver.hpp` (`SolverControls`)
- Modify: `cpp_engine/src/session.cpp:1018` and `:2905` (copy request → controls)
- Modify: `cpp_engine/src/solver.cpp:940-1065` (grain resolution)
- Test: `cpp_engine/tests/test_core.cpp`

**Interfaces:**
- Produces three new fields, each `float` with default `-1.0F` meaning "the film's own",
  on both `NativePreviewRenderRequest` and `SolverControls`:
  - `grain_amount_rel`, 0–200;
  - `grain_size_rel`, 0–200;
  - `grain_character`, 0–100.
- Produces `MaterialEffectsPlan::grain_amount_mult` (float, 1 = stock), set by the solver.
- Resolution rules, for every pipeline:
  - `strength = stock grain.strength × amount_rel/100`;
  - `size = stock grain.size × 2^((size_rel − 100)/100)`;
  - roughness = the stock roughness r₀ moved linearly towards 0 (character 0) or 1
    (character 100), with 50 → r₀.
- **Migration.** When a relative field is −1 and the matching legacy absolute field
  (`grain_strength`, `grain_size`, `grain_roughness`) is ≥ 0, the legacy value is used
  as-is. That is the old behaviour, so old edits render unchanged. Relative fields win when
  both are set.
- `grain_amount_mult = amount_rel/100`, or `legacy strength / stock strength` when
  migrated, or 1.

- [ ] **Step 1: Write the failing test** `test_grain_relative_controls`, using a
  `grain_plan(stock, controls)` helper that calls `RenderPlanSolver().solve` like
  `negative_stage_plan`:

  ```cpp
  // portra_400: stock grain.strength 0.17, size 0.40
  check(plan(rel 100).material_effects.grain_strength == stock_strength, "100 is the film's own amount");
  check(std::abs(plan(rel 200).grain_strength - 2 * stock_strength) < 1e-6F, "200 doubles it");
  check(plan(rel 0).grain_strength == 0.0F, "0 is off");
  check(std::abs(plan(size_rel 200).grain_size - 2 * 0.40F) < 1e-5F && std::abs(plan(size_rel 0).grain_size - 0.20F) < 1e-5F, "size spans half to double");
  check(plan(character 50).grain_roughness == stock_roughness && plan(character 0).grain_roughness == 0.0F && plan(character 100).grain_roughness == 1.0F, "character centres on the film");
  check(plan(legacy grain_strength 0.6).grain_strength == 0.6F, "old saved edits render as before");
  check(std::abs(plan(legacy 0.6).material_effects.grain_amount_mult - 0.6F / 0.17F) < 1e-4F, "migration ratio");
  check(plan(legacy 0.6, rel 100).grain_strength == stock_strength, "relative wins over legacy");
  ```

- [ ] **Step 2:** Build and run `dfee_tests`. Expected: a compile failure on the
  `grain_amount_rel` member, then a FAIL.
- [ ] **Step 3:** Add the fields and copy them in session at both sites. Implement the
  rules in `solver.cpp`. The rules apply before the push multipliers and `grain_amount`
  ("Off"/"Low"/"High"), which keep their current order.
- [ ] **Step 4:** Run `dfee_tests` (PASS) and ctest (only the known 4 fail).
- [ ] **Step 5:** Commit: `feat(engine): grain controls relative to the film, with legacy migration`.

### Task 3: Per-stock grain properties

**Files:**
- Modify: `cpp_engine/src/profile.cpp:259-262` (numeric whitelist) and `:296` (string
  whitelist)
- Modify: `cpp_engine/include/dfee/solver.hpp` (`MaterialEffectsPlan`)
- Modify: `cpp_engine/src/solver.cpp` (grain block)
- Test: `cpp_engine/tests/test_core.cpp`

**Interfaces:**
- Produces profile keys:
  - `grain.granularity` (float; σ in negative stops at normal mid-grey);
  - `grain.granularity_source` (string, provenance).
- Produces `MaterialEffectsPlan` fields:
  - `float grain_granularity` (G after `grain_amount_mult` and push);
  - `bool grain_on_negative`, true when `controls.negative_stage` and the stock has grain.
- When `grain.granularity` is absent: `G = kGranularityPerStrength × grain.strength`. The
  constant lives in `solver.cpp`. It is set in Task 7 from the V2 calibration; until then
  it is 0.05.
- Under `negative_stage` the solver sets `grain_correlated = true` (one model).

- [ ] **Step 1: Write the failing test** `test_grain_negative_plan`:

  ```cpp
  auto v5 = grain_plan("portra_400", negative_stage=true), v4 = grain_plan("portra_400", false);
  check(v5.material_effects.grain_on_negative && !v4.material_effects.grain_on_negative, "only v5 puts grain on the negative");
  check(v5.material_effects.grain_correlated, "v5 uses the correlated model");
  check(v5.material_effects.grain_granularity > 0.0F, "granularity resolved (derived until calibrated)");
  check(std::abs(grain_plan("portra_400", true, amount_rel 200).material_effects.grain_granularity - 2 * v5.material_effects.grain_granularity) < 1e-6F, "Amount scales G linearly");
  check(v4.material_effects.grain_correlated == false, "v4 keeps the stock's legacy model when grain_model is empty");
  ```

- [ ] **Step 2:** Run. Expected: compile failure, then FAIL.
- [ ] **Step 3:** Implement. Push multipliers apply to G and size as they do to strength.
- [ ] **Step 4:** Run `dfee_tests` and ctest.
- [ ] **Step 5:** Commit: `feat(engine): per-stock granularity and negative-grain plan fields`.

### Task 4: Coarse field plane

**Files:**
- Modify: `cpp_engine/experiments/grain_field_candidate.inc` (`GrainFieldData`,
  `prepare_filmic_grain_field`, `project_filmic_grain_field`)
- Modify: `cpp_engine/include/dfee/renderer.hpp` (`GrainField`)
- Modify: `cpp_engine/src/renderer.cpp:31-40` (`GrainFieldData`)
- Test: `cpp_engine/tests/test_core.cpp`

**Interfaces:**
- Produces `GrainFieldData::coarse` (a `cv::Mat`, single plane). It is shared by the three
  channels; coarse colour comes from the fine planes' independent part. It is stored at
  `ceil(w/4) × ceil(h/4)` and generated only when `effects.grain_on_negative`, with
  `grain_correlated_research_kernel(size × 3, scale / 4)`, so the clumps are about 3× the
  fine scale in frame terms. It is unit variance and periodic on the tiled path.
- Produces `float GrainField::sample_coarse(float source_x, float source_y) const`:
  bilinear sampling at (x/4, y/4), wrapped. It returns 0 when there is no coarse plane.
- Projection produces a coarse plane at `ceil(view_w/4) × ceil(view_h/4)` by the same box
  integral, renormalised to the source plane's std. That keeps an equal visual clump size
  at the view scale.
- The cache key gains `grain_on_negative`.

- [ ] **Step 1: Write the failing test** `test_grain_coarse_plane`:

  ```cpp
  MaterialEffectsPlan fx = v5 effects for portra_400;
  auto f = FilmRenderer().prepare_filmic_grain_field(2048, 1365, {GrainIdentityPolicy::Legacy, 7, 0}, fx);
  // the coarse plane has unit variance, is quarter size, and its autocorrelation length > the fine one's
  check(std::abs(stddev(coarse samples) - 1.0F) < 0.05F, "coarse plane unit variance");
  check(correlation_length(coarse, upsampled) > 2.5F * correlation_length(fine), "coarse clumps are larger");
  check(f.info().unique_storage_bytes <= fine_only_bytes * 17 / 16 + 64, "coarse plane costs at most 1/16");
  fx.grain_on_negative = false;
  check(prepare(..., fx).sample_coarse(10, 10) == 0.0F, "v4 fields have no coarse plane");
  ```

  `correlation_length` is the lag at which the normalised autocorrelation of 512 samples
  along x falls below 0.5. Put it in a test helper.
- [ ] **Step 2:** Run. Expected: compile failure, then FAIL.
- [ ] **Step 3:** Implement generation, sampling and projection.
- [ ] **Step 4:** Run `dfee_tests`, ctest and `dfee_grain_memory_assay` (build the target
  explicitly). Expected: the memory assay reports within the bound.
- [ ] **Step 5:** Commit: `feat(engine): quarter-resolution coarse grain plane for thin negatives`.

### Task 5: Grain in the negative (tone stage)

**Files:**
- Modify: `cpp_engine/include/dfee/renderer.hpp` (`NegativeGrain`, tone overload)
- Modify: `cpp_engine/src/renderer.cpp` (`apply_film_tone_response`, negative-stage block
  around lines 1545–1660)
- Modify: `cpp_engine/include/dfee/characteristic_curve.hpp` and
  `cpp_engine/src/characteristic_curve.cpp` (`negative_fraction`)
- Test: `cpp_engine/tests/test_core.cpp`

**Interfaces:**
- Consumes: `GrainField::sample`, `GrainField::sample_coarse` (Task 4);
  `MaterialEffectsPlan::grain_granularity`, `grain_on_negative`,
  `grain_underexposure_coarsening`, `grain_layer_correlation` (Task 3).
- Produces:

  ```cpp
  struct NegativeGrain {
      const GrainField* field = nullptr;
      int origin_x = 0, origin_y = 0;          // frame coordinates of pixel (0,0)
      const MaterialEffectsPlan* effects = nullptr;
  };
  [[nodiscard]] Image apply_film_tone_response(const Image&, const FilmResponsePlan&, const NegativeGrain&) const;
  // The two-argument overload forwards with an empty NegativeGrain (byte-identical).
  float negative_fraction(const NegativeCurve& n, float logE);   // 0 at base+fog, 1 at the shoulder's end
  ```

- Algorithm, applied per pixel when `field && effects->grain_on_negative &&
  use_negative_stage`:

  ```
  p      = negative_fraction(neg_curve, log_e);   p_ref = negative_fraction(neg_curve, 0)
  sigma  = G * sqrt(p*(1-p) + 0.02) / sqrt(p_ref*(1-p_ref) + 0.02)
  thin   = smoothstep01(clamp((p_ref - p) / p_ref, 0, 1))
  m      = coarsening * thin                              // coarse mix weight
  for c:  fine_c = field sample c;  shared = mean(fine)
          indep  = (fine_c - shared) * min(1 + 1.5*thin, 2.5)
          n_c    = ((shared + indep) * (1-m) + coarse * m) / sqrt((1-m)^2 + m^2)
          mult_c = (lcurve(display_log_e + sigma*n_c) / lcurve(display_log_e))^2.2
  ```

  Apply `mult_c` to each output channel after the existing chroma-preserving scale and
  crossover (and on the `luma <= 1e-4` branch). It is not weighted by `tone_k`. For a
  monochrome stock, the fine planes are identical, so indep = 0.

- [ ] **Step 1: Write the failing tests.** Use a helper `band_grain(stock, ev, L_target,
  strength, auto_scan)`:
  - render a 512×512 neutral patch at scene value `0.18·2^(ev)·k`, where k places the
    output near `L_target` at EV 0;
  - use a field from `prepare_filmic_grain_field(512, 512, …)` and
    `NegativeGrain{&field, 0, 0, &fx}`;
  - return the OKLab L std, the mean-L shift against a grain-off render, and the a/b std.

  ```cpp
  test_negative_grain_tones:      // spec acceptance targets, portra_400 v5 Auto scan
    peak = max over L in {0.3..0.85} of band_grain(EV 0)
    check(band_grain(0, L 0.20) >= 0.25 * peak && band_grain(0, L 0.30) >= 0.45 * peak, "shadows keep grain");
    check(no adjacent 14-band drop > 0.40 * peak, "no hard cut-off");
    check(|mean shift| < 0.005 && ab_std <= 0.004 at the darkest band (L 0.08), "near black stays black");
  test_negative_grain_exposure:
    check(shadow_grain(EV -2) >= 1.5 * shadow_grain(EV 0), "underexposure: grainier shadows");   // L 0.2-0.4
    check(correlation_length(EV -2 shadows) > correlation_length(EV 0 shadows), "underexposure: coarser");
    check(mid_hi_grain(EV +2) <= 0.8 * mid_hi_grain(EV 0), "overexposure: finer");               // L 0.5-0.85
    check(all finite at EV -3 Fixed scan and EV +3, "clamp extremes finite");
  test_negative_grain_invariants:
    check(|grain(strength 0.44) / grain(strength 1.0) - 1| < 0.10, "tone blend does not dilute grain");
    check(mono stock: r == g == b grain per pixel, "monochrome grain is neutral");
    check(apply_film_tone_response(img, plan) == apply_film_tone_response(img, plan, NegativeGrain{}), "no field = unchanged");
    check(v4 plan with a field: output == no-field output, "v4 ignores negative grain");
  ```

- [ ] **Step 2:** Run. Expected: compile failure, then FAIL on the shadow and exposure
  checks.
- [ ] **Step 3:** Implement `negative_fraction` (based on `negative_floor` and
  `shoulder_start + shoulder_span`) and the per-pixel algorithm.
- [ ] **Step 4:** Run `dfee_tests`.
  - Expected: PASS.
  - If a target misses, tune only the constants named in the algorithm (0.02, 1.5, 2.5,
    the size multiplier from Task 4), at most two tries per target. Then report the miss
    with its numbers rather than reshaping the model.
  - Then run ctest.
- [ ] **Step 5:** Commit: `feat(engine): filmic_v5 grain generated in negative density at the real exposure`.

### Task 6: Wire negative grain into preview and export

**Files:**
- Modify: `cpp_engine/src/session.cpp`:
  - preview tone call near `:3050`;
  - preview grain stage `:3130-3155`;
  - export tone call near `:3888`;
  - export grain stage `:3978-3982`.
- Test: `cpp_engine/tests/test_core.cpp` (origin) plus verification renders.

**Interfaces:**
- Consumes `NegativeGrain` and the tone overload (Task 5), and the field functions (Task 4).
- Under `material_effects.grain_on_negative`:
  - **Preview:** prepare the full-frame field (`preview_cache_->source_width/height`,
    Legacy identity, `grain_seed`), project it to the rendered size, and pass
    `NegativeGrain{&view, 0, 0, &effects}` to the tone stage.
  - **Export:** prepare the field at the image size and pass origin 0.
  - The later display-space grain stage is skipped in both paths.

- [ ] **Step 1: Write the failing test** `test_negative_grain_origin`. Render a 256×256
  region with origin (300, 200) from a 1024×768 field. It must equal the matching crop of
  the full 1024×768 render, within 1e-6.
- [ ] **Step 2:** Run. Expected: FAIL if origin is ignored. (If it passes because Task 5
  already honoured origin, record that and keep the test.)
- [ ] **Step 3:** Wire both paths.
- [ ] **Step 4:** Verify with the harness. `dfee_session_tests` already fails, so it can't
  cover this.

  ```
  python tools/research_storage.py run --output test-outputs/grain-v5-wired-20261207 --limit-mib 400 -- python tools/grain_wedge.py test-outputs/grain-v5-wired-20261207 --stocks portra_400 --evs -2,0,2 --correlated 1
  ```

  Expected:
  - EV −2 shadow grain (L 0.2–0.4) ≥ 1.5× EV 0;
  - EV +2 mid/high grain (L 0.5–0.85) ≤ 0.8×;
  - grain at L 0.20 ≥ 25% of peak;
  - `grain_L_fit1600` ≥ 80% and `grain_L_thumb500` ≥ 40% of 1:1 at the peak band.

  Also render one RAW (`E:/new_raws/P1000486.RW2`) through preview and export with the
  same settings, and check that the fit-scale grain std on a flat crop agrees within 10%.

  Performance: compare the preview's `_film_stage_tone` plus grain stage timings
  (`ScopedStageTimer` metrics in the response) before (the Task 1 commit) and after, on
  the same RAW, median of 5. Expected: no more than 20% slower.
- [ ] **Step 5:** ctest, then commit:
  `feat(engine): preview and export apply filmic_v5 grain in the negative`.

### Task 7: Calibrate the V2 stocks

**Files:**
- Modify: `profiles/stocks/{portra_160,portra_400,portra_800,gold_200,ultramax_400,vision3_250d,cinestill_800t,superia_400,kodachrome_64}.yaml`
  (`grain.granularity`, `grain.granularity_source`)
- Modify: `cpp_engine/src/solver.cpp` (`kGranularityPerStrength`)
- Test: `cpp_engine/tests/test_core.cpp` (ordering)

**Interfaces:**
- Consumes the Task 1 baseline JSON and `tools/grain_wedge.py`.

- [ ] **Step 1: Write the failing test** `test_grain_granularity_order`. It checks
  `granularity(vision3_250d) < portra_160 < portra_400 < portra_800 < cinestill_800t`, and
  that every V2 stock has `grain.granularity_source` set. Expected: FAIL (keys missing).
- [ ] **Step 2:** For each stock:
  - look up datasheet diffuse RMS granularity or Print Grain Index (Kodak and Fuji
    technical data);
  - record the value and its source in `granularity_source`, or record "not published";
  - choose G so the EV 0 peak `grain_L_fit1600` is within ±15% of the Task 1 baseline;
  - keep the datasheet ordering.

  Set `kGranularityPerStrength` to the median of G / `grain.strength` over the 9 stocks.
- [ ] **Step 3:** Run the harness for the 9 stocks at EV 0. Expected: every stock is within
  ±15% of the baseline peak. Then run `dfee_tests` (PASS) and ctest.
- [ ] **Step 4:** Commit: `feat(profiles): calibrated negative granularity for the V2 stocks`.

### Task 8: Desktop controls

**Files:**
- Modify: `desktop/qml/v2/inspector/FlTextureTab.qml` (remove `grainModelSegmented`; three
  sliders)
- Modify: `desktop/src/EngineController.cpp`:
  - defaults near `:156-160`;
  - ranges near `:472-474`;
  - `grainLight` near `:742`;
  - auto toggling near `:847` and `:930`;
  - the request near `:1164`;
  - the resolve path near `:1410`.
- Modify: `desktop/src/RenderWorker.cpp` (pass the new fields)
- Modify: `desktop/tests/ui/v2_grain_controls.script` and any other script that drives
  `grain_strength`/`grain_model`
- Test: `desktop/tests/` (a C++ unit test for defaults and migration if one exists there;
  otherwise the UI script)

**Interfaces:**
- Consumes the Task 2 request fields.
- Control keys:
  - `grain_amount_rel` (0–200, neutral 100);
  - `grain_size_rel` (0–200, neutral 100);
  - `grain_character` (0–100, neutral 50).

  Each defaults to −1 (auto). Turning "Match film speed" off sets them to 100/100/50
  directly; no engine round-trip is needed. Turning it on sets them to −1.
- New edits never write `grain_strength`, `grain_size`, `grain_roughness` or `grain_model`.
  Stored legacy keys pass through to the engine (Task 2 migrates them). When a user moves a
  new slider on an old edit, the three legacy keys are reset to −1.

- [ ] **Step 1:** Write or extend a test in `desktop/tests` that asserts:
  - the default `grain_amount_rel == -1`;
  - turning auto off yields 100/100/50;
  - setting `grain_amount_rel` on a control map that holds legacy `grain_strength` 0.6
    resets `grain_strength` to −1.

  Run it. Expected: FAIL.
- [ ] **Step 2:** Implement. The slider labels and tooltips are exactly those in Global
  Constraints.
- [ ] **Step 3:** Build the desktop Release and run the desktop tests and
  `v2_grain_controls.script`, following [[ui-scripts-need-harness]]. Expected: PASS.
- [ ] **Step 4:** Commit: `feat(desktop): grain controls relative to the film; one grain model`.

### Task 9: Review gate and docs

**Files:**
- Modify: `docs/superpowers/specs/2026-12-07-grain-engine-rebuild-design.md` (Result
  section)

- [ ] **Step 1:** Render review sheets:
  - the wedge for 9 stocks;
  - `P1000486.RW2` (portrait) and `P1031566.RW2` (night) at EV −2, 0 and +2, with crops at
    fit and 1:1, old (v4) against new (v5).

  Output to `test-outputs/grain-review-20261207/`.
- [ ] **Step 2:** Write the Result section: measured targets against the spec, misses, and
  calls made.
- [ ] **Step 3:** Rebuild engine and desktop Release; final ctest.
- [ ] **Step 4:** Commit the docs. Present the sheets to the user. Removing the old grain
  waits for the `filmic_v5` default switch (spec Rollout §4) and is not part of this plan.
