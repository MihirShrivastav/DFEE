# Tablet-style inspector Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Restyle the v2 inspector to the approved tablet design: five tabs (Film first), 30px bar sliders with washes and a frosted fill, grey switch, refined segments, look ring, fade row and balance pad.

**Architecture:** QML only. `Theme.qml` gains the darker tokens and `washFor(key)`/`directionWords(key)`; `FlSlider` draws the bar (wash, fill, handle) and `FlSliderRow` puts label/value inside it, so every slider changes in one place. The fixed `FlTopBlock` becomes `FlFilmTab`, a sibling page of the other four.

**Tech Stack:** Qt 6.8 Quick (QML), UiScript runner (`desktop/tests/run_ui.ps1`), qmllint.

**Spec:** `docs/superpowers/specs/2026-12-04-tablet-inspector-design.md`

## Global Constraints

- Colours only from `Theme.qml`; no MultiEffect (draws nothing offscreen).
- Keep objectNames: `ctl_<key>`, `slider_<key>`, `filmCard`, `filmCardName`, `placementSegmented`, `exposureCompareButton`, `exposureComparison<N>`, `scanAutoSwitch`, `fade_<value>`, `balancePad`, `developLooks`, `look_<id>`, `inspectorTabs`, `inspectorTab_<id>`, `inspectorFlick`, tab pages `developTab/textureTab/printTab/tuneTab`; new `filmTab`, `inspectorTab_film`.
- Slider behaviour unchanged (absolute click, precision modifiers, double-click reset, arrows, Esc).
- No capitals in UI text; Phosphor icons only.
- Rebuild Release after changes: `cmake --build desktop/out/build --config Release` (re-run `cmake desktop/out/build` when qml files are added/removed).

## Review Focus

1. A slider at a range end (value = from/to) keeps its handle inside the bar and the fill visible.
2. Unavailable sliders (`available=false`) read as dimmed and ignore clicks.
3. The narrow C/M/Y bars (~85px) don't overlap label and value.
4. A stored old tab index (0..3 = develop..tune) reopens the same tab after the upgrade.
5. Fade colour row hides at Fade 0 without losing the stored colour.

---

### Task 1: Theme tokens and the bar slider

**Files:** Modify `desktop/qml/v2/Theme.qml`, `controls/FlSlider.qml`, `controls/FlSliderRow.qml`, `controls/FlFilmSlider.qml`, `ControlsGallery.qml`; Test `desktop/tests/ui/gallery.script`.

**Interfaces — Produces:**
- Theme: surfaces `canvas #0c0c0e`, `panel #131315`, `well #1a1a1d`, `wellHover #1e1e22`, `raised #222226`, `segmentSelected #2c2c31`, `highlight #0bffffff` (top hairline); text `text #ededf0`, `textSecondary #9d9da3`, `textTertiary #66666c`, `labelEdited #d6d6db`; `barHeight 30`, `barRadius 9`, `fillRadius 7`, `handle #5f5f66`, `handleEdited #8a8a91`, `fillTop #13ffffff`, `fillBottom #0bffffff`, `fillEdge #1cffffff`; switch `switchOff #2a2a2e`, `switchOn #48484e`, `switchKnob #d4d4d9`; `lookRing #d9f0f0f4`; type `fontLabel 11`, `fontGroup 10.5→11 (int: 11)`, `fontTiny 10`, `fontTab 10`.
- `Theme.washFor(key) -> [[pos,color] x5] | null` — stops with each side fading to its own hue at alpha 0 at the neutral point; null for tone keys.
- `Theme.directionWords(key) -> [negWord,posWord] | null` for temp (Cool/Warm), tint (Green/Magenta), scan_palette (Golden/Cool), halation_color (Red/Amber), print_c/m/y (Red/Cyan, Green/Magenta, Blue/Yellow).
- `FlSlider.wash`, `FlSlider.edited` properties; FlSliderRow keeps its API (`fromLabel/toLabel` accepted, no longer drawn) and adds `words`.

