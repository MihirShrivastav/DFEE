# Negative Curve and Scan Re-centring (phase 2) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make film exposure behave like a real negative.
- Overexposure renders at normal brightness, with denser and richer colour and the highlights held.
- Underexposure lifts the shadows, with low contrast but a true black.
- This lives behind a new pipeline version, `filmic_v5`. `filmic_v4` stays byte-identical.

**Architecture:** In `FilmRenderer::apply_film_tone_response`, the scene log exposure
passes through three steps before the stock's existing display curve (`curve_eval`):
1. **Negative curve.** Identity across the straight line, with a soft toe and shoulder.
   Its defaults are derived from `latitude_stops`.
2. **Re-centring.** A pure shift when the frame is overexposed. A stretch anchored on black
   when it is underexposed, so the black stays black.
3. **The existing display curve.**

The curve crossover is evaluated at the negative's own exposure, so its colour moves with
exposure.

**Tech Stack:** C++20, the existing `dfee_core`, and the throwing `check()` tests in
`cpp_engine/tests`. Measured with `tools/stock_character_probe.py` and the
`dfee_bespoke_portra800` harness (`DFEE_PIPELINE=filmic_v5`).

**Spec:** `docs/superpowers/specs/2026-12-06-negative-scan-separation-design.md`, sections 1–2 and Phases.

## Global Constraints

- `filmic_v4` output stays byte-identical. Every new path is gated on `filmic_v5`.
- **No milky lift:** at any film EV, the darkest 1% of pixels keeps L ≤ its EV 0 value + 0.02.
- **EV 0 in `filmic_v5` matches `filmic_v4`** within one JND on the stock-character probe,
  for every V2 stock: |dL| ≤ 0.01 and chroma ratio within ±0.03.
- **No golden is re-recorded** without the user's approval. Drift is reported only.
- **Research artifacts** go through `tools/research_storage.py run --output test-outputs/<new> --limit-mib N -- CMD`.
- **Release is rebuilt** after every change (engine and desktop).
- **Commits** go on `film-stage-completion`, with no Co-Authored-By line.

## Rulings in this plan (decisions the spec left open; review these)

- **R1. Auto re-centres by the film-exposure deviation, not by a measured frame mean.**
  - Analysis v2 already places each scene at mid-grey before the film. Re-centring on a
    measured mean would apply that exposure correction a second time; `solver.cpp:821`
    warns against exactly this.
  - The lab therefore undoes `film_exposure_ev`, the user's deliberate over- or
    underexposure, clamped to the ±3 EV that the pre-film gain already applies.
  - Cost if wrong: frames the camera itself badly over- or underexposed are not rescued.
    Analysis v2 already handles those.
- **R2. Fixed scan = Auto scan off.** When `develop_scan.auto_scan` is false, there is no
  re-centring, and exposure shows as brightness. No new control is added.
- **R3. The Corvette bright-scene darkening is checked, not targeted.** It may come from the
  analysis-v2 placement, not from the curve. If it persists, it is reported as its own
  item.

## Review Focus

1. **Extreme film EV (±3) on high-dynamic-range RAWs.** No banding, and no wrap-around
   at the LUT ends (logE range −16..+12). Task 3 adds a monotonic ramp test at ±3 EV.
2. **TIFF input (`tone_response_strength` < 1, the blended tone delta).** Re-centring
   must not double-brighten TIFFs. Task 3 tests a TIFF-strength plan at +2 EV against
   the RAW behaviour.
3. **Reversal stocks** (latitude about 5). The short negative-curve defaults must not
   flatten slide contrast at EV 0. This is covered by the Task 4 probe for Velvia,
   Ektachrome and Kodachrome.
4. **Monochrome stocks** (the panchromatic path runs first). Re-centring works on
   luminance and needs no colour assumption. Task 3 includes a monochrome plan in the
   ramp test.
5. **Shadow Lift and Film Contrast sliders** stay meaningful under `filmic_v5`. They act on
   the display curve, which is unchanged. The Task 4 renders include one frame with
   Shadow Lift +50.

---

### Task 1: Accept `filmic_v5` as a characteristic-curve pipeline (behaves as v4)

**Files:**
- Modify: `cpp_engine/src/session.cpp`
  - constants near lines 61–62;
  - `is_filmic_effect_pipeline`, `is_subtractive_effect_pipeline_impl`,
    `is_characteristic_curve_pipeline_impl` and `validate_effect_pipeline_version_impl`
    (lines 99–125).
- Modify: `cpp_engine/include/dfee/solver.hpp`. Add `bool negative_stage = false;` to the
  controls next to `characteristic_pipeline` (line 69).
- Test: `cpp_engine/tests/test_core.cpp`.

