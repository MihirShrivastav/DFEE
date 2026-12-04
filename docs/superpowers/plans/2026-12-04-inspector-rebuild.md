# Inspector Rebuild, Looks and Earlier Adjustments Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace the v2 inspector's scrolling sections with layout C: a fixed top block (film, exposure, white balance) over four icon tabs (Develop, Texture, Print, Tune). Add Develop Looks with live thumbnails, and show legacy controls only under "Earlier adjustments".

**Architecture:** Look and legacy-control rules live in pure C++ helpers (`DevelopLooks`, `LegacyControls`), unit-tested without an engine. `EngineController` exposes them to QML and renders Look thumbnails through the existing look-tile queue, using a `look:<id>` key and a control overlay. The QML is rebuilt from the existing v2 controls plus five new ones: tab bar, Look strip, fade dots, balance pad and disclosure row. Edit keys do not change.

**Tech Stack:** C++20, Qt 6.8 Quick/QML, QtTest, the DFEE UiScript runner (offscreen).

**Spec:** `docs/superpowers/specs/2026-12-04-develop-and-scan-design.md` (sections 3, 4, "Inspector UI", 5). Mockups: `.superpowers/brainstorm/1581-1796326432/content/{inspector-layout,develop-controls,other-tabs}.html`.

## Global Constraints

- The tabs **supersede** the "one scrolling column, no tab rows" rule. All other `desktop/DESIGN.md` tokens, type, motion and Phosphor icons still apply.
- Layout C: a fixed top block (film card, Exposure, Temperature, Tint, Light character), then **one** row of icon tabs: **Develop · Texture · Print · Tune**. Tabs are never nested.
- Tabs are fully rounded dark pills inside one `inset` track: radius 10, padding 3, gap 4. Pills are radius 7 and 28 tall with 11.5px text and 15px Phosphor icons. The selected pill is `#48484C` with shadow `0 1px 2px rgba(0,0,0,.35)`. No borders or underlines.
- Sliders: 5px track (radius 3), 14px knob `#E6E6EA` with shadow, centre tick 1×11 at `rgba(255,255,255,.18)` on two-way sliders, 10px end labels in `textTertiary`. The value is dim at default and bright when edited. Double-click resets.
- UI renames do not change edit keys (Reach = `halation_threshold`, Glow = `bloom`, Brightness = `exposure`, Light character = `light_character`).
- Looks set visible sliders only, and any edit afterwards shows "Custom". Looks may set Film exposure.
- Legacy controls (`film_contrast`, `highlight_rolloff`, `shadow_lift`, `film_color_density`, `emulsion_color_density`, `highlight_color_hold`, `shadow_color_retention`) are kept and applied. They appear only in a collapsed **Earlier adjustments** group, and only when non-default, with Reset. New edits leave them neutral.
- Auto scan defaults to **on** for new edits. Old edits stay off (the `migrateStoredScan` rule from Phase 2).
- Phosphor icons only (`desktop/resources/icons/*.svg`, fill `#ffffff`), tinted through `FlIcon`.
- Commit on `film-stage-completion`. No new branches, no push, no Co-Authored-By line (user rule).
- Rebuild **Release** after every desktop change: `cmake --build desktop/out/build --config Release`.
- Ask the user before running new UI scripts (memory rule). Ask once at execution start for the whole list in Task 6.

## Review Focus

1. **Switching photos keeps the open tab.** Earlier adjustments appears on a photo with legacy values and disappears on the next. Legacy values still render. Test: Task 5 `v2_tune_legacy.script`.
2. **Monochrome stock.** Color, Palette, Balance and the fade dots are unavailable. Tone sliders and Looks still work. Test: Task 4 `v2_develop_tab.script`, monochrome block.
3. **No film (`stock == "none"`).** Export skips Develop & Scan when there is no stock, so the Develop tab must read as unavailable rather than show controls that do nothing. Test: Task 4 script, `stock:none` block.
4. **Undo after a Look.** One Ctrl+Z restores every key the Look set, including Film exposure. Test: Task 2 `v2_develop_looks.script`.
5. **Film exposure trim survives Look changes.** Picking a Look after nudging exposure keeps the nudge. The Look's offset is added, clamped to −3…3. Test: Task 1 `test_look_exposure_offset` and `test_look_exposure_clamp`.

---

## File Structure