- [ ] Step 1: gallery.script — assert the bar form: `expect:slider_film_contrast.height=30` and keep the existing click → 150 check. Run, expect FAIL (height 18).
- [ ] Step 2: implement tokens + bar; handle x = fill end − 6·dir, clamped [6, width−6]; on neutral at neutral pos.
- [ ] Step 3: qmllint + build + gallery.script PASS; shot gallery for a visual check.
- [ ] Step 4: commit `feat(desktop): bar sliders with washes and a frosted fill`.

### Task 2: Switch, segmented, tabs, look ring, fade row, balance pad

**Files:** Modify `controls/FlSwitch.qml`, `FlSegmented.qml`, `FlTabBar.qml`, `FlDevelopLookStrip.qml`, `FlFadeDots.qml`, `FlBalancePad.qml`.

- FlSwitch: 30px well row, 26×15 grey switch (no accent).
- FlSegmented: 28px well, selected `segmentSelected`, 11px text; `stretch` property makes segments fill width.
- FlTabBar: no track; icon 15 over `fontTab` label, selected `raised` tile; height 44.
- Look ring: `lookRing`, 1.5px gap, 1px ring.
- FlFadeDots → a 24px segmented row of 4 (dot + name), same objectNames `fade_<value>` and `picked(value)`.
- FlBalancePad: 72px; side/top radial-like washes via gradients (alpha ~.45), dark centre pool, 7px knob; label "Balance" + caption inside (`caption` now the single dominant direction, e.g. "Warm 6", "Neutral").

- [ ] Step 1: gallery.script still clicks `fade_warm`, `balancePad` (warmth 80 at 0.9) and `gallerySwitch`; run after changes, PASS.
- [ ] Step 2: commit `feat(desktop): grey switch, quiet segments, icon tabs, fade row, brighter balance pad`.

### Task 3: Five tabs with Film first

**Files:** Rename `inspector/FlTopBlock.qml` → `inspector/FlFilmTab.qml`; modify `FlInspector.qml`, `FlDevelopTab.qml`, `FlTextureTab.qml`, `FlPrintTab.qml`, `FlTuneTab.qml`, `desktop/CMakeLists.txt` (qml list); scripts `v2_develop_tab`, `v2_inspector`, `v2_inspector_persist_a/_b`, `v2_tune_legacy`, any with `inspectorTabs.currentIndex` or `topBlock`.

- Inspector: scope, sticky tab bar, then one page; tabs `film, develop, texture, print, tune`. Settings `tabId` (string, default "film"); if empty, map legacy int `tab` 0..3 → develop..tune.
- Film tab: card 50px (art 34, 12px title, 10px caption), Strength, then group "Exposure" (Exposure, placement segmented stretched + compare icon button), group "White balance" (Temperature, Tint, Light character). Compare is an icon button (`exposureCompareButton`).
- Develop: Looks, Auto scan row, Tone (Punch, Highlights, Shadows, Fade + fade row when Fade>0), Color (Color, Palette, Crossover, Balance pad). Page spacing 5, group gap 14.
- Other tabs: spacing 5 between bars, groups as in Develop.
- Scripts: indices shift +1 (develop=1 … tune=4); develop_tab sets `control:scan_fade=30` before clicking `fade_warm`; `filmCard.visible` now true only on the Film tab.

- [ ] Step 1: update scripts to the new indices/expectations; run `v2_develop_tab`, expect FAIL.
- [ ] Step 2: implement; run the inspector scripts (develop_tab, inspector, persist_a→b, tune_legacy, coverage, develop_looks, polish, inspector_lr with harness) PASS.
- [ ] Step 3: commit `feat(desktop): everything in tabs, Film first`.

### Task 4: Docs and full run

- [ ] Update `desktop/DESIGN.md` (tokens, bar slider, switch, tabs, fade row, pad, type) and `docs/filmlab-guide/application-controls.md` (Film tab).
- [ ] Full UI run with harness; ctest. Commit `docs(desktop): tablet inspector`.