**Interfaces:**
- Produces:
  - the constant `kNegativeScanEffectPipelineVersion = "filmic_v5"`;
  - `controls.negative_stage == true` exactly when the request names `filmic_v5`;
  - every predicate that is true for `filmic_v4` is also true for `filmic_v5`.

- [ ] **Step 1:** Write the failing test `test_filmic_v5_is_accepted_and_matches_v4`.
  - Render a 64×64 ramp through `NativeSession` with `effect_pipeline_version = "filmic_v4"`,
    then with `"filmic_v5"`. Use stock `portra_400`, film EV 0, Auto scan on.
  - `check`: the v5 request is not rejected.
  - `check`: the two outputs are byte-identical. The negative stage does not exist yet.
- [ ] **Step 2:** Run `dfee_tests`.
  Expected: FAIL with `UNSUPPORTED_EFFECT_PIPELINE_VERSION`.
- [ ] **Step 3:** Add the constant, accept it in the four predicates, and set
  `controls.negative_stage` where `characteristic_pipeline` is set (session.cpp:1040 and
  2926).
- [ ] **Step 4:** Run `dfee_tests`. Expected: PASS. Run ctest: only the 4 known failures.
- [ ] **Step 5:** Commit `feat(engine): accept filmic_v5 pipeline (identical to filmic_v4 for now)`.

### Task 2: Negative curve and re-centring maths

**Files:**
- Modify: `cpp_engine/include/dfee/characteristic_curve.hpp`, `cpp_engine/src/characteristic_curve.cpp`
- Test: `cpp_engine/tests/test_core.cpp`

**Interfaces:**
- Produces:
  ```cpp
  struct NegativeCurve { float toe_start = -4.0F, toe_span = 2.0F, shoulder_start = 6.0F, shoulder_span = 3.0F; };  // stops from mid-grey
  NegativeCurve negative_curve_from_latitude(float latitude_stops);   // toe_start = -0.4L, toe_span = 0.2L, shoulder_start = 0.6L, shoulder_span = 0.3L
  float negative_logE(const NegativeCurve& n, float logE);           // identity in [toe_start, shoulder_start]; C1 exponential toe to floor toe_start - toe_span; C1 shoulder to shoulder_start + shoulder_span
  float negative_floor(const NegativeCurve& n);                      // toe_start - toe_span
  float scan_recentre_logE(float neg, float ref, float floor);       // ref >= 0: neg - ref; ref < 0: floor + (neg - floor) * (-floor / (ref - floor))
  ```
  The defaults are Portra-like: latitude 10 gives −4 / 2 / 6 / 3.

- [ ] **Step 1:** Write the failing test `test_negative_curve_and_recentre`.
  - `negative_logE` at −3, 0 and 5 equals the input within 1e-6.
  - It is strictly increasing over −16..12 in 0.01 steps.
  - At −16 it is within 0.01 of `negative_floor`, and above the floor.
  - At 12 it is ≤ 9.0.
  - `scan_recentre_logE(x, 0, f) == x`.
  - For ref ±2, `scan_recentre_logE(negative_logE(n, ref), ref, f)` is within 1e-5 of 0:
    mid-grey goes back to mid-grey.
  - For ref −2, `scan_recentre_logE(f, -2, f) == f`: black stays black.
  - It is continuous at ref = 0: ref −1e-4 and +1e-4 give the same result within 1e-3.
  - `negative_curve_from_latitude(5)` gives toe_start −2 and shoulder_start 3.
- [ ] **Step 2:** Run `dfee_tests`. Expected: compile failure (unknown identifiers).
- [ ] **Step 3:** Implement the four functions.
  - The toe and shoulder copy the C1-exponential form of `curve_eval`. The toe is
    `floor + span·exp((x − toe_start)/span)` for x < toe_start, which has value and slope
    continuity at the join. The shoulder mirrors it.
- [ ] **Step 4:** Run `dfee_tests`. Expected: PASS.
- [ ] **Step 5:** Commit `feat(engine): negative curve and black-anchored scan re-centring`.

### Task 3: Wire the negative stage into the solver and renderer

**Files:**
- Modify: `cpp_engine/include/dfee/solver.hpp`. Add to `FilmResponsePlan`:
  `bool use_negative_stage = false; NegativeCurve negative_curve; float recentre_ref_ev = 0.0F;`
- Modify: `cpp_engine/src/solver.cpp`, inside the characteristic-curve block at about
  line 803.
  - When `controls.negative_stage`, set `use_negative_stage`.
  - Set `negative_curve = negative_curve_from_latitude(latitude_stops)`, then apply
    overrides from the optional fields `negative.toe_start`, `negative.toe_span`,
    `negative.shoulder_start` and `negative.shoulder_span`.
  - Set `recentre_ref_ev = develop_scan.auto_scan ? clamp(film_exposure_ev, -3, 3) : 0`.
- Modify: `cpp_engine/src/profile.cpp`. Add the four `negative.*` keys to the numeric
  whitelist (about line 283).