| File | Responsibility |
|---|---|
| `desktop/src/DevelopLooks.{h,cpp}` (new) | Look table, matching, applying (pure) |
| `desktop/src/LegacyControls.{h,cpp}` (new) | Legacy key list, "has legacy edits" (pure) |
| `desktop/src/ScanControls.cpp` | `scan_auto` default → true |
| `desktop/src/EngineController.{h,cpp}` | Look/legacy properties, Look tiles, control groups, `buildPreviewRequestFrom` |
| `desktop/tests/develop_looks_test.cpp` (new) | target `develop_looks_tests` |
| `desktop/qml/v2/controls/FlSlider.qml`, `FlSliderRow.qml`, `FlFilmSlider.qml` | Restyle, end labels |
| `desktop/qml/v2/Theme.qml` | New track palettes, tab tokens |
| `desktop/qml/v2/controls/FlTabBar.qml`, `FlLookStrip.qml`, `FlFadeDots.qml`, `FlBalancePad.qml`, `FlDisclosureRow.qml` (new) | New controls |
| `desktop/qml/v2/inspector/FlTopBlock.qml`, `FlDevelopTab.qml`, `FlTextureTab.qml`, `FlPrintTab.qml`, `FlTuneTab.qml`, `FlEarlierAdjustments.qml` (new) | Inspector content |
| `desktop/qml/v2/inspector/FlInspector.qml` | Scope + top block + tabs |
| Removed: `FlExposureSection`, `FlToneSection`, `FlColorSection`, `FlGrainLightSection`, `FlPrintSection`, `FlFineTuneSection`, `FlFilmSection` | Content moves into the files above |
| `desktop/resources/icons/{aperture,dots-nine,printer,sliders-horizontal}.svg` (new) | Tab icons |
| `desktop/DESIGN.md`, `docs/filmlab-guide/application-controls.md` | Docs |

---

### Task 1: Looks and legacy rules (pure C++), Auto scan on for new edits

**Files:**
- Create: `desktop/src/DevelopLooks.h`, `desktop/src/DevelopLooks.cpp`, `desktop/src/LegacyControls.h`, `desktop/src/LegacyControls.cpp`, `desktop/tests/develop_looks_test.cpp`
- Modify: `desktop/src/ScanControls.cpp` (`scanControlDefaults`), `desktop/src/ScanControls.h` (comment), `desktop/tests/scan_controls_test.cpp:11`, `desktop/CMakeLists.txt` (DFEE sources + new test target, same shape as `scan_controls_tests` at lines 171-178)

**Interfaces:**
- Produces:
  - `struct DevelopLook { QString id; QString name; QVariantMap controls; double filmExposureEv; };`
  - `const QList<DevelopLook>& developLooks();` — order: `neutral` "Neutral scan", `lab_rich` "Lab rich", `airy` "Airy", `faded` "Faded print", `moody` "Moody".
  - `const QStringList& developLookKeys();` — the keys a Look owns, **excluding** `film_exposure_ev`: `scan_punch, scan_highlights, scan_shadows, scan_fade, scan_fade_color, scan_color, scan_palette, crossover`.
  - `QString matchDevelopLook(const QVariantMap& controls);` — the id whose owned keys all equal `controls` (numbers within 1e-6; a missing key counts as its neutral value), else `"custom"`. Film exposure is ignored, so an exposure nudge never turns a Look into Custom.
  - `QVariantMap applyDevelopLook(const QVariantMap& controls, const QString& id);` — sets every owned key to the Look's value. Keys the Look doesn't list go to neutral (`0`, `"stock"`, crossover `100`). Film exposure becomes `clamp(current + look.ev − matched.ev, −3, 3)`, where `matched` is the Look `controls` currently matches (Custom counts as 0). An unknown id returns `controls` unchanged.
  - `const QStringList& legacyControlKeys();` — exactly the 7 legacy keys, in Global Constraints order.
  - `bool hasLegacyEdits(const QVariantMap& controls, const QVariantMap& defaults);`

Look values, in UI units (scan sliders −100…100, Fade 0…100, crossover 0…200 with neutral 100). These are starting points (spec §3) for Phase 4 tuning:

| id | controls | ev |
|---|---|---|
| neutral | (all neutral) | 0 |
| lab_rich | scan_punch 25, scan_color 20, scan_palette −15 | 0 |
| airy | scan_highlights 40, scan_punch −20, scan_color −10, scan_palette −15 | +1.3 |
| faded | scan_fade 45, scan_fade_color "stock", scan_punch −15, scan_color −20 | 0 |
| moody | scan_shadows −40, scan_punch 15, scan_color 30, scan_palette 30, crossover 130 | −0.7 |

