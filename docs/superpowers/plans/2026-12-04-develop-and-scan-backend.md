# Develop & Scan Backend Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add the Develop & Scan engine stage (Auto scan, Punch, Fade + colour, Highlights, Shadows, Color, Palette, Balance), with edit keys and persistence, and the same results in preview and export.

**Architecture:** A new pure module `develop_scan` takes the linear-RGB film output and returns the scanned image. It works on OKLab L for tone, OKLab chroma for Color and Fade, the existing `film_character` 12-node hue evaluator for Palette, and a uniform OKLab a/b offset for Balance. The solver turns request controls and stock data into a `DevelopScanParams` on the `RenderPlan`. The session estimates the Auto scan baseline on the grain-free film output, then applies the stage after grain and before print, in both the preview path and the export path. The desktop controller carries the new keys, with a stored-edit rule that keeps old edits looking as they did.

**Tech Stack:** C++20 engine (`dfee_core`, OpenCV), Qt 6.8 desktop controller, CMake/ctest, QtTest.

**Spec:** `docs/superpowers/specs/2026-12-04-develop-and-scan-design.md`, Phase 2 ("Develop & Scan backend: the stage, Auto scan, edit keys and persistence, and parity of preview and export"). Looks and all QML belong to Phase 3.

## Global Constraints

- Identity: every new control at neutral (Auto scan off, all sliders 0) must be pixel-identical to the current renderer. The stage is skipped entirely, with no OKLab round trip.
- "True black is preserved by every control except Fade (tested on a neutral ramp). Colour and Palette never shift neutrals. Balance does not change hue relationships. Controls are monotonic, with no folding at extremes."
- "Milky haze anywhere except **Fade**" is a failure.
- Stage order is identical in preview and export: … halation/bloom → [Auto scan estimate on this grain-free image] → grain → **Develop & Scan** → print → post.
- Stock "none" uses the neutral pipeline; Develop & Scan does not run there (like grain and print).
- Monochrome stocks: Color, Palette, Balance, the Auto scan balance and the Fade tint are inert.
- Old edits: "Auto scan defaults **off** for old edits so they render as before." Saved edits keep unknown data.
- Edit keys (UI renames never change keys): `scan_auto` (bool), `scan_punch`, `scan_highlights`, `scan_shadows`, `scan_color`, `scan_palette`, `scan_balance_warmth`, `scan_balance_tint` (−100..100), `scan_fade` (0..100), `scan_fade_color` (`stock` | `neutral` | `warm` | `cool`).
- Engine request defaults are neutral (`scan_auto = false`). The desktop default for `scan_auto` stays **false** in Phase 2, because there is no visible switch until Phase 3 ("Automatic help must be visible and switchable"). Phase 3 flips it to true.
- Commits: never add a Co-Authored-By line. Always rebuild Release. Do not run RAW render or export scripts or UI scripts without asking the user. Never rebaseline goldens.
- Engine tests use the throwing `check(bool, std::string)` style: bare `assert` is compiled out in Release.

## Review Focus

1. Pixels above 1 (halation, bloom) or slightly negative (out of gamut) reach the stage. Output must stay finite and never fold. Task 2 test `test_extreme_inputs_stay_finite`.
2. A flat or near-black frame (all pixels one L) under Auto scan must not divide by zero or blow up. Task 3 test `test_baseline_flat_frame_safe`.
3. A strongly coloured scene (sunset) under Auto scan must not be neutralised. The balance needs real neutrals and is clamped. Task 3 tests `test_baseline_balance_needs_neutrals` and `_clamped`.
4. Preview at proxy size, a cropped preview, and full-resolution export must get the same Auto scan baseline. The baseline is measured on the whole uncropped frame before geometry. Task 5 tests `test_develop_scan_preview_export_parity` and `test_develop_scan_crop_uses_full_frame`.
5. Old saved edits, history steps, copied looks and presets with no scan keys must render as before. Task 6 tests `storedWithoutScanAutoIsOff` and `scanAutoAlwaysStored`.

---

### Task 1: Develop & Scan tone (Punch, Highlights, Shadows, Fade)

