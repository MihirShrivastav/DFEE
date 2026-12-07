# Film Bloom (Exposure-Space Spill) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace the display-space Glow and the stock post-tone bloom under `filmic_v5`. The
replacement is an energy-conserving spill of linear scene exposure, before the film curve,
with a two-exponential kernel, driven by the Glow slider (0–100, absolute).

**Architecture:**
- A new free function, `apply_film_spill`, in its own engine file. It convolves linear
  RGB with a normalised kernel and mixes `(1−w)·E + w·K*E`.
- The kernel has a short exponential component and a long one, in frame-relative units.
  Each exponential is approximated by a fixed Gaussian mixture, and the long component
  is blurred on a proxy.
- Session calls it on the pre-film buffer, right after `apply_pre_film_preview_sliders`,
  at the three call sites, when the pipeline is `filmic_v5` and Glow > 0. The post-tone
  stock bloom and the display Glow are skipped under v5.

**Tech Stack:** C++20, OpenCV (`cv::GaussianBlur`, `cv::resize`), the existing
`dfee_tests` (`check()`), Qt/QML desktop, and Python harness probes.

**Spec:** `docs/superpowers/specs/2026-12-07-film-bloom-design.md`

## Global Constraints

- **Scope:** `filmic_v5` only. filmic_v4 output is byte-identical.
- **Kernel normalisation:** K is normalised to 1. Effective weight w ≤ 0.45 at Glow 100,
  and w = 0 at Glow 0 (the stage is skipped).
- **Spread:** the long component spread goes from 1× to 2.5× its base scale across Glow.
  All scales are fractions of the image's short edge.
- **No per-stock fields.** The Halation Off/Low/High control does not affect spill under v5.
- **Latency:** the stage costs ≤ 30 ms on the ~1024 px preview and ≤ 10% of export time.
- **Tests:** engine tests use the throwing `check()`, never `assert`. Goldens are never
  rebaselined; drift is reported.
- **Process:** rebuild Release (engine and desktop) after changes. Run research producers
  through `python tools/research_storage.py run --output test-outputs/<new> --limit-mib ≤400 -- …`.
- **Commits:** on `film-stage-completion`, with no Co-Authored-By line. Never commit
  `docs/film-look-development/stock-character-axes-v1.md`, `.playwright-mcp/`,
  `0005_A.aDil_The-Kodachrome-Project.jpg` or `test-outputs/`.
- **Tooltip** (exact): "Spreads light from bright areas into their surroundings, as film does."

## Review Focus

1. **Tiny or odd frames:** a frame smaller than the proxy, a 1×N strip, or a 1-channel
   image. Expected: no crash. Spill degrades to the full-res path, or the image is
   returned unchanged for non-RGB. Pinned in Task 1, `test_film_spill_small_and_mono`.
2. **Negative or NaN pixels** in the pre-film buffer (black subtraction can produce
   them). Expected: the output is finite, and negatives are not amplified. Pinned in
   Task 1, `test_film_spill_finite`.
3. **Preview crop or zoom renders:** the spill scale must follow the *frame*, not the
   crop, or the spill changes size when zooming. Expected: the scale comes from the full
   frame's short edge when the session renders a sub-region. Task 2 checks whether
   preview renders crops. If they do, the frame short edge is passed in explicitly and a
   test pins it.
4. **Monochrome stocks:** spill runs before panchromatic conversion. Expected: it is
   applied the same way, with no colour artefacts. Covered by the Task 4 render of a mono
   stock.
5. **Glow changed on a project saved under v4:** v4 keeps the old display glow.
   Expected: the same saved value renders the old effect under v4 and the spill under v5,
   with no migration. Covered by the Task 2 byte-identity check.

---

### Task 1: The spill stage and its stage tests

**Files:**
- Create: `cpp_engine/include/dfee/film_spill.hpp`
- Create: `cpp_engine/src/film_spill.cpp`
- Modify: `cpp_engine/CMakeLists.txt`, to add `src/film_spill.cpp` next to `src/renderer.cpp` (line 48)
- Test: `cpp_engine/tests/test_core.cpp`, with new `test_film_spill_*` functions registered in `main()`