(Signs: Highlights + is open, Shadows − is deep, Palette − is golden and + is cool.)

- [ ] **Step 1: Write the failing tests** in `develop_looks_test.cpp` (QtTest class `DevelopLooksTest`):
  - `test_look_table`: `developLooks().size() == 5`, ids in the order above, `developLookKeys().size() == 8` and it does not contain `film_exposure_ev`.
  - `test_apply_lab_rich`: `applyDevelopLook({}, "lab_rich")` → `scan_punch 25`, `scan_color 20`, `scan_palette -15`, `crossover 100`, `scan_fade 0`, `scan_fade_color "stock"`, `film_exposure_ev 0`. Then `matchDevelopLook(result) == "lab_rich"`.
  - `test_empty_matches_neutral`: `matchDevelopLook({}) == "neutral"`.
  - `test_edit_makes_custom`: lab_rich applied, then `scan_punch = 26` → `"custom"`. Lab rich with `crossover = 120` → `"custom"`.
  - `test_exposure_ignored_by_match`: lab_rich applied, then `film_exposure_ev = 0.4` → still `"lab_rich"`.
  - `test_look_exposure_offset`: `{film_exposure_ev: 0.3}` → airy gives `1.6`, then neutral gives `0.3`. Custom (`scan_punch 7`, ev 1.0) → moody gives `0.3`.
  - `test_look_exposure_clamp`: `{film_exposure_ev: 2.5}` → airy gives `3.0`.
  - `test_unknown_look`: `applyDevelopLook(m, "nope") == m`.
  - `test_legacy_keys`: list equals the 7 keys. `hasLegacyEdits(d, d)` is false, where `d` holds the 7 keys at their desktop defaults (read them from `defaultFilmControls()` in `EngineController.cpp:120-160` and copy the literals). `film_contrast` set to `10` → true. A key missing from `controls` → false.
  - In `scan_controls_test.cpp:11`, expect `scan_auto` to be `true`. Keep lines 21-26: stored edits without the key still merge to `false`.
- [ ] **Step 2: Build and run.** `cmake --build desktop/out/build --config Release --target develop_looks_tests scan_controls_tests`. Expected: a link or compile failure (functions not defined), and for `scan_controls_tests`, a `scan_auto` compare failure.
- [ ] **Step 3: Implement** the four files and the default flip. Update the `ScanControls.h` comment so it no longer says "off until Phase 3".
- [ ] **Step 4: Run** `ctest --test-dir desktop/out/build -C Release -R "develop_looks|scan_controls"`, with PATH extended as in Phase 2 (Qt bin and vcpkg bin). Expected: both pass.
- [ ] **Step 5: Commit** `feat(desktop): Develop Looks and legacy-control rules; Auto scan on for new edits`

### Task 2: Controller API for Looks, Look tiles, legacy and tab groups

**Files:**
- Modify: `desktop/src/EngineController.h`, `desktop/src/EngineController.cpp` (`controlGroups()` ~line 612, `groupLabel`, `buildPreviewRequest` line 1002, `rebuildTileQueue`, `pumpLookTiles` line 1421)
- Create: `desktop/tests/ui/v2_develop_looks.script`

**Interfaces:**
- Consumes: Task 1's `developLooks`, `matchDevelopLook`, `applyDevelopLook`, `hasLegacyEdits`, `legacyControlKeys`.
- Produces (QML):
  - `Q_PROPERTY(QVariantList developLooks READ developLooksModel CONSTANT)`: `[{id, name}]`
  - `Q_PROPERTY(QString developLook READ developLook NOTIFY filmControlsChanged)`: a Look id or `"custom"`
  - `Q_INVOKABLE void applyDevelopLook(const QString& id)`: one history entry, "Look: <name>". No-op without an image, or when the result equals the current controls.
  - `Q_PROPERTY(bool hasLegacyEdits READ hasLegacyEdits NOTIFY filmControlsChanged)`
  - `Q_INVOKABLE void setDevelopLookTilesWanted(bool wanted)`: when true, `rebuildTileQueue` also queues `look:<id>` for the 5 Looks. They render through `pumpLookTiles` with `request.look = buildPreviewRequestFrom(applyDevelopLook(filmControls_, id))`, keeping the current stock. Tiles are served at `image://look/look:<id>?e=<epoch>`, and `lookTiles["look:<id>"]` holds their epoch. The Films strip's `wantedTiles_` is unaffected.
  - `dfee::NativePreviewRenderRequest buildPreviewRequestFrom(const QVariantMap& controls) const;` `buildPreviewRequest()` returns `buildPreviewRequestFrom(filmControls_)`.
  - Control groups, used by Reset and the edited dots:
    - `develop` adds `crossover`.
    - `texture` = the existing `grainLight` list.
    - `tune_finish` = `exposure, contrast, saturation`.
    - `tune_tone` = `highlights, shadows, whites, blacks, midtones, rendered_input, adaptive`.
    - `tune_detail` = `texture, clarity, dehaze, sharpness, sharpness_mask`.
    - `tune_mixer` = `vibrance` + hsl.
    - `grade` (existing).
    - `film_color` = `film_character, cg_crossbalance`.
    - `legacy` = `legacyControlKeys()`.
    - Labels: "Develop", "Texture", "Finish", "Tone", "Detail", "Color mixer", "Color grading", "Film color detail", "Earlier adjustments".
    - Remove the v2 groups `tone`, `color`, `finish`, `fine_tune`, `grain_light` and `exposure` once Task 4/5 QML no longer uses them. Keep the v1 groups.