**Files:**
- Create: `cpp_engine/include/dfee/develop_scan.hpp`, `cpp_engine/src/develop_scan.cpp`
- Modify: `cpp_engine/include/dfee/tone_controls.hpp`: declare `shadow_toe`; define it in `cpp_engine/src/develop_scan.cpp` (`apply_scene_referred_tone` is defined in `session.cpp`, which should not grow)
- Modify: `cpp_engine/src/renderer.cpp:1547-1565`: build `shadow_lut` from `shadow_toe` (byte-identical)
- Modify: `cpp_engine/CMakeLists.txt`: add `src/develop_scan.cpp` to `dfee_core`; add `dfee_develop_scan_tests` (pattern of `dfee_density_tests`)
- Test: `cpp_engine/tests/test_develop_scan.cpp` (new, with its own throwing `check`)

**Interfaces:**
- Produces:
```cpp
namespace dfee {
// Black-preserving toe shared with the v4 renderer's Shadow Lift: 0 -> 0, knee 0.5 -> 0.5,
// gamma 1 - amount*0.55 below the knee, feathered to identity at the knee. amount in [-1, 1].
[[nodiscard]] float shadow_toe(float y, float amount);

enum class FadeColor { Stock, Neutral, Warm, Cool };
struct DevelopScanParams {
    bool auto_scan = false;
    float punch = 0, highlights = 0, shadows = 0;   // -1..1
    float fade = 0;                                  // 0..1
    float color = 0, palette = 0;                    // -1..1 (palette: -1 golden, +1 cool)
    float balance_warmth = 0, balance_tint = 0;      // -1..1 (+ warm, + magenta)
    std::array<float, 2> fade_tint_ab{0, 0};         // OKLab a,b of the fade base at fade = 1
    std::array<float, 2> light_cast_ab{0, 0};        // from FilmResponsePlan; Auto scan keeps it
    bool monochrome = false;
};
struct ScanBaseline { float black_l = 0, white_l = 1, balance_a = 0, balance_b = 0; };
[[nodiscard]] bool develop_scan_is_identity(const DevelopScanParams& p);   // true => skip the stage
[[nodiscard]] float scan_tone_L(float L, const DevelopScanParams& p, const ScanBaseline& base);
[[nodiscard]] Image apply_develop_scan(const Image& rgb_linear, const DevelopScanParams& p,
                                       const ScanBaseline& base, const LuminanceImage* exposure_proxy);
}
```
- `apply_develop_scan` in this task handles tone only (pass 1: linear → OKLab, L through `scan_tone_L`, back). Task 2 extends the same function.

`scan_tone_L` applies these in order. Constants are starting points for Phase 4 tuning.
1. Levels: `x = (L - black_l) / (white_l - black_l)` (identity for the default baseline).
2. Punch `p`: piecewise power about the pivot `m = 0.56`, with mid slope `g = p >= 0 ? 1 + 0.8p : 1/(1 + 0.8|p|)`. For `x < m`, `m*(x/m)^g`. For `m <= x <= 1`, `1 - (1-m)*((1-x)/(1-m))^g`. Identity above 1.
3. Highlights `h`: `x + (S(x) - x) * smoothstep(0.45, 0.8, x)` on [0, 1], where `S = 1 - (1-x)^(1+0.6h)` when h > 0 (open, soft roll into white) and `S = x^(1+0.6|h|)` when h < 0 (held). Identity above 1.
4. Shadows: `shadow_toe(x, shadows)`.
5. Fade `f`: `0.12f + x*(1 - 0.18f)` (black → 0.12f, white → 1 − 0.06f). This is the only step that lifts black.

