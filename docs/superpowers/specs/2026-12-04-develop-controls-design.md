# Develop controls redesign: behaviour-first, film-chain-true

## Context

The user wants controls that are **phenomenological and behavioural**: named for what you see, and behaving like their film or lab counterpart, for people who aren't film developers. The inspector follows the chain camera → film → develop/scan → print.

Decisions made in conversation:
- Crossover becomes **Tonal cast** (a strength of the film's own trait) on the Film tab.
- A new **Push/Pull** development control. It keeps midtone brightness constant and changes only character.
- Contrast, Highlights, Shadows and Fade stay as scan/print controls. Each gets real film behaviour; Punch is renamed **Contrast**.
- **Color** behaves like dye density in both directions: richer and darker, or thinner and lighter.
- **Scan color** starts from Auto scan's balance.
- One **Color mixer** in Develop, with **Color character** as its macro. It replaces Film color detail and the Tune HSL mixer.
- Develop Looks are redesigned with more care and nuance.

All constants below are **starting values for photographic review, not measurements** (evidence discipline).

Source for push/pull behaviour: [Kodak, Push/Pull Processing](https://www.kodak.com/en/motion/page/push-pull-processing). Push raises contrast and granularity, gives a color bias from red/green layer contrast mismatch (red most), and, with underexposure, smoky shadows and yellow highlights. Pull gives lower contrast and finer grain.

**Reuse decision (AGENTS.md):** no new solver.
- Push uses the existing characteristic-curve parameters (`map_characteristic_curve`, `cpp_engine/src/curve_mapping.cpp`), the grain multipliers in `solver.cpp`, and the crossover `scale_mult` divergence.
- The tone and color behaviours extend `develop_scan.cpp`.

## Final layout

**Film tab:**
```
Film card · Strength · Tonal cast (0–200%, was Crossover)
Exposure · As shot / Auto balanced · Compare
White balance: Scene light · Temperature · Tint
```

**Develop tab:**
```
Looks (6 tiles)
Auto scan
Development:  Push / Pull
Tone:         Contrast · Highlights · Shadows · Fade (+ fade color row)
Color:        Color · Scan color pad (square grid, Auto scan point marked)
Color mixer:  Color character (macro)
              [Hue | Saturation | Depth]   [All | Shadows | Mid | Highlights]
              Red · Orange · Yellow · Green · Cyan · Blue · Magenta
```

**Tune:** Tone, Detail, Color grading. The HSL mixer and Film color detail are removed; earlier edits made with them surface in "Earlier adjustments".

## Control specifications

### 1. Push / Pull (`develop_push`, new)
- **Range and display:**
  - Range −2…+2 stops, step 1/3, default 0.
  - Value shows "Pull 0.7 / Normal / Push 1.3" (direction words Pull/Push, 1 decimal).
  - Graphite bar (no wash).
- **Where it acts:** the film stage, in the solver. It applies on top of the stock and of legacy `film_contrast`/`highlight_rolloff`.
- **Behaviour,** with p = stops (positive = push):
  - **Contrast:** `gamma *= 1 + 0.12·p` for push, `1 + 0.10·p` for pull. The pivot is mid-gray, so midtones stay put.
  - **Highlights:** `shoulder_hardness *= 1 + 0.15·p`, so push blocks up harder and pull softens.
  - **Shadows:** `toe_onset *= 1 − 0.08·p`. Push drops shadows into the toe sooner (deep, little detail); pull opens them.
  - **Grain:** `strength *= 1 + 0.25·p` for push, `1 + 0.12·p` for pull (finer). `size *= 1 + 0.08·p`. Applied after Auto or Custom grain is resolved; `resolve_auto_grain` reports values before push, so they don't double.
  - **Color:**
    - Film color density × (1 + 0.08·p).
    - Crossover divergence (channel gamma multipliers and shadow/highlight Lab biases) × (1 + 0.30·p), following Kodak's layer mismatch.
    - Highlight Lab b + 0.004·p, for the slight yellow highlights of a push.
  - **Monochrome:** tone and grain only.
- **Hard constraint:** `curve_eval(c, 0)` (mid-gray output) is unchanged by p, within 1e-3.
- **Tooltip:** "Develops the film longer or shorter. Push adds contrast, grain and saturation; Pull gives a softer, finer-grained, more pastel result. Midtone brightness stays the same."

### 2. Contrast (key `scan_punch` kept; label "Contrast")
- **Behaviour:** the current `punch_curve` (pivot 0.56, black and white held).
- **Change:** the chroma coupling follows the curve's local slope instead of a flat +15%. Where tones steepen, color gains, as on a harder paper grade: `c *= 1 + 0.5·(slope − 1)`, bounded to [0.85, 1.2]. Neutrals stay protected.
- **Tooltip:** "Sets the contrast of the scan, like a harder or softer paper grade. Blacks and whites stay fixed."

### 3. Highlights (`scan_highlights`)
- **Tone:** unchanged (`highlights_curve`).
- **New color behaviour:** highlight color follows the remaining dye. In the highlight region (the curve's smoothstep 0.45–0.8 weight w), `c *= ((1 − L′)/(1 − L))^(0.5·w)`, capped at 1.15.
  - **Open (+):** colors thin toward white instead of turning gray.
  - **Held (−):** a little density returns.
- **Tooltip:** "Rolls the bright tones softly into white, or holds them dense. Their color fades toward white as they open, as on film."

### 4. Shadows (`scan_shadows`)
- **Tone:** unchanged (`shadow_toe`, black preserved: no milky lift).
- **New color behaviour:** `c *= (L′/L)^α`, with α = 1 when deepening (purity held, so colors sink cleanly to black) and α = 0.5 when opening (lifted shadows stay thin, not neon). This is only below the knee (0.5) and feathered like the toe.
- **Tooltip:** "Opens up or deepens the dark tones. Pure black stays black, and shadow colors stay subtle as they open."

### 5. Fade (`scan_fade` + `scan_fade_color`)
- Behaviour unchanged. The tooltip is the approved one.

### 6. Color (`scan_color`)
- Both directions follow dye density: `ΔL = −0.35·Δc` for both signs.
  - **Richer:** darker, as today.
  - **Muted:** lighter, a pastel like an overexposed negative.
- Neutrals are protected (as today). L is clamped to ≤ white.
- **Tooltip:** "Makes colors richer and denser, or thinner and lighter, as more or less dye would."

### 7. Scan color starts from Auto scan
- **Engine:** the render response reports Auto scan's measured balance in slider units (`ScanBaseline.balance_a/b ÷ 0.03`), as `scan_auto_balance {warmth, tint}`. It is passed through `RenderWorker` to `EngineController::scanAutoBalance` (Q_PROPERTY).
- **Pad:**
  - A small ring marks the Auto scan point.
  - The knob shows auto + manual, and dragging sets manual = knob − auto.
  - Double-click returns to the Auto point (manual 0).
  - With Auto scan off, there is no ring and the knob is manual only.
- **Storage:** unchanged. `scan_balance_warmth`/`tint` remain the manual offset, so existing edits are unchanged.
- **Tooltip:** "Corrects the color of the scan. It starts from Auto scan's balance, marked by the ring. Double-click to return to it."

### 8. Color mixer (Develop)
- **New component** `inspector/FlColorMixer.qml`. The edit logic moves from `FlFilmColorDetail.qml` (`familyValue` / `setFamilyValue`, `engine.setFilmCharacterEditScoped`), which is then deleted.
- **Rows:**
  - **Color character** (`scan_palette`) as the first row, a macro with a golden↔blue wash.
  - **Segmented [Hue | Saturation | Depth]:** scale per unit 0.15° / 0.005 / −0.005 (current scales; ±100 = ±15°, ±0.5 chroma gain).
  - **Segmented [All | Shadows | Mid | Highlights]** (24px). All edits `palette`; a zone edits `crossover.families.<family>.<zone>` (existing JSON).
  - **Seven bar sliders** with washes per mode:
    - Hue: the gradient from the family's left neighbour to its right neighbour.
    - Saturation: gray → the family color.
    - Depth: light → dark of the family color.
  - These are new `Theme.mixerWash(family, mode)` entries.
- **Backend:** `film_character` (film stage, exposure-aware). No engine change.
- **Removed from the UI:**
  - The per-zone neutral cast editor and split tone. Edits that use them keep rendering; "Earlier adjustments" shows one "Earlier film color edits: Reset" row when present.
  - The Tune HSL mixer (`hsl_*`). Its keys join `legacyControlKeys()` (`desktop/src/LegacyControls.cpp`), so non-zero values show in Earlier adjustments.
- **Tooltips:**
  - Hue: "Shifts the hue of this color."
  - Saturation: "Sets the saturation of this color."
  - Depth: "Makes this color deeper or lighter, as denser or thinner dye would."
  - Tone selector: "Limits your changes to one tonal range."

### 9. Tonal cast (rename and move of Crossover; engine move)
- **Key:** `crossover` kept, 0–200%. Shown on the Film tab under Strength. Graphite.
- **Tooltip:** "Sets how strongly this film tints its shadows and highlights differently. 100% is the film's own amount."
- **Engine:**
  - Extract the stock-cast part of `apply_color_grading` (`session.cpp`, the `cs_*/ch_*` + exposure-sensitivity block) into `apply_stock_tonal_cast(Image&, const ColorGradeParams&, const LuminanceImage*)`.
  - Call it at the end of the film color stage, before acutance/halation, in preview, export and proxy (the three `apply_color_grading` call sites show the paths).
  - Grading keeps only Split tone (crossbalance) and the wheels.
- **Golden references:** this changes every color stock's golden. Before/after renders need the user's permission, and rebaselining needs their approval.

### 10. Develop Looks (redesigned)
Six Looks, each with a one-line intent shown as its tile tooltip. Tonal cast is no longer set by Looks; a Push raises it naturally. Exposure offsets depend on stock type, because slides clip sooner. The `DevelopLook` table gains `exposureEvReversal`, and `applyDevelopLook` and `matchDevelopLook` use the current stock's type.

| Look | Intent (tooltip) | Values | Exp. neg / slide |
|---|---|---|---|
| Neutral scan | "A straight scan with Auto scan's levels and balance." | all 0 | 0 / 0 |
| Lab rich | "A careful pro-lab scan: dense color and clean whites." | Contrast +15, Highlights −10, Shadows −5, Color +20, Color character −10 | 0 / 0 |
| Airy | "Overexposed and scanned bright: open highlights and soft pastel color." | Push −0.33, Contrast −20, Highlights +35, Shadows +15, Color −15, Color character −15 | +1.0 / +0.4 |
| Pushed | "Pushed one stop: snappy contrast, visible grain and saturated color." | Push +1, Shadows −10, Contrast +5 | 0 / 0 |
| Faded print | "An aging print: lifted blacks, softer contrast and a warm fade." | Fade 40 (warm), Contrast −15, Highlights +10, Color −20, Color character −10 | 0 / 0 |
| Moody | "Underexposed and printed dense: deep shadows, rich cool color." | Push +0.67, Contrast +10, Highlights −15, Shadows −30, Color +20, Color character +25 | −0.7 / −0.5 |

- The Look strip goes from 5 to 6 tiles (`FlDevelopLookStrip.qml`, tile cap 64; check the fit at the minimum inspector width).
- Monochrome stocks ignore the color keys, as today.

## Implementation phases (each ends green, rebuilt in Release, committed on `film-stage-completion`)

1. **Engine: Push/Pull.**
   - `develop_push` through `SolverControls`, the bridge request and `build_solver_controls` (both sites, `session.cpp`).
   - Curve, grain, color and crossover scaling in `solver.cpp` (after `map_characteristic_curve`).
   - Tests in `test_core.cpp`, using throwing `check`:
     - mid-gray invariant;
     - gamma, grain and crossover monotonic in p;
     - pull finer grain;
     - monochrome has no color change;
     - no double application through `resolve_auto_grain`.
2. **Engine: Develop color behaviours.** Contrast slope coupling, Highlights and Shadows chroma rules, Color both directions (`develop_scan.cpp`). Tests in `test_develop_scan.cpp`:
   - open highlights lower chroma near white;
   - deepening keeps c/L;
   - opening grows c slower than L;
   - muted Color raises L;
   - neutrals and black untouched;
   - identity stays exact.
3. **Engine: Tonal cast move and Auto balance report.**
   - `apply_stock_tonal_cast` in the film stage; grading no longer applies the stock cast.
   - `scan_auto_balance` in the response.
   - Tests: the cast happens before develop_scan (Auto scan sees it); grading with crossover only doesn't change the image; the reported auto balance matches `estimate_scan_baseline`.
   - The goldens drift is reported to the user, not rebaselined.
4. **Desktop: Film tab and Develop layout.**
   - Tonal cast row on the Film tab.
   - Push/Pull row (`ctl_develop_push`).
   - Contrast label.
   - Scan color pad with the auto ring (`scanAutoBalance`).
   - `ScanControls` defaults, ranges and labels.
   - `DevelopLooks` neutral keys, plus push.
5. **Desktop: Color mixer.** `FlColorMixer.qml`, the `Theme.mixerWash` washes, the Tune HSL mixer and Film color detail removed, legacy handling and the Earlier-film-color reset row.
6. **Looks.** The new table with per-type exposure, six tiles and intent tooltips. Update `develop_looks_test.cpp`.
7. **Docs.** `docs/filmlab-guide/application-controls.md`, `emulation-pipeline.md` (Push/Pull and the Tonal cast stage), `desktop/DESIGN.md` (mixer, Push row, pad ring), and a spec at `docs/superpowers/specs/2026-12-04-develop-controls-design.md` copied from this plan.

## Critical files
- Engine:
  - `cpp_engine/src/solver.cpp`, `curve_mapping.cpp`
  - `cpp_engine/src/develop_scan.cpp`, `include/dfee/develop_scan.hpp`
  - `cpp_engine/src/session.cpp` (grading split, response field, controls)
  - `include/dfee/solver.hpp`, `bridge_types.hpp`
  - tests `test_core.cpp`, `test_develop_scan.cpp`, `test_session.cpp`
- Desktop:
  - `src/EngineController.{h,cpp}`, `RenderWorker.cpp`
  - `ScanControls.cpp`, `DevelopLooks.{h,cpp}`, `LegacyControls.cpp`
  - `qml/v2/inspector/FlFilmTab.qml`, `FlDevelopTab.qml`, `FlTuneTab.qml`
  - new `FlColorMixer.qml`; delete `FlFilmColorDetail.qml`
  - `controls/FlBalancePad.qml`, `FlDevelopLookStrip.qml`, `Theme.qml`
  - UI scripts that reference `ctl_crossover`, `hsl*`, film color detail and the Look count (`v2_develop_tab`, `v2_develop_looks`, `v2_coverage`, `v2_tune_legacy`, `v2_character_*`, `v2_inspector_color`)

## Verification
- **Engine:** build Release, run `ctest`. The four known pre-existing failures stay as they are; the 800T golden is already pending approval. Color-stock golden drift from the Tonal cast move is reported with numbers.
- **Desktop:** Release build, `ctest` with the Qt PATH, and the full UI suite via `run_all_ui.ps1`. Scripts are updated for the new objectNames:
  - `ctl_develop_push`;
  - `colorMixer`, `mixerMode`, `mixerZone`;
  - the Tonal cast on the Film tab;
  - six Look tiles;
  - Earlier adjustments showing legacy HSL.
- **Visual:**
  - Offscreen screenshots of the Film, Develop and Tune tabs.
  - Before/after renders on the user's RAWs (Push ±1, each Look, Tonal cast move), only with the user's permission.

## As built (2026-12-04)

Implemented on `film-stage-completion` (engine 28d9292, 41b9fda, e43eb05; desktop 9e32aab,
4d8fa34, 25d65a4). Where the build differs from the text above:

- **Push highlights:** the yellow lift is +0.35 bias units per stop pushed (bias units
  are ×0.004 OKLab, so ≈ +0.0014 OKLab b), push only. Read literally as OKLab, 0.004 per
  stop would have nearly doubled Portra's authored highlight warmth.
- **Push tooltip:** shortened to two sentences per the tooltip rule: "Develops the film
  longer or shorter. Push adds contrast, grain and saturation; Pull softens them,
  without changing midtone brightness."
- **Tonal cast zones:** the film-stage cast uses fixed tone zones (grading Blending 0,
  Balance 0); the grading Balance/Blending controls no longer move it.
- **Scan contrast in history:** the slider reads "Contrast"; history reads "Scan
  contrast 40", like "Scan highlights".
- **Color slider ends:** "Thin" / "Dense"; Contrast ends "Soft" / "Hard".
- **Tone swatches** (Shadow tint / Highlight tint) left with Film color detail; the
  grading wheels in Tune > Color grading edit the same keys.
- **Vibrance** moved to Tune > Finish when the Tune color mixer was retired.
- **Color picker:** a 64px Pick button beside the tonal-range selector; the picked
  family is marked with a 2px accent bar.
- **Auto point test:** the session test checks the report's bounds and that manual
  Scan color does not move it, not exact equality with `estimate_scan_baseline` (the
  film image is not reachable from the session test).
- **Golden drift** from the Tonal cast move is not yet measured: the session suite stops
  at the pre-existing halo check before it reaches the golden comparisons.