- [ ] **Step 1: Write the failing script** `v2_develop_looks.script`:
  ```
  open:${SAMPLE_A}
  waitfor:engine.hasImage=true,30000
  expect:engine.developLook=neutral
  control:film_exposure_ev=0.3
  call:applyDevelopLook=airy
  expect:engine.developLook=airy
  expect:engine.filmControls.film_exposure_ev=1.6
  expect:engine.filmControls.scan_highlights=40
  key:90+ctrl
  expect:engine.filmControls.film_exposure_ev=0.3
  expect:engine.filmControls.scan_highlights=0
  call:applyDevelopLook=lab_rich
  control:scan_punch=30
  expect:engine.developLook=custom
  call:resetControlGroup=develop
  expect:engine.developLook=neutral
  expect:engine.hasLegacyEdits=false
  control:film_contrast=10
  expect:engine.hasLegacyEdits=true
  call:resetControlGroup=legacy
  expect:engine.hasLegacyEdits=false
  call:setDevelopLookTilesWanted=true
  waitfor:engine.lookTilesPending=0,60000
  quit
  ```
  New-edit default: `expect:engine.filmControls.scan_auto=true` right after `open:`. The sample has no stored edit in the throwaway catalog.
- [ ] **Step 2: Build Release and run.** `powershell -NoProfile -File desktop/tests/run_ui.ps1 -Script desktop/tests/ui/v2_develop_looks.script`. Expected: FAIL at `expect:engine.developLook` (missing property).
- [ ] **Step 3: Implement** the interfaces above. Add `DevelopLooks.cpp` and `LegacyControls.cpp` to the DFEE target if Task 1 did not.
- [ ] **Step 4: Rebuild Release and rerun.** Expected: exit 0, no FAIL lines. Also run `v2_groups.script` and `v2_develop_scan.script`. Expected: both pass. If `v2_groups` asserts a removed v2 group, defer that removal to Task 5 and ledger it.
- [ ] **Step 5: Run desktop ctest.** Expected: all 6 pass. **Commit** `feat(desktop): Looks, Look tiles, legacy flag and tab groups in the controller`

### Task 3: Slider restyle, tab icons and the new controls

**Files:**
- Modify: `FlSlider.qml` (track 5px radius 3, knob 14px `#E6E6EA` with shadow, centre tick 1×11 `rgba(255,255,255,.18)`), `FlSliderRow.qml` and `FlFilmSlider.qml` (add `property string fromLabel` and `property string toLabel`, shown as a 10px `textTertiary` row under the track, hidden when both are empty; `FlFilmSlider` sets `trackPalette: Theme.colorTrackPalette(controlKey)` if it does not already), `Theme.qml`, `ControlsGallery.qml`, `desktop/CMakeLists.txt` (QML list)
- Create: `controls/FlTabBar.qml`, `controls/FlLookStrip.qml`, `controls/FlFadeDots.qml`, `controls/FlBalancePad.qml`, `controls/FlDisclosureRow.qml`, and 4 icon SVGs