- [ ] **Step 1: Write the failing tests** in `test_develop_scan.cpp`:
  - `test_identity_is_exact`: `develop_scan_is_identity(DevelopScanParams{})` is true. `apply_develop_scan` on a 7×5 image whose values include −0.05, 0, 0.18, 1.0 and 3.5 returns pixels equal with `==` to the input.
  - `test_tone_black_and_white_held`: for each of punch, highlights and shadows at ±1 and ±0.5 alone, `scan_tone_L(0) == 0` exactly and `|scan_tone_L(1) - 1| < 1e-6`.
  - `test_tone_monotonic`: each control at −1, −0.5, 0.5 and 1 (fade at 0.5 and 1) is non-decreasing over L = 0..1.2 in steps of 0.001.
  - `test_punch_direction`: punch +1 makes L 0.3 darker and L 0.8 brighter, each by at least 0.02. Punch −1 does the opposite. L 0.56 moves by less than 1e-4.
  - `test_highlights_direction`: open (+1) raises L 0.85 by at least 0.02, and held (−1) lowers it by at least 0.02. L 0.3 moves by less than 0.005. Open keeps every L ≤ 1 at ≤ 1.
  - `test_shadows_is_shared_toe`: for shadows = ±0.7, `scan_tone_L(x) == shadow_toe(x, ±0.7)` over x = 0..1 in steps of 0.01, and `shadow_toe(0, a) == 0`.
  - `test_fade_is_the_only_haze`: fade 1 gives `scan_tone_L(0) == 0.12` and `scan_tone_L(1) == 0.94` (within 1e-6). Fade 0.5 gives 0.06 and 0.97.

- [ ] **Step 2: Run, expect a compile failure** (`develop_scan.hpp` missing).
  Run: `cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_develop_scan_tests`
  Expected: error, `dfee/develop_scan.hpp` not found.

