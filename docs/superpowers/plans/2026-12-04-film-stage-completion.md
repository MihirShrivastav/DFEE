# Film Stage Completion (Develop & Scan, Phase 1) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make each stock's fixed character respond fully on `filmic_v4`. Per-channel characteristic-curve divergence (curve crossover) renders and is scaled by Crossover, and a new Light character control lets the film keep the colour of the shooting light, using the RAW's camera neutral.

**Architecture:** A pure per-channel ratio function, added to `characteristic_curve.cpp`, is applied inside the existing brightness-only curve path in `renderer.cpp`. It preserves luminance, so only colour diverges. A new `light_character.cpp` turns the scene's colour temperature and tint, together with the stock's design illuminant, into an OKLab a/b cast. That cast is applied in the existing pre-film temp/tint block of `session.cpp`. The scene temperature comes from the DCP developer's existing neutral-to-xy code and travels in `NativeRawMetadata`.

**Tech Stack:** C++20 engine (`cpp_engine`, CMake + vcpkg, MSVC), Qt 6/QML desktop (`desktop`), YAML stock profiles.

**Spec:** [docs/superpowers/specs/2026-12-04-develop-and-scan-design.md](../specs/2026-12-04-develop-and-scan-design.md), section "Design § 1. Film stage completion".

## Global Constraints

- Desktop pipeline: `filmic_v4` + scene analysis v2. Do not change `parity_v1`, `filmic_v2` or `filmic_v3` output.
- Identity: with `channel_gamma_mult = [1,1,1]` and `light_character = 0`, renders must be **pixel-identical** to the current build.
- Crossover stays key `crossover`, range 0-200, where 100 means the stock's authored amount. It now scales `channel_gamma_mult` divergence as well as the Lab casts.
- Light character: key `light_character`, range 0-100, default **0** for every edit in this phase. The stock-authored default for new edits is phase 3.
- Light character is RAW-only (`input_kind == "developed_raw"` with a known scene CCT). For TIFF it has no effect, and the UI disables it with the reason "Needs the RAW's recorded white balance".
- `adaptation.design_illuminant_k`: default 5500, valid range 2000-10000; 3200 for `cinestill_800t` and `vision3_500t`.
- The UI never claims to infer the light's spectrum; wording refers to "the recorded white balance".
- Engine tests use the throwing `require` and `require_close` helpers (bare `assert` is compiled out in Release). Build and test in **Release**.
- Work on a new branch off the current one. Stage only the files each task names, because the working tree already holds unrelated uncommitted changes. Commit messages carry **no** Co-Authored-By lines.
- Do not run RAW render or export scripts without the user's go-ahead. Visual review in Task 6 is the user's step.

Build and test commands used throughout:

```bash
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_tests dfee_session_tests dfee_scene_linear_tests
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release -R "dfee_tests|dfee_session_tests|dfee_analysis_session_tests|dfee_scene_linear_tests" --output-on-failure
cmake --build desktop/out/build --config Release
ctest --test-dir desktop/out/build -C Release --output-on-failure
```

## Review Focus

1. **Deep shadows and near-black pixels**: the per-channel ratio must not blow up where the curve output approaches 0. Expect a ratio clamped to [0.5, 2.0], with no NaN or Inf (test in Task 1).
2. **Values above 1.0 (RAW headroom)**: divergence must stay finite and continuous for logE up to +12 (test in Task 1).
3. **TIFF input and the light control**: a non-zero `light_character` on a TIFF must leave output unchanged (test in Task 4).
4. **Extreme or garbage camera neutrals** (CCT outside 2000-12000 K, NaN): the light cast must be 0 rather than a wild colour (test in Task 3 and Task 4).
5. **Crossover at 0 with an authored divergence**: the image must be exactly the identity, with channels unified (test in Task 2).

---

### Task 1: Per-channel curve divergence in the `filmic_v4` tone path

**Files:**
- Modify: `cpp_engine/include/dfee/characteristic_curve.hpp`, `cpp_engine/src/characteristic_curve.cpp`
- Modify: `cpp_engine/src/renderer.cpp:1549-1583` (the characteristic-curve pixel loop)
- Test: `cpp_engine/tests/test_core.cpp` (add tests and call them from `main` next to `test_curve_render()`)