**Interfaces:**
- Produces:
  - `FlTabBar { model: [{id, label, icon}]; currentIndex; signal activated(int index) }`. Each pill has `objectName: "inspectorTab_" + id`.
  - `FlLookStrip { looks: engine.developLooks; current: engine.developLook; available: bool; signal picked(string id) }`.
    - Tiles are 52 wide with a 36-tall thumb, radius 7. The selected tile gets a 2px accent ring with a 2px gap, and the label is 10px. The thumb is `image://look/look:<id>?e=<engine.lookTiles["look:"+id]>`, with an `inset` fill until the tile arrives.
    - Each tile has `objectName: "look_" + id`. A caption above reads "Look" and shows "Custom" (`textCaption`) when `current === "custom"`.
  - `FlFadeDots { value: string; available: bool; signal picked(string v) }`: four 18px circles for `stock`/`neutral`/`warm`/`cool`, with tooltips "Film base", "Neutral", "Warm", "Cool". Fills are `#b7aaa2`, `#9a9a9f`, `#d6a35c`, `#7d9ccc`. The current one gets the accent ring. `objectName: "fade_" + v`.
  - `FlBalancePad { warmth: real; tint: real; available: bool; signal moved(real warmth, real tint); signal reset() }` (−100…100 each). It is 96 tall, radius 9. The horizontal gradient runs `#5b86d8`→`#e3a548` and the vertical overlay runs green `#55b071` (bottom) → magenta `#c766bd` (top) at 50% alpha. It has centre hairlines and a 14px ring knob. Drag moves; double-click resets. A caption reads "Warm 6 · Tint 0". `objectName: "balancePad"`.
  - `FlDisclosureRow { title; subtitle; group; open; signal toggled() }`: a 32px row with title 12/400 `text`, the subtitle in `textCaption`, a caret right/down, and an edited dot from `engine.editedGroups[group]`. Its content is the default property, shown when open. `objectName` is set by the user of the row.
  - `Theme.colorTrackPalette` adds the following `{start, middle, end}` entries (temp and tint replace the existing ones):

    | key | start | middle | end |
    |---|---|---|---|
    | `film_exposure_ev` | `#1a1a1c` | `#77777b` | `#f2f2f4` |
    | `temp` | `#5b86d8` | `#8d8d93` | `#e3a548` |
    | `tint` | `#55b071` | `#8d8d93` | `#c766bd` |
    | `light_character` | `#6c6c71` | `#ae8959` | `#f0a640` |
    | `scan_punch` | `#6d6d72` | `#2b2b2e` | `#f4f4f6` |
    | `scan_highlights` | `#9a9a9f` | `#cdcdcf` | `#ffffff` |
    | `scan_shadows` | `#060607` | `#38383b` | `#6a6a6f` |
    | `scan_fade` | `#3a3a3c` | `#79726f` | `#b7aaa2` |
    | `scan_color` | `#8f8f94` | `#d9452e` | `#7a1a10` |
    | `scan_palette` | `#d9a441` | `#9a9aa0` | `#5d8fd0` |
    | `crossover` | `#8d8d93` | `#3a8f97` | `#e48b3c` |
  - Theme tokens: `tabTrackRadius 10`, `tabPillRadius 7`, `tabPillHeight 28`, `tabSelected "#48484C"`, `knobLight "#E6E6EA"`.
  - Icons: `aperture` (Develop), `dots-nine` (Texture), `printer` (Print), `sliders-horizontal` (Tune). Download them from `https://raw.githubusercontent.com/phosphor-icons/core/main/assets/regular/<name>.svg` (MIT, already credited in `LICENSE-phosphor.txt`) and replace `currentColor` with `#ffffff` to match the existing icons.

- [ ] **Step 1: Write the failing gallery script.** Add the new controls to `ControlsGallery.qml`'s list of expectations only. Extend `gallery.script` with `expect:inspectorTab_develop.visible=true`, `expect:balancePad.visible=true`, `expect:look_airy.visible=true` and `expect:fade_warm.visible=true`, then a `shot:` of the gallery.
- [ ] **Step 2: Run** `gallery.script`. Expected: FAIL on the missing objects.
- [ ] **Step 3: Implement** the controls, Theme, icons and slider restyle. Add a gallery instance of each new control.
- [ ] **Step 4: Rebuild Release and rerun `gallery.script`.** Expected: pass. Open the shot and check it against `develop-controls.html`: track 5px, knob 14px, pills 28 tall, no borders.
- [ ] **Step 5: Commit** `feat(desktop): restyled sliders, tab bar, Look strip, fade dots and balance pad`

### Task 4: Inspector shell, top block and Develop tab