- [ ] **Step 3: Implement** `shadow_toe` (move the renderer's LUT formula into the function; the renderer fills `shadow_lut[i] = clamp01(shadow_toe(i/(kSL-1), sl))`), `develop_scan_is_identity`, `scan_tone_L` and the tone pass of `apply_develop_scan` (use `rgb_to_oklab` and `oklab_to_rgb` from `color_spaces.hpp`; return the input unchanged when identity).

- [ ] **Step 4: Run the new tests and the engine suite.**
  Run: `ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release -R "dfee_develop_scan_tests|^dfee_tests$|dfee_analysis_session_tests" --output-on-failure`
  Expected: all pass. The renderer refactor must leave `dfee_tests` and the analysis session tests green.

- [ ] **Step 5: Commit** `feat(engine): Develop & Scan tone stage with shared black-preserving toe`

### Task 2: Develop & Scan colour (Color, Palette, Balance, Fade colour, monochrome)

**Files:**
- Modify: `cpp_engine/include/dfee/develop_scan.hpp`, `cpp_engine/src/develop_scan.cpp`
- Test: `cpp_engine/tests/test_develop_scan.cpp`

**Interfaces:**
- Consumes: Task 1 types. `CharacterProfile` and `apply_developed_character(img, proxy, profile, 0.0F)` from `film_character.hpp`.
- Produces:
```cpp
[[nodiscard]] std::array<float, 2> resolve_fade_tint(FadeColor color, StockType type,
                                                     const std::optional<std::array<float, 2>>& stock_override);
[[nodiscard]] std::array<double, 12> palette_hue_shifts(float palette);   // degrees per node (h*30°)
```

Pass 1 (OKLab, after tone), skipped entirely when `monochrome`:
1. Auto scan balance: `a -= balance_a; b -= balance_b`.
2. Chroma gain `g = (1 + 0.5*color) * (1 + 0.15*punch)` with neutral protection `w = smoothstep(0.008, 0.04, C)`, giving `C' = C*(1 + (g-1)*w)` at fixed hue.
3. Density: when `color > 0`, `L -= 0.35*max(0, C' - C)`, floored at 0.
4. Fade chroma: `C *= 1 - 0.5*fade*(1 - min(L, 1))`, then `a,b += fade_tint_ab * fade * (1 - min(L, 1))`.

Pass 2: when `palette != 0`, build a `CharacterProfile` whose three zones carry `hue_shift_degrees = palette_hue_shifts(palette)` and nothing else, then call `apply_developed_character(img, *exposure_proxy, profile, 0.0F)`. If `exposure_proxy` is null, throw `std::invalid_argument("Palette needs the exposure proxy")`. Without OpenCV, throw if palette ≠ 0.
- Cool table (degrees at palette = +1, nodes 0°,30°,…,330°): `{-3, -5, -6, -3, +5, +6, +3, 0, +4, +6, +2, 0}`. Golden is the negation. The maximum is 6°, within the spec's "about 8° at most".

Pass 3 (OKLab), skipped when `monochrome`: `b += 0.03*balance_warmth; a += 0.03*balance_tint`.

Fade tint at fade = 1 (OKLab a, b):

| Fade colour | Tint |
|---|---|
| Stock, colour negative | {0.012, 0.030} |
| Stock, colour reversal | {−0.004, −0.012} |
| Neutral | {0, 0} |
| Warm | {0.010, 0.030} |
| Cool | {−0.006, −0.024} |

Monochrome always gets {0, 0}. A stock override replaces only the Stock choice.

- [ ] **Step 1: Write the failing tests:**
  - `test_neutrals_untouched`: on a grey ramp (r = g = b, 0..1), color ±1 and palette ±1 each leave every pixel's OKLab |a|,|b| < 1e-4 and change L by less than 1e-4.
  - `test_color_direction`: on an orange patch (linear {0.6, 0.3, 0.1}), color +1 raises C by at least 15% and lowers L. Color −1 lowers C by at least 15%.
  - `test_palette_direction_and_bound`: palette −1 (golden) moves the OKLab hue of an orange patch up (toward yellow) by 2–7°. Palette +1 moves it down. Across 36 hue-ring patches (C = 0.08), no shift exceeds 8°.
  - `test_balance_uniform`: with balance_warmth 0.5 and tint −0.3, two different patches get the same Δa and Δb (within 1e-4), equal to {−0.009, 0.015}.
  - `test_monochrome_ignores_colour`: with monochrome true and color, palette, balance and auto balance all set, the output equals the tone-only output exactly.
  - `test_fade_tint_resolution`: every table value above, and the override.
  - `test_extreme_inputs_stay_finite` (Review Focus 1): every control at its extreme (fade 1, palette ±1) on values in [−0.05, 4.0] gives finite output, and pixels with input L ≤ 1.2 keep their L order along a ramp.

- [ ] **Step 2: Run, expect failure** (`resolve_fade_tint` undeclared).
- [ ] **Step 3: Implement the three passes, `resolve_fade_tint` and `palette_hue_shifts`.**
- [ ] **Step 4: Run** `ctest … -R dfee_develop_scan_tests --output-on-failure`. Expected: pass.
- [ ] **Step 5: Commit** `feat(engine): Develop & Scan colour, palette, balance and fade colour`

### Task 3: Auto scan baseline estimator

**Files:**
- Modify: `cpp_engine/include/dfee/develop_scan.hpp`, `cpp_engine/src/develop_scan.cpp`
- Test: `cpp_engine/tests/test_develop_scan.cpp`

**Interfaces:**
- Produces: `[[nodiscard]] ScanBaseline estimate_scan_baseline(const Image& film_rgb_linear, const DevelopScanParams& p);` It returns `ScanBaseline{}` when `!p.auto_scan`.

Algorithm (the spec leaves it to the builder; these are the decisions):
- OKLab L histogram, 4096 bins over [0, 1.5] (values clamped into range), over every pixel.
- Take P0.1% and P99.9%. Then `black_l = 0.35*clamp(P0.1, 0, 0.15)` and `white_l = 1 - 0.35*clamp(1 - P99.9, 0, 0.15)`. Auto strength is 0.35, a designer's call in the spec.
- Balance: mean a and b over pixels with 0.35 ≤ L ≤ 0.75 and C < 0.03.
  - If fewer than 0.5% of pixels qualify, the balance is 0.
  - Otherwise `balance = mean − light_cast_ab`, so a deliberate Light character survives, with each component clamped to ±0.02.
  - Monochrome always gets 0.

- [ ] **Step 1: Write the failing tests:**
  - `test_baseline_off_is_identity`: auto_scan false returns {0, 1, 0, 0}.
  - `test_baseline_levels_partial`: an image whose L runs evenly 0.10..0.80 gives black_l = 0.035 ± 0.005 and white_l = 0.9475 ± 0.005.
  - `test_baseline_balance`: mid-grey with a cast of a = +0.01 gives balance_a = 0.01 ± 0.002. With light_cast_ab {0.01, 0} it gives balance_a of 0 ± 0.002.
  - `test_baseline_balance_clamped`: a near-neutral cast of b = +0.025 gives balance_b = 0.02.
  - `test_baseline_balance_needs_neutrals` (Review Focus 3): an all-saturated image (C ≥ 0.1) gives a balance of 0.
  - `test_baseline_flat_frame_safe` (Review Focus 2): uniform images at L = 0, 0.5 and 1 give `white_l - black_l >= 0.5`, and `apply_develop_scan` output is finite.
  - `test_baseline_scale_stable`: a 400×300 gradient-plus-patches image and its INTER_AREA 100×75 downscale give all four values within 0.005.
- [ ] **Step 2: Run, expect failure** (`estimate_scan_baseline` undeclared).
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** `ctest … -R dfee_develop_scan_tests`. Expected: pass.
- [ ] **Step 5: Commit** `feat(engine): Auto scan baseline from the film output`

### Task 4: Request, solver and stock data plumbing

**Files:**
- Modify: `cpp_engine/include/dfee/bridge_types.hpp` (`NativePreviewRenderRequest`), `cpp_engine/include/dfee/solver.hpp` (`SolverControls`, `RenderPlan`), `cpp_engine/src/solver.cpp`, `cpp_engine/src/session.cpp` (both `controls.*` mapping sites: `build_solver_controls` ~1075 and `run_film_pipeline` ~2887), `cpp_engine/src/profile.cpp`
- Test: `cpp_engine/tests/test_core.cpp`

**Interfaces:**
- Request and SolverControls fields use slider units and neutral defaults: `bool scan_auto = false; float scan_punch = 0, scan_fade = 0, scan_highlights = 0, scan_shadows = 0, scan_color = 0, scan_palette = 0, scan_balance_warmth = 0, scan_balance_tint = 0; std::string scan_fade_color = "stock";`
- `RenderPlan::develop_scan` (a `DevelopScanParams`) is filled by `RenderPlanSolver::solve`. Non-finite values become 0. Sliders are clamped (−100..100, fade 0..100) and divided by 100. `fade_tint_ab` comes from `resolve_fade_tint`. `light_cast_ab` is copied from `plan.film_response`. `monochrome` comes from the stock type.
- An unknown `scan_fade_color` throws `std::invalid_argument("scan_fade_color must be stock, neutral, warm or cool")`.
- Stock YAML gains the optional `scan.fade_base_oklab: [a, b]`. Add it to `kVariableArrayFields`. A length other than 2, or any component outside ±0.05, throws `invalid_argument`.

- [ ] **Step 1: Write the failing tests** in `test_core.cpp`, called after `test_v2_stock_crossover_direction()`:
  - `test_solver_develop_scan_plan`:
    - Portra 160 with scan_punch 50, scan_fade 30, scan_fade_color "warm" and scan_balance_warmth −40 gives plan punch 0.5, fade 0.3, warm tint {0.010, 0.030} and warmth −0.4.
    - Default controls give `develop_scan_is_identity` true.
    - scan_punch 250 clamps to 1, and NaN becomes 0.
    - "sepia" throws.
    - A monochrome stock (any profile with `stock_type: monochrome`) gives monochrome true and tint {0, 0}.
  - `test_profile_fade_base_validation`: follows `test_profile_design_illuminant_range`'s temp-YAML pattern. `[0.01, 0.02]` loads and reaches `fade_tint_ab` for Stock. `[0.2, 0]` and `[0.01, 0.02, 0.0]` throw.
- [ ] **Step 2: Run, expect a compile failure** (`scan_punch` not a member).
- [ ] **Step 3: Implement the fields, the session mapping, the solver fill and the profile validation.**
- [ ] **Step 4: Run** `ctest … -R "^dfee_tests$"`. Expected: pass.
- [ ] **Step 5: Commit** `feat(engine): Develop & Scan controls in the request and render plan`

### Task 5: Session wiring, preview and export parity

**Files:**
- Modify: `cpp_engine/src/session.cpp`, at the preview film path (~3046-3080) and the export film path (~3840-3870)
- Test: `cpp_engine/tests/test_session.cpp`

**Interfaces:**
- Consumes: `estimate_scan_baseline`, `apply_develop_scan` and `RenderPlan::develop_scan`.
- In each path, immediately after halation/bloom and before grain: `const ScanBaseline scan_base = estimate_scan_baseline(rendered, plan.develop_scan);` (skip when identity).
- After grain and before print: `if (!develop_scan_is_identity(...)) rendered = apply_develop_scan(rendered, plan.develop_scan, scan_base, &exposure_proxy);` with a `ScopedStageTimer` named `<prefix>_film_stage_develop_scan` (export: `export_image_render_stage_develop_scan`).
- The exposure proxy is `zone_masks.exposure_ev` in preview and `grading_exposure` in export. It has been moved out of `working_zone_masks` by that point, so take the proxy from there.

- [ ] **Step 1: Write the failing tests**, called at the start of the default `main` branch (before the known-failing halo check):
  - `test_develop_scan_session_identity_and_effect`: a `write_scene` TIFF on filmic_v4 with analysis v2 and grain off.
    - Default request JPEG bytes equal those of a request with every scan field set explicitly to neutral.
    - scan_punch 60 changes the render (mean abs diff > 1).
  - `test_develop_scan_preview_export_parity` (Review Focus 4): the same scene with scan_auto true, punch 40, fade 30, color 30, palette −50 and balance_warmth 20.
    - The 128-pixel look proxy and the png16 export are compared exactly as in `test_analysis_v2_exposure_and_export`.
    - Expected: mean < 1.0 and max ≤ 8.
  - `test_develop_scan_crop_uses_full_frame` (Review Focus 4): with scan_auto true, a preview with crop {0, 0, 0.5, 1} matches the left half of the uncropped preview at the same scale (mean < 1.0).
- [ ] **Step 2: Run, expect failure.** The effect test fails ("scan_punch must change the render").
  Run: `cmake --build … --target dfee_session_tests` then `ctest … -R "^dfee_session_tests$" --output-on-failure`
- [ ] **Step 3: Wire both paths.**
- [ ] **Step 4: Run** the engine set from the Global Constraints:
  Run: `ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure`
  - The new tests pass.
  - Only the known baseline failures remain, with the same messages: session and spatial-session halo, scene-linear highlight reference, scene-input float CFA.
- [ ] **Step 5: Commit** `feat(engine): run Develop & Scan after grain in preview and export`

### Task 6: Desktop controller keys and stored-edit rule

**Files:**
- Create: `desktop/src/ScanControls.h`, `desktop/src/ScanControls.cpp`. These are pure functions, so they can be tested without an engine session.
- Modify: `desktop/src/EngineController.cpp`: defaults, ranges, the string/bool handlers, groups, `buildPreviewRequest`, `friendlyLabel`, `sparseControls`, `mergeOnDefaults`, and the two `rec ? rec->controls : QVariantMap{}` sites (`copyLookFrom`, `pasteLookTo`)
- Modify: `desktop/CMakeLists.txt`: add `ScanControls.cpp` to the app and a `scan_controls_tests` target (pattern of `image_info_tests`)
- Test: `desktop/tests/scan_controls_test.cpp`. Also write `desktop/tests/ui/v2_develop_scan.script`, but do not run it without the user's OK.

**Interfaces:**
```cpp
QVariantMap scanControlDefaults();   // scan_auto false (Phase 2), sliders 0.0, scan_fade_color "stock"
QHash<QString, QPair<double, double>> scanControlRanges();   // ±100; scan_fade 0..100
bool scanKeyAlwaysStored(const QString& key);                // true only for "scan_auto"
void migrateStoredScan(QVariantMap& merged, const QVariantMap& stored);  // stored lacks scan_auto -> false
QHash<QString, QString> scanControlLabels();
```
- History labels: Auto scan, Punch, Fade, Fade color, Scan highlights, Scan shadows, Color, Palette, Balance warmth, Balance tint. "Scan" keeps them apart from Fine-tune's Highlights and Shadows.
- Group `develop` = the ten scan keys.
- `sparseControls` keeps `scanKeyAlwaysStored` keys even at their default value. `mergeOnDefaults` calls `migrateStoredScan(controls, sparse)`. The two no-record sites use `defaultFilmControls()` instead of `mergeOnDefaults({})`.
- `scan_fade_color` accepts only the four values; anything else is ignored with no history step.

- [ ] **Step 1: Write the failing tests** (`scan_controls_test.cpp`):
  - `defaultsAreNeutral`: every slider is 0, scan_auto is false and fade color is "stock".
  - `storedWithoutScanAutoIsOff` (Review Focus 5): `migrateStoredScan(merged{scan_auto: true}, stored{})` sets it to false. With `stored{scan_auto: true}` it stays true.
  - `scanAutoAlwaysStored`: true for "scan_auto", false for "scan_punch".
  - `rangesAndLabels`: scan_fade is 0..100, the others ±100, and the label of scan_highlights is "Scan highlights".
- [ ] **Step 2: Run, expect a build failure** (`ScanControls.h` missing).
  Run: `cmake --build desktop/out/build --config Release --target scan_controls_tests`
- [ ] **Step 3: Implement ScanControls and the controller wiring.** Write `v2_develop_scan.script`:
  - open SAMPLE_A
  - `control:scan_punch=40` → `expect:engine.editedGroups.develop=true` and `expect:engine.history.0.label=Punch 40`
  - `control:scan_fade_color=warm` → label "Fade color warm"
  - `call:resetControlGroup=develop` → expect scan_punch 0 and develop false
  - quit
- [ ] **Step 4: Rebuild Release and run the desktop tests** with PATH including `/c/Qt/6.8.3/msvc2022_64/bin` and `cpp_engine/out/build/windows-msvc-vcpkg/vcpkg_installed/x64-windows/bin`.
  Run: `cmake --build desktop/out/build --config Release && ctest --test-dir desktop/out/build -C Release`
  Expected: 5/5 pass.
- [ ] **Step 5: Commit** `feat(desktop): Develop & Scan edit keys with old-edit rule`

### Task 7: Identity audit and guide

**Files:**
- Modify: `docs/filmlab-guide/emulation-pipeline.md` (stage order) and `docs/filmlab-guide/application-controls.md` (keys). Add a short "Develop & Scan (engine, Phase 2)" section: stage position, keys, Auto scan behaviour, and that UI arrives in Phase 3.

- [ ] **Step 1: Golden identity audit.** Run `cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_session_tests.exe --800t-golden-audit <scratchpad>/p2audit` (the user approved the scratchpad for this audit). It compares the 24 previews with the stored references, using engine defaults, so the stage is off.
  Expected: these lines are identical to the Phase 1 audit, and every other line is `max 0, mean 0`:
  - ramp/bright/lowkey `velvia_50`: max 4/7/7, mean 0.0292882/0.042934/0.028941
  - ramp/bright/lowkey `cinestill_800t`: max 57/32/51, mean 7.16767/7.9964/2.86313

  Any other change means the stage leaked into the default path. Delete the PNGs afterwards.
- [ ] **Step 2: Write the guide section.**
- [ ] **Step 3: Commit** `docs: Develop & Scan engine stage in the FilmLab guide`

## Rulings carried in this plan

- Auto scan is estimated on the grain-free image. Grain noise would make percentiles depend on scale, which breaks preview/export parity. The spec's "film-stage output" is read as the film output before grain.
- Desktop `scan_auto` defaults to false until Phase 3 shows the switch. Phase 3 flips the default. The always-stored rule means nothing saved in Phase 2 changes when it flips.
- The Auto scan balance subtracts the known Light character cast, as an approximation of the spec's "light-neutral path". It measures only mid-tone neutrals, where the curve crossover pivots to 1.
- No QML and no Looks: both are Phase 3 per the spec. The Python bridge is unchanged, as in Phase 1.