- Modify: `cpp_engine/src/renderer.cpp`, `apply_film_tone_response` (lines 1484–1600).
  - When `use_negative_stage`:
    - `neg = negative_logE(curve, log_e)`;
    - `display_logE = scan_recentre_logE(neg, negative_logE(curve, recentre_ref_ev), negative_floor(curve))`;
    - `stock_tone = lcurve(display_logE)`;
    - the crossover ratio is taken at `neg`, not at `display_logE`.
  - `input_tone`, the tone-strength blend and Shadow Lift are unchanged.
- Test: `cpp_engine/tests/test_core.cpp`.

**Interfaces:**
- Consumes: Task 1's `controls.negative_stage` and Task 2's functions.
- Produces: the `FilmResponsePlan` fields above. Phase 3 (grain) reads
  `recentre_ref_ev` as the scan gain.

- [ ] **Step 1:** Write the failing tests.
  - `test_negative_stage_latitude`. Build a `FilmResponsePlan` from the solver for
    `portra_400` with `negative_stage` on and Auto scan on. Render a linear grey ramp
    (1e-4..4, log-spaced) at film EV −2, 0 and +2 through `apply_film_tone_response`.
    The `check`s, in OKLab L:
    - mid-grey (0.18 input × 2^EV) at +2 and −2 is within ±0.03 of EV 0's;
    - the input at 1e-4 × 2^EV at −2 is ≤ EV 0's + 0.02 (no milk);
    - at +2, the scene's +3 EV highlight (1.44 × 4) is below 0.98 (held);
    - at +2, the v4 plan's mid-grey is > EV 0's + 0.08 (v4 really did brighten).
  - `test_negative_stage_fixed_scan`: with Auto scan off, mid-grey at +2 is > EV 0's + 0.08.
  - `test_negative_stage_ramps_monotonic`: ramps at ±3 EV, and with
    `tone_response_strength` 0.5 and a monochrome stock (`hp5_plus`), never decrease.
  - `test_negative_stage_tiff_no_double_brighten`: at `tone_response_strength` 0.5 and
    +2 EV, mid-grey moves by no more than it does at strength 1.
- [ ] **Step 2:** Run `dfee_tests`. Expected: the latitude test fails on mid-grey at +2
  (the v5 plan has no negative stage yet).
- [ ] **Step 3:** Implement the solver, profile and renderer changes above.
- [ ] **Step 4:** Run `dfee_tests`.
  - Expected: PASS.
  - Task 1's test still passes at film EV 0 only if the negative curve is identity there.
    If it isn't, update that test's expectation to "within 1 code value on the ramp" and
    record a ruling.
  - ctest: only the 4 known failures.
- [ ] **Step 5:** Commit `feat(engine): filmic_v5 negative stage - exposure latitude with scan re-centring`.

### Task 4: Calibrate EV 0, bracket, and review

**Files:**
- Modify, only if the probe demands it: `profiles/stocks/*.yaml` `negative.*` overrides.
- Modify: `docs/superpowers/specs/2026-12-06-negative-scan-separation-design.md`
  (a "Phase 2 result" section).
- Modify: `cpp_engine/experiments/bespoke_portra800.cpp`. `DFEE_PIPELINE` already
  passes the version; check that `filmic_v5` reaches it.

- [ ] **Step 1: EV 0 calibration.**
  - Run `tools/stock_character_probe.py` (filmic_v4, then filmic_v5; analysis v2;
    effects off) for every V2 stock plus velvia_50, ektachrome_100, kodachrome_64 and hp5_plus.
  - Output: `test-outputs/negscan-p2-probe-<date>/`.
  - Expected: EV 0 within the JND in Global Constraints. Where a stock misses, add a
    `negative.*` override to that stock. Two tries per stock, then report.
- [ ] **Step 2: Brackets.**
  - Render EV −3..+3 with v4 and with v5 (Auto scan on, then Fixed) on skinwarm,
    beach, lighthouse and interior, plus one night frame and one Shadow Lift +50 frame.
  - Output: `test-outputs/negscan-p2-brackets-<date>/`, strips only.
  - Expected (spec Validation):
    - +1..+3: mid-grey within ±0.03 of EV 0;
    - −2: visibly lifted, low-contrast shadows;
    - darkest 1% within +0.02 of EV 0.
- [ ] **Step 3: Corvette check (R3).** Measure the neutral mids and highlights v5 vs v4,
  and report.
- [ ] **Step 4:** Run the golden audit with `filmic_v4` (expected unchanged from phase 1),
  rebuild Release (engine and desktop), and run ctest.
- [ ] **Step 5:** Write the Phase 2 result in the spec. Commit
  `docs(spec): phase 2 result - calibration and brackets`, and give the user the sheets
  to review. Phase 3 (grain) does not start until the user has seen them.