**Interfaces:**
- Produces: `std::array<float, 3> crossover_channel_ratio(const CharacteristicCurve& c, const std::array<float, 3>& gamma_mult, float logE);` in namespace `dfee`. It returns linear-light multipliers whose Rec.709 luminance-weighted sum is exactly 1.
- Consumes: the existing `curve_eval`, `scene_logE` and `FilmResponsePlan::curve_gamma_mult`.

- [ ] **Step 1: Write the failing tests** `test_crossover_ratio_identity`, `test_crossover_ratio_luminance_preserving` and `test_crossover_ratio_direction_and_bounds`:

```cpp
// identity: gamma_mult {1,1,1} -> {1,1,1} exactly, for logE in {-10,-3,0,3,10}
// mid-grey pivot: any gamma_mult, logE=0 -> each ratio within 1e-3 of 1
// luminance: for gamma_mult {1.05,1.0,0.95}, logE in [-12,12] step 0.5:
//   0.2126*r[0] + 0.7152*r[1] + 0.0722*r[2] within 1e-5 of 1
// direction: gamma_mult {1.05,1,0.95}: logE=+3 -> r[0] > 1 and r[2] < 1 (warm highlights);
//            logE=-3 -> r[0] < 1 and r[2] > 1 (cool shadows)
// bounds: logE in {-16,-12,+12}, every ratio finite and within [0.5, 2.0]
```

- [ ] **Step 2: Run the tests to verify they fail.** Build `dfee_tests`; expected: a compile error, "crossover_channel_ratio is not a member of dfee".

- [ ] **Step 3: Implement `crossover_channel_ratio` in `characteristic_curve.cpp`.** For each channel, evaluate `curve_eval` on a copy of `c` with `gamma *= gamma_mult[i]`, and compare it with the base curve in linear light. Then normalise so luminance is unchanged:

```cpp
const float base = std::pow(std::max(curve_eval(c, logE), 1e-4f), 2.2f);
for i: raw[i] = std::clamp(std::pow(std::max(curve_eval(ci, logE), 1e-4f), 2.2f) / base, 0.5f, 2.0f);
const float y = 0.2126f*raw[0] + 0.7152f*raw[1] + 0.0722f*raw[2];
return {raw[0]/y, raw[1]/y, raw[2]/y};   // early-return {1,1,1} when gamma_mult == {1,1,1}
```

  Check first that `curve_eval` pivots its gamma at logE = 0 (mid grey). If it doesn't, evaluate relative to `curve_eval(c, 0)` so that the mid-grey pivot test holds.

- [ ] **Step 4: Apply the ratio in the renderer loop.** At `renderer.cpp` ~1573, after computing `sgain`: skip the call entirely when `curve_gamma_mult == {1,1,1}` (this keeps the identity byte-exact). Otherwise compute `ratio = crossover_channel_ratio(cc, response.curve_gamma_mult, log_e)`, blend it toward 1 with `effective_tone_k` (`r_i = 1 + (ratio_i - 1) * effective_tone_k`), and multiply each output channel by `r_i`. Precompute a ratio LUT over the existing `kL` logE grid next to `luma_lut`, so the hot loop stays on interpolation.

- [ ] **Step 5: Run the tests.** Run `dfee_tests`, `dfee_session_tests` and `dfee_analysis_session_tests`. Expected: the new tests PASS, and all existing tests and goldens PASS unchanged (every stock currently has `[1,1,1]`).

- [ ] **Step 6: Commit.** `git add cpp_engine/include/dfee/characteristic_curve.hpp cpp_engine/src/characteristic_curve.cpp cpp_engine/src/renderer.cpp cpp_engine/tests/test_core.cpp`, with the message `feat(engine): render per-channel characteristic curve crossover on filmic_v4`.

### Task 2: Crossover scales the curve divergence

**Files:**
- Modify: `cpp_engine/src/solver.cpp:728-729`
- Test: `cpp_engine/tests/test_core.cpp`

**Interfaces:**
- Consumes: the existing `scale_mult` lambda (`solver.cpp:634`), which is already scaled by `crossover_scale`.
- Produces: `plan.film_response.curve_gamma_mult` equal to `1 + (authored - 1) * crossover/100`.