**Files:**
- Create: `inspector/FlTopBlock.qml`, `inspector/FlDevelopTab.qml`, `desktop/tests/ui/v2_develop_tab.script`
- Modify: `inspector/FlInspector.qml`, `desktop/CMakeLists.txt`
- Remove (content moves): `FlFilmSection.qml`, `FlExposureSection.qml`

**Interfaces:**
- Consumes: Task 2 properties and methods. Task 3 controls.
- Produces: the layout of `FlInspector`, top to bottom:
  - `FlScope`, as now.
  - `FlTopBlock`, fixed and **not collapsible** (spec §4: "always visible and not collapsible"; the collapsed bar in `other-tabs.html` is not followed). It holds:
    - The film card and picker moved from `FlFilmSection`, keeping `filmCard`, `filmCardName`, `stockPicker` and `stock_<id>`, plus the Strength slider.
    - `placementSegmented`.
    - Film exposure (`film_exposure_ev`, label "Exposure", suffix " EV", ends "Darker · Brighter").
    - `exposureCompareButton` and the comparison row, unchanged.
    - Temperature (`temp`, "Cool · Warm") and Tint (`tint`, "Green · Magenta").
    - Light character (`light_character`, "Lab neutral · As the film saw it").
  - `FlTabBar` with id `inspectorTabs`, `objectName: "inspectorTabs"`, with tabs develop/texture/print/tune.
  - A `StackLayout` of the 4 tabs, each in its own `Flickable` with `FlScrollBar`. All four are instantiated so objectNames resolve.
  - Settings category `inspector`: key `tab` (int, default 0), plus a `bool` per disclosure row. Drop the old `*Open` keys.
- `FlDevelopTab` contents:
  - Row: `FlLookStrip` (picked → `engine.applyDevelopLook`) and an `FlSwitch` "Auto scan" (`scan_auto`, `objectName: "scanAutoSwitch"`).
  - `Component.onCompleted` / `visibleChanged` → `engine.setDevelopLookTilesWanted(visible)`.
  - Group "Tone":
    - Punch (`scan_punch`, "Soft · Punchy")
    - Highlights (`scan_highlights`, "Held · Open")
    - Shadows (`scan_shadows`, "Deep · Open")
    - Fade (`scan_fade`, 0…100, not bipolar), with `FlFadeDots` bound to `scan_fade_color`
  - Group "Color":
    - Color (`scan_color`, "Muted · Dense")
    - Palette (`scan_palette`, "Golden · Cool")
    - Crossover (`crossover`, 0…200, neutral 100, shown as %, "None · Strong")
    - `FlBalancePad` (`scan_balance_warmth`, `scan_balance_tint`; moved → two `setFilmControl` calls, reset → both 0)
  - Availability:
    - Everything is unavailable when `engine.stock === "none"`, with a caption "Choose a film to develop".
    - Color, Palette, Balance and the fade dots are unavailable when `engine.currentStockMonochrome`.
    - Crossover follows its existing availability.

- [ ] **Step 1: Write the failing script** `v2_develop_tab.script`:
  - open, `waitfor` hasImage
  - `click:inspectorTab_develop@0.5,0.5`, `expect:inspectorTabs.currentIndex=0`
  - `stock:` a v2 colour negative id that is already used in `v2_develop_scan.script`
  - `click:look_airy@0.5,0.5` → `expect:engine.developLook=airy`
  - `control:scan_punch=5` → `expect:engine.developLook=custom`
  - `click:fade_warm@0.5,0.5` → `expect:engine.filmControls.scan_fade_color=warm`
  - `dclick:balancePad@0.5,0.5` → `expect:engine.filmControls.scan_balance_warmth=0`
  - `click:balancePad@0.9,0.5` → `expect` warmth > 0 (use the script's numeric compare if it has one; otherwise `expect:balancePad.warmth=80` with the pad's mapping being `(fx-0.5)*200` clamped)
  - `stock:` a monochrome id → `expect:ctl_scan_color.available=false`, `expect:ctl_scan_punch.available=true`
  - `stock:none` → `expect:ctl_scan_punch.available=false`
  - `expect:filmCard.visible=true`, `expect:ctl_film_exposure_ev.visible=true`
  - `click:inspectorTab_tune@0.5,0.5` → `expect:filmCard.visible=true` (the top block stays)
  - `shot:`, `quit`