**Interfaces:**
- Produces:
  ```cpp
  namespace dfee {
  struct FilmSpillParams {
      float weight = 0.0F;        // w, 0..0.45
      float short_scale = 0.0F;   // exponential decay length, fraction of short edge
      float long_scale = 0.0F;    // fraction of short edge
      float long_share = 0.0F;    // share of K in the long component, 0..1
  };
  FilmSpillParams film_spill_params(float glow);   // glow 0..100, clamped
  // frame_short_edge <= 0 means use min(width, height) of rgb_linear.
  Image apply_film_spill(const Image& rgb_linear, const FilmSpillParams& params, int frame_short_edge = 0);
  }
  ```
- Starting values, to be tuned in Task 4 within the caps:
  - `short_scale = 0.002`;
  - `long_scale = 0.008 · (1 + 1.5·g)`;
  - `long_share = 0.15`;
  - `weight = 0.45 · g`, where `g = glow/100`.

**Steps:**

- [ ] **Step 1: Write the failing stage tests.**
  - Add the test helper `float log_display(float e)`, which returns
    `clamp01(0.5 + 0.12·log2(max(e,1e-6)/0.18))`. This is a stand-in log film curve, so
    the tests measure the shape of the spill and not the stock.
  - Add `edge_excess(...)`: a row profile of `(out − in)` in linear exposure.
  - Use synthetic images 1500×1000 (short edge 1000), background 0.02, mid-grey 0.18.

  The tests:
  - `test_film_spill_energy`: random-ish scene with +5 EV patches. For Glow 50 and 100,
    `|mean(out) − mean(in)| / mean(in) ≤ 0.005`, per channel.
  - `test_film_spill_grows_with_exposure`: panels at 0.18·2^{1,3,5}. At Glow 50, the
    distance where `log_display(out) > log_display(0.02) + 0.03` is strictly increasing.
  - `test_film_spill_far_black`: a +5 EV square 20 px wide. At 50 px from its edge,
    ΔL (via `log_display`) ≤ 0.01 at Glow 50 and ≤ 0.03 at Glow 100.
  - `test_film_spill_keeps_hue`: red source (0.18·8, 0.02, 0.02) and blue source
    (0.02, 0.02, 0.18·8). The spill excess at 10 px has its largest channel equal to the
    source's dominant channel, and the OKLab hue of `(0.02 + excess)` is within 15° of
    the source hue. Use `rgb_to_oklab_pixel`, the existing helper; expose it if it is
    not public.
  - `test_film_spill_thin_bar`: two 0.18·16 panels with a 5 px gap at 0.02. At Glow 50,
    the gap centre has `log_display < 0.35`, and the width below `log_display(0.18)` is
    smaller than before.
  - `test_film_spill_exponential_shape`: a half-plane edge at 0.18·32, Glow 50.
    - Fit the slope of `ln(excess)` vs distance over `[4·short, 1.5·long]` px, and
      separately over `[1.5·long, 3·long]` px.
    - `slope_far / slope_near ≤ 1.2`. The tail is not steeper, so there is no Gaussian
      shoulder.
    - Both segments have R² ≥ 0.98.
    - A 600 px panel's interior more than 50 px from its edge changes by ≤ 0.5%.
  - `test_film_spill_rejects_gaussian_glow`: feed the same metric an analytic additive
    Gaussian ESF excess, `0.5·erfc(x/(σ√2))`, with σ = 200 (today's Glow wide σ ≈ short/5).
    It must fail the slope-ratio check (> 1.2). Additivity fails energy trivially; assert
    it with a 3-line additive example.
  - `test_film_spill_core_loss`: a 3 px specular at 0.18·64. At Glow 100 its centre keeps
    ≥ 55% of its exposure.
  - `test_film_spill_small_and_mono`:
    - 8×8, 1×300 and 2000×3 images do not throw, and their energy is within 0.5%.
    - A 1-channel image is returned unchanged.
    - Glow 0 returns the input byte-identical.
  - `test_film_spill_finite`: an input with −0.01 and NaN pixels. The output is finite
    everywhere, and outputs from negative inputs are ≥ the input's minimum.

- [ ] **Step 2: Run the tests and see them fail.**
  - Run: `cmake --build out/build/windows-msvc-vcpkg --config Release --target dfee_tests`
  - Expected: a compile error, because `dfee/film_spill.hpp` is not found.

- [ ] **Step 3: Implement `film_spill_params` and `apply_film_spill` in `src/film_spill.cpp`.**
  - **Gaussian mixture.** Each 2D radial exponential `exp(−r/λ)` is approximated by a
    fixed mixture: 4 Gaussians with σ = λ·{0.6, 1.5, 3.2, 6.5}. Fit their weights once by
    non-negative least squares on the radial profile (a scratch Python script, results
    committed as constants with a comment naming the fit range 0.25λ…8λ). Normalise the
    weights to 1.
  - **Where each component is blurred.** The short component runs at full resolution;
    skip any Gaussian with σ < 0.5 px. The long component runs on an INTER_AREA proxy
    with short edge `min(512, short)`, then is upsampled with INTER_LINEAR.
  - **Inputs.** Clamp to ≥ 0 and replace NaN with 0 before blurring. The output pixel is
    `(1−w)·E + w·K*E`, using the input's original value where it was negative.
  - **Spread and parallelism.** Spread scales come from `frame_short_edge`. Use
    `parallel_for_rows` for the mix.

- [ ] **Step 4: Run the tests and see them pass.**
  - Run: `out/build/windows-msvc-vcpkg/Release/dfee_tests.exe`
  - Expected: all `test_film_spill_*` pass. The rest of the suite is unchanged.
  - If a threshold cannot be met within the caps by adjusting the starting values,
    ledger a Ruling with the measured numbers. Do not loosen a test silently.

- [ ] **Step 5: Commit.**
  - Message: `feat(engine): exposure-space film spill stage`

### Task 2: Wire the spill into preview and export under filmic_v5

**Files:**
- `cpp_engine/src/session.cpp`, at these sites:
  - the neutral preview, about line 2836;
  - the film preview, about line 2997;
  - the export, about line 3849;
  - the post-bloom calls at about lines 2854, 3234 and 4062.
- `cpp_engine/src/solver.cpp`, about lines 1036–1051.
- Test: `cpp_engine/tests/test_core.cpp`.

**Interfaces:**
- Consumes: `apply_film_spill` and `film_spill_params` from Task 1.
- Produces: `bool spill_on_negative(const NativePreviewRenderRequest&)` in `session.cpp`.
  It returns true when `is_negative_scan_pipeline_impl(request.effect_pipeline_version)`
  holds and `request.bloom > 0`.

**Steps:**

- [ ] **Step 1: Write the failing solver test.**
  - Name: `test_solver_v5_has_no_stock_bloom`.
  - Solve Portra 400 with `controls.negative_stage = true`, and check
    `plan.material_effects.bloom_strength == 0`.
  - With `negative_stage = false`, `bloom_strength > 0` still holds, as before.
  - Run it and see it fail.

- [ ] **Step 2: In `solver.cpp`, set `bloom_strength = 0.0F` when `controls.negative_stage`.**
  Place it after the Off/Low/High and DIFFUSE adjustments, with a one-line comment that
  bloom is replaced by the exposure-space spill under v5. Run the test and see it pass.

- [ ] **Step 3: Call the spill in `session.cpp` at all three sites.**
  - Right after each `apply_pre_film_preview_sliders(...)` call, add
    `if (spill_on_negative(request)) rendered = apply_film_spill(rendered, film_spill_params(request.bloom), frame_short);`
    inside a `ScopedStageTimer` named `p + "_film_stage_spill"`. At the export site it is
    `fullres_prefilm` and the timer is `"export_image_render_stage_spill"`.
  - `frame_short` is the full frame's short edge in the rendered buffer's pixel units.
    Check whether the preview ever renders a crop (Review Focus 3). If it never does,
    pass 0 and note that in the ledger.
  - At the three post-bloom calls, skip `apply_post_bloom_filmic` when
    `is_negative_scan_pipeline_impl(...)` holds. Leave v4 and the older pipelines
    exactly as they are.

- [ ] **Step 4: Build and run ctest.**
  - Run:
    ```
    cmake --build out/build/windows-msvc-vcpkg --config Release
    ctest --test-dir out/build/windows-msvc-vcpkg -C Release
    ```
  - Expected: only the 4 known failures remain (`dfee_scene_input_tests`,
    `dfee_scene_linear_tests`, `dfee_session_tests`, `dfee_spatial_session_tests`).

- [ ] **Step 5: Run the pipeline probe.**
  - Update the scratch `bloom_probe.py`:
    - add Glow 0/25/50/100 under v5;
    - add the same chart under filmic_v4 with Glow 50, rendered by the previous commit's
      harness and by this one (build the old harness first into the scratchpad, or
      compare against the export hash recorded before the change);
    - add preview (jpg) vs export (TIFF) spill distance, normalised by width;
    - print the `_film_stage_spill` timing via `DFEE_PRINT_TIMINGS`.
  - Run it through `research_storage.py` into `test-outputs/bloom-wired-20261207`.
  - Expected:
    - v4 export byte-identical;
    - spill distance monotonic in Glow;
    - preview and export within 10%;
    - the spill stage ≤ 30 ms on preview and ≤ 10% of export time.
  - Note: a synthetic TIFF chart clips at 1.0, so this probe checks wiring, size and
    timing only. The exposure behaviour is covered by the Task 1 stage tests and by the
    Task 4 RAWs.

- [ ] **Step 6: Commit.**
  - Message: `feat(engine): film spill replaces display glow under filmic_v5`

### Task 3: Desktop tooltip

**Files:**
- `desktop/qml/v2/inspector/FlTextureTab.qml` (around line 123)
- the relevant `desktop/tests/ui/*.script` that asserts tooltips, if one exists (grep
  for "soft glow")

**Steps:**

- [ ] **Step 1: Update or add the tooltip assertion and see it fail.** Grep
  `desktop/tests` for "Adds a soft glow". If an assertion exists, change it to the new
  text and run the UI script (see memory: ui-scripts-need-harness). If none exists, add
  no new test, and say so in the ledger.

- [ ] **Step 2: Set the tip to the exact text from Global Constraints.**

- [ ] **Step 3: Rebuild the Release desktop and run desktop tests.**
  - Run them with `PATH="/c/Qt/6.8.3/msvc2022_64/bin:$PATH"`.
  - Expected: green.

- [ ] **Step 4: Commit.**
  - Message: `feat(desktop): Glow tooltip describes film spill`

### Task 4: Tune by eye on RAWs, then user review

**Steps:**

- [ ] **Step 1: Render the review sheets.**
  - Reuse the review-sheet pattern from `scratchpad/grain/review_sheets.py`.
  - Frames: 3 RAW frames (a night street with lamps, a backlit window, and a daylight
    frame with a bright sky edge, chosen from `E:/new_raws` or the frames used before)
    plus one monochrome stock frame.
  - Settings: Glow 0/30/60/100, Portra 400, `filmic_v5`, Auto scan.
  - Output: fit view and 1:1 crops, next to 3 Lomography crops from
    `test-outputs/bloom-lomo-20261207`.
  - Run through `research_storage.py` into `test-outputs/bloom-review-20261207`.

- [ ] **Step 2: Adjust the starting constants.**
  - Adjust `short_scale`, `long_scale`, `long_share` and the Glow→weight curve, within the
    caps, until 30–60 reads as film spill and 100 as a diffusion filter.
  - Re-run the Task 1 tests after every change; they stay green.
  - Commit: `tune(engine): film spill constants`.

- [ ] **Step 3: User review gate.** Show the sheets to the user. Adjust from their
  feedback, with at most two rounds before asking whether to rethink.

### Task 5: Spec result and cleanup

- [ ] **Step 1:** Append a "Result" section to the spec:
  - measured numbers (stage tests, timings, preview/export match, v4 identity);
  - final constants;
  - evidence folder names;
  - any rulings.
- [ ] **Step 2:** Remove the regenerable bulk from `test-outputs/bloom-*`, keeping the
  JSON and sheets, and run `research_storage.py status`.
- [ ] **Step 3:** Commit: `docs(spec): film bloom result`.

### Final: Whole-branch review

A fresh reviewer agent on the most capable model, as the user asked, reviews
`git diff dd275111..HEAD` against the spec and this plan's Review Focus. Then one fix
pass, test-first.