- [ ] **Step 1: Write the failing test** `test_crossover_scales_curve_gamma_mult`. Solve a v4 plan for a stock profile built in the test with `characteristic_curve.gamma = 1.1` and `channel_gamma_mult = {1.04, 1.0, 0.96}`. Check the result with crossover set to each of three values:

```cpp
// crossover 100 -> {1.04, 1.00, 0.96}
// crossover 0   -> {1.00, 1.00, 1.00} exactly
// crossover 200 -> {1.08, 1.00, 0.92} (each within 1e-6)
```

- [ ] **Step 2: Run it to verify it fails.** Expected: FAIL at crossover 0, because the plan currently copies the authored value unscaled.

- [ ] **Step 3: Implement.** Wrap the existing `get_array3(... "characteristic_curve.channel_gamma_mult" ...)` with `scale_mult(...)`. Move the lambda's definition above line 703 if needed, without changing its behaviour.

- [ ] **Step 4: Run the tests.** Same ctest command. Expected: all PASS.

- [ ] **Step 5: Commit** the solver and test files, with the message `feat(engine): crossover control scales characteristic curve divergence`.

### Task 3: Scene light temperature from the RAW camera neutral

**Files:**
- Modify: `cpp_engine/include/dfee/dcp_developer.hpp` (add `TemperatureTint` and a declaration; add fields to `DevelopedRaw`)
- Modify: `cpp_engine/src/dcp_developer.cpp:107-127` (generalise Robertson's method to also return tint) and `develop_raw_file` (fill the new fields)
- Modify: `cpp_engine/include/dfee/bridge_types.hpp:52+` (`NativeRawMetadata`) and `cpp_engine/src/raw_decode.cpp:464-466`
- Test: `cpp_engine/tests/test_scene_linear.cpp`

**Interfaces:**
- Produces, in namespace `dfee::dcp`: `struct TemperatureTint { double temperature_k; double tint; };` and `TemperatureTint xy_to_temperature_tint(double x, double y);`. Tint follows `dng_temperature` (Adobe DNG SDK): the perpendicular uv offset × −3000, with positive meaning magenta.
- Produces: `DevelopedRaw::scene_cct_k` and `DevelopedRaw::scene_tint` (both `float`, 0 when unknown), and `NativeRawMetadata::scene_cct_k` and `NativeRawMetadata::scene_tint` (both `float`, default 0).
- The existing `double xy_to_temperature(const XY&)` keeps its behaviour and delegates to the new function.

- [ ] **Step 1: Write the failing tests** `test_xy_to_temperature_tint_reference_points` and `test_xy_to_temperature_tint_rejects_garbage`:

```cpp
// D65 (0.3127, 0.3290): temperature within 50 K of 6504, |tint| < 3
// Illuminant A (0.4476, 0.4074): temperature within 40 K of 2856, |tint| < 3
// D50 (0.3457, 0.3585): temperature within 50 K of 5003
// garbage: NaN x -> returns {0, 0}
```

- [ ] **Step 2: Run them to verify they fail.** Build `dfee_scene_linear_tests`. Expected: a compile error (unknown symbol).

- [ ] **Step 3: Implement `xy_to_temperature_tint`.** Extend the existing Robertson loop to keep the interpolated perpendicular offset (as `dng_temperature::Set_xy_coord` does) and return `{temperature, offset * -3000}`. Non-finite input returns `{0,0}`. In `develop_raw_file`, call `neutral_to_xy(spec, raw.neutral)`, convert the result, and store it only if the temperature is in [2000, 12000]; otherwise store 0/0. In `raw_decode.cpp`, copy both values into `md` next to `md.developer_profile`.

- [ ] **Step 4: Run the tests.** Same ctest command, plus `dfee_scene_linear_tests`. Expected: all PASS.

- [ ] **Step 5: Commit** the five files, with the message `feat(raw): report scene colour temperature and tint from camera neutral`.

### Task 4: Light character cast before the film stage

**Files:**
- Create: `cpp_engine/include/dfee/light_character.hpp`, `cpp_engine/src/light_character.cpp`. Add the source to the engine library list in `cpp_engine/CMakeLists.txt`.
- Modify: `cpp_engine/src/profile.cpp:230` (allow-list `adaptation.design_illuminant_k` and validate its 2000-10000 range, following the neighbouring keys)
- Modify: `cpp_engine/include/dfee/bridge_types.hpp` (`NativePreviewRenderRequest::light_character`, `float`, default 0), `cpp_engine/include/dfee/solver.hpp` (`FilmResponsePlan::light_cast_ab`, `std::array<float,2>`, default {0,0})
- Modify: `cpp_engine/src/session.cpp`. At both `apply_rendered_input_adjustments(...)` call sites (~2927 and ~3704), set `render_plan.film_response.light_cast_ab` from the decoded metadata in scope there and the stock's `design_illuminant_k`. In `apply_pre_film_preview_sliders` (~1395), add the cast inside the existing temp/tint OKLab block, entering it whenever the cast is non-zero.
- Modify: `cpp_engine/bindings/python/dfee_native_module.cpp:269` area and `dfee_native_bridge.py` (pass `light_character` through, default 0)
- Test: `cpp_engine/tests/test_core.cpp`, `cpp_engine/tests/test_session.cpp`

**Interfaces:**
- Produces: `std::array<float, 2> light_character_cast(float scene_cct_k, float scene_tint, float design_illuminant_k, float strength_0_100);` in namespace `dfee`. It returns an OKLab {a, b} offset. Constants (starting values, tuned in Task 6): `kLightB = 0.0003f` per mired, `kLightA = 0.0004f` per 10 tint units.
  - `dmired = 1e6/scene_cct_k - 1e6/design_illuminant_k` (positive means warmer light)
  - `b = kLightB * dmired * s`, where `s = strength/100`
  - `a = kLightA * (scene_tint / 10) * s`
  - Return {0,0} when `scene_cct_k` is outside [2000, 12000], a value is non-finite, or `s <= 0`.

- [ ] **Step 1: Write the failing tests:**

```cpp
// test_light_character_cast_identity: scene 5500 / design 5500 / strength 100 -> {0,0};
//   scene 2900 / design 5500 / strength 0 -> {0,0}
// test_light_character_cast_tungsten_on_daylight: scene 2900, design 5500, strength 100:
//   b within 1e-5 of 0.0003*(1e6/2900 - 1e6/5500) (~0.0489), b > 0; at strength 50, b is half that
// test_light_character_cast_daylight_on_tungsten_stock: scene 5500, design 3200 -> b < 0 (cool)
// test_light_character_cast_rejects_garbage: cct 0, 50000, NaN -> {0,0}
// test_profile_design_illuminant_range (test_core): profile YAML with 1500 -> load error; 5500 -> loads
// test_light_character_tiff_is_noop (test_session): rendered/TIFF input, light_character=100,
//   output pixel-identical to light_character=0
// test_light_character_zero_is_identity (test_session): developed_raw metadata with cct 2900,
//   light_character=0 -> pixel-identical to the current output
```

- [ ] **Step 2: Run them to verify they fail.** Expected: compile errors (unknown symbols and fields).

- [ ] **Step 3: Implement `light_character_cast`, the profile key and the session wiring as listed in Files.** In session, the cast is non-zero only when `metadata.input_kind == "developed_raw"` and `metadata.scene_cct_k > 0`. Read `design_illuminant_k` with `get_numeric(..., "adaptation.design_illuminant_k", 5500.0F)`.

- [ ] **Step 4: Run the full engine ctest command.** Expected: all PASS; existing goldens are unchanged.

- [ ] **Step 5: Commit** all of the files above, with the message `feat(engine): light character cast from recorded white balance`.

### Task 5: Light character control on the desktop

**Files:**
- Modify: `desktop/src/EngineController.h/.cpp`:
  - defaults `{"light_character", 0.0}` (~line 166) and range `{0.0, 100.0}` (~410);
  - add it to the colour/film control key lists at ~623/633 in the same group as `temp` and `tint`;
  - `request.light_character = f("light_character")` (~1037) and the label "Light character" (~1453);
  - new `Q_PROPERTY(bool sceneLightKnown READ sceneLightKnown NOTIFY imageInfoChanged)`, true when the current image's metadata has `input_kind == "developed_raw"` and `scene_cct_k > 0`. Use the existing image-info change signal if it already has a different name.
- Modify: `desktop/qml/v2/inspector/FlExposureSection.qml`. Below the Film exposure slider, add `FlFilmSlider { controlKey: "light_character"; label: "Light character"; from: 0; to: 100; stepSize: 1; decimals: 0; enabled: engine.sceneLightKnown }` with tip: "How much of the shooting light's colour the film keeps, from the RAW's recorded white balance. 0 matches a lab-neutral scan." When disabled, show the tip "Needs the RAW's recorded white balance".
- Test: `desktop/tests/edit_store_test.cpp` (the key round-trips through store and history), and `desktop/tests/ui/v2_groups.script` (the slider exists in the Exposure group; section reset returns it to 0).

**Interfaces:**
- Consumes: `NativePreviewRenderRequest::light_character` and `NativeRawMetadata::scene_cct_k` (Tasks 3 and 4).

- [ ] **Step 1: Write the failing tests.** An edit-store test sets `light_character` to 40, saves, reloads and asserts 40, and asserts that an older edit without the key reads 0. The UI script finds `light_character` in the Exposure section and checks that reset restores 0.
- [ ] **Step 2: Run them to verify they fail.** Run `ctest --test-dir desktop/out/build -C Release --output-on-failure`; expected: the new assertions FAIL.
- [ ] **Step 3: Implement** the controller and QML changes listed in Files.
- [ ] **Step 4: Rebuild Release and run the desktop ctest.** Expected: all PASS.
- [ ] **Step 5: Commit** the controller, QML and test files, with the message `feat(desktop): Light character control in Exposure`.

### Task 6: Author curve divergence and design illuminants for the v2 stocks

**Files:**
- Modify: `profiles/stocks/{portra_160,portra_800,gold_200,superia_400,cinestill_800t,kodachrome_64}.yaml` (`characteristic_curve.channel_gamma_mult`, each with a one-line rationale comment)
- Modify: `profiles/stocks/{cinestill_800t,vision3_500t}.yaml` (`adaptation.design_illuminant_k: 3200`)
- Test: `cpp_engine/tests/test_core.cpp`

Starting values (R, G, B). R above 1 and B below 1 give warm highlights and cool shadows. These are authored starting points to review, not measurements. The stocks' existing Lab crossover casts stay, so watch for doubling.

| Stock | `channel_gamma_mult` | Intent |
|---|---|---|
| portra_160 | [1.02, 1.00, 0.97] | subtlest warm-high/cool-shadow split |
| portra_800 | [1.03, 1.00, 0.96] | a touch more than 160 |
| gold_200 | [1.04, 1.00, 0.95] | warm, golden highlights |
| superia_400 | [1.00, 0.97, 1.02] | green-leaning shadows, cooler highlights (Fuji) |
| cinestill_800t | [1.05, 1.00, 0.95] | teal shadows, warm-orange highlights |
| kodachrome_64 | [1.03, 1.00, 0.97] | moderate warm highlights, cool shadows |

- [ ] **Step 1: Write the failing test** `test_v2_stock_crossover_direction`. Load each of the six real profiles from `profiles/stocks` and evaluate `crossover_channel_ratio` at logE = ±3. Assert the intended sign: for all except Superia, red is above 1 at +3 and blue is above 1 at −3; for Superia, green is above 1 at −3. Also assert that `design_illuminant_k` is 3200 for CineStill 800T and Vision3 500T, and 5500 by default for the others.
- [ ] **Step 2: Run it to verify it fails.** Expected: FAIL, because the profiles are still [1,1,1].
- [ ] **Step 3: Author the YAML values** from the table.
- [ ] **Step 4: Run the full engine ctest.** Expected: the new test PASSES. Goldens that use these six stocks may now differ. **Do not rebaseline automatically.** List which goldens changed and by how much (mean and p95), and stop.
- [ ] **Step 5: User review gate.** Ask the user to compare, in the desktop app, each stock at Crossover 0, 100 and 200 on their own RAWs, and Light character 0 vs 100 on a tungsten and an overcast RAW. Adjust the values and the `kLightB`/`kLightA` constants from their feedback. Rebaseline only the goldens they approve.
- [ ] **Step 6: Commit** the six or eight YAML files, the test file and any approved golden updates, with the message `feat(stocks): author curve crossover and design illuminants for v2 stocks`.