- [ ] **Step 2: Run it.** Expected: FAIL on `inspectorTab_develop` missing.
- [ ] **Step 3: Implement.** Texture, Print and Tune are placeholder `Item`s for now. Keep the old sections out of `FlInspector`.
- [ ] **Step 4: Rebuild Release and rerun.** Expected: pass. Also rerun `v2_exposure_compare.script`, which should pass with only `click:inspectorTab_*` lines added if needed.
- [ ] **Step 5: Commit** `feat(desktop): inspector top block, tab bar and Develop tab`

### Task 5: Texture, Print and Tune tabs, Earlier adjustments, old sections removed

**Files:**
- Create: `inspector/FlTextureTab.qml`, `inspector/FlPrintTab.qml`, `inspector/FlTuneTab.qml`, `inspector/FlEarlierAdjustments.qml`, `desktop/tests/ui/v2_tune_legacy.script`
- Remove: `FlToneSection.qml`, `FlColorSection.qml`, `FlGrainLightSection.qml`, `FlPrintSection.qml`, `FlFineTuneSection.qml` (and their CMake lines)
- Modify: `FlInspector.qml`, `desktop/CMakeLists.txt`, `EngineController.cpp` (drop the v2 groups listed in Task 2 now unused; drop `applyColorStartingPoint` and its `Q_INVOKABLE` only if no QML or script still calls it)

**Interfaces:**
- Consumes: Task 3 `FlDisclosureRow`. Task 2 groups and `hasLegacyEdits`.
- Produces:
  - **Texture.** Moved from `FlGrainLightSection`, keeping the objectNames `grainDetailButton`, `grainDetailView`, `grainModelSegmented` and `grainAutoSwitch`.
    - The loupe goes at the top.
    - Then Model (Stock / Classic / Correlated) and "Match film speed" (`grain_auto`).
    - Amount (`grain_strength`, "Clean · Gritty"), Size (`grain_size`, "Fine · Coarse") and Character (`grain_roughness`, "Smooth · Rough").
    - Group "Halation": Strength, **Reach** (`halation_threshold`, "Only the brightest · More highlights") and colour (the existing halation color control). Keep `halation_saturation` under it as "Color intensity".
    - Group "Bloom": **Glow** (`bloom`).
  - **Print.** An `FlSwitch` "Print stock", `objectName: "printSwitch"`.
    - Off sets `print_stock` to `"none"`. On restores the last non-none id, or the first print stock. Keep the last id in Settings `inspector/lastPrint`.
    - A print stock card styled like the film card, `objectName: "printCard"`, opening the existing `FlListPopup` (`printPicker`, rows `print_<id>`).
    - Strength (`print_strength`), Contrast (`print_contrast`, "Soft · Hard") and Paper black (`print_black_point`, "Deep · Lifted").
    - Group "Color head": `print_c`, `print_m` and `print_y` as three short sliders in one `Row`, each a third of the width minus gaps. Labels "Cyan", "Magenta", "Yellow"; no end labels.
    - Everything below the switch is unavailable when off.
  - **Tune.**
    - Group "Finish": Brightness (`exposure`, suffix " EV"), Contrast (`contrast`) and Saturation (`saturation`), always visible.
    - Then `FlDisclosureRow`s, each with `objectName: "tuneRow_" + id`:
      - `tone` "Tone" / "Highlights, shadows, whites, blacks" holds highlights, shadows ("Shadow detail"), whites, blacks ("Shadow depth"), midtones and `rendered_input`.
      - `detail` "Detail" / "Sharpening, clarity, dehaze" holds texture, clarity, dehaze, sharpness and sharpness_mask.
      - `mixer` "Color mixer" / "HSL" holds vibrance plus `hslSegmented` and the HSL sliders.
      - `grade` "Color grading" / "Wheels" holds the `wheel_*` wheels and the cg lum/balance/blending sliders.
      - `film_color` "Film color detail" / "7 families, crossover" holds the film color detail block, `cg_crossbalance` and the tone swatches, keeping `pickFilmColor`, `characterFamilyWarm/Cool`, `characterZone` and `character_*`.
    - `FlEarlierAdjustments` (row id `legacy`, "Earlier adjustments", subtitle "From older edits"):
      - Visible only when `engine.hasLegacyEdits`; closed by default.
      - Holds sliders for the 7 legacy keys under their existing labels and a Reset button (`objectName: "legacyReset"`, `engine.resetControlGroup("legacy")`).
      - Balanced/Rich/Soft is not shown. It only ever wrote `contrast` (now in Finish) and `emulsion_color_density` (in this group).

- [ ] **Step 1: Write the failing script** `v2_tune_legacy.script`:
  - open, `waitfor`
  - `click:inspectorTab_tune@0.5,0.5`
  - `expect:tuneRow_legacy.visible=false`
  - `control:highlight_color_hold=20` → `expect:tuneRow_legacy.visible=true`
  - `click:tuneRow_legacy@0.5,0.1`
  - `click:legacyReset@0.5,0.5` → `expect:engine.filmControls.highlight_color_hold=0`, `expect:tuneRow_legacy.visible=false`
  - `control:film_contrast=15` → `expect:tuneRow_legacy.visible=true`, then `open:${SAMPLE_B}`, `waitfor` → `expect:tuneRow_legacy.visible=false` and `expect:inspectorTabs.currentIndex=3`, then `open:${SAMPLE_A}`, `waitfor` → `expect:tuneRow_legacy.visible=true`
  - `click:inspectorTab_print@0.5,0.5`, `click:printSwitch@0.5,0.5` → `expect:engine.filmControls.print_stock` is not `none` (`expect:printCard.visible=true`, `expect:ctl_print_strength.available=true`)
  - `click:printSwitch@0.5,0.5` → `expect:engine.filmControls.print_stock=none`
  - `click:inspectorTab_texture@0.5,0.5`, `expect:grainDetailButton.visible=true`, `expect:ctl_halation_threshold.visible=true`
  - `quit`
- [ ] **Step 2: Run it.** Expected: FAIL on `tuneRow_legacy` missing.
- [ ] **Step 3: Implement.** Move the content out of the old sections, then delete them.
- [ ] **Step 4: Rebuild Release and rerun.** Expected: pass. Run desktop ctest (6/6).
- [ ] **Step 5: Commit** `feat(desktop): Texture, Print and Tune tabs with Earlier adjustments`

### Task 6: UI script migration and docs

**Files:**
- Modify: every script that clicks or expects inspector objects: `gallery`, `v2_character_palette`, `v2_color_picker`, `v2_coverage`, `v2_exposure_compare`, `v2_grain_loupe`, `v2_halation_color`, `v2_inspector`, `v2_inspector_color`, `v2_inspector_lr`, `v2_inspector_persist_a/b`, `v2_polish`
- Remove: `v2_color_starting_points.script` (feature removed from the panel), `v2_finish_shared.script` (the shared duplicates are gone, per spec §5). Replace them with `v2_tune_legacy` and `v2_develop_tab`.
- Modify: `desktop/DESIGN.md`, `docs/filmlab-guide/application-controls.md`

**Interfaces:** none new.

- [ ] **Step 1: Run every v2 script once.** Grep `desktop/tests/ui/*.script` for the objectNames removed in Tasks 4-5 (`finish_`, `colorStartingPoint`, section headers) and list the scripts that fail. Expected: the failures are limited to the files above.
- [ ] **Step 2: Fix each script.**
  - Add `click:inspectorTab_<tab>@0.5,0.5` before an interaction.
  - Rename objects that moved.
  - Change `resetControlGroup=` names to the Task 2 groups.
  - Change `v2_inspector_persist_a/b` to persist `inspector/tab` instead of the section open keys.
  - Assertions about removed behaviour are deleted, not weakened. List each deleted assertion in the commit body.
- [ ] **Step 3: Update `DESIGN.md`.**
  - Principle 2 becomes "one row of icon tabs in the inspector; never tab rows inside tab rows".
  - Remove "pill tab rows" from the retired list and add a **Tab bar** component entry with the Global Constraints values.
  - Slider row: 5px track, 14px `#E6E6EA` knob, end labels, gradient tracks.
  - New component entries for the Look strip, fade dots, balance pad and disclosure row.
  - Update the inspector section entry so tabs hold groups (caption 11/600) and Tune holds disclosure rows.
- [ ] **Step 4: Update `application-controls.md`.**
  - Panel layout (top block, tabs, what lives where).
  - Looks (table, "Custom", exposure offset rule).
  - Earlier adjustments.
  - Auto scan on for new edits.
- [ ] **Step 5: Rebuild Release and run all 51−2+2 UI scripts.** Expected: every one passes. Run desktop ctest. Expected: 6/6. **Commit** `test(desktop): UI scripts for the tabbed inspector; docs: tabs supersede the single column`

## Done when

- Engine ctest: unchanged (only the 4 failures that were already there).
- Desktop ctest: 6/6.
- All UI scripts pass.
- Release is rebuilt.
- The user has seen the app with the new inspector (Phase 4 starts from there).
