# Velvia 100 Profile Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Velvia 100 renders through the reversal stage from Fuji's AF3-202E curves. Its colour character is documented and then fitted against a Velvia 100 photo corpus drawn from Commons and Openverse.

**Architecture:** The plan only adds data and tooling. There are no engine changes.
- A `reversal_density` block in `velvia_100.yaml` switches the stock onto the existing reversal stage.
- The two K64 research tools are reused:
  - the datasheet tool gains a `velvia_100` sheet;
  - the reference-metrics tool is generalised to work per stock and gains an Openverse source.
- The colour is fitted in `velvia_100.yaml` only.

**Tech Stack:** Python 3.13 (PyMuPDF, numpy, Pillow), C++ engine tests (`dfee_tests`), bash render script.

**Spec:** `docs/superpowers/specs/2026-12-13-velvia100-profile-design.md`

## Global Constraints

- **Branch:** `feat/velvia100-profile`, cut from `perf/interactive-rendering`.
- **Data source:** Fujifilm AF3-202E (2005), Velvia 100 [RVP100] bulletin, page 8. Saved at `test-outputs/velvia100-research/src/bulletin.pdf` from `https://archive.org/download/manualsonline-id-8a2be063-a576-9414-fd21-a085127eed70/8a2be063-a576-9414-fd21-a085127eed70.pdf`. The PDF itself is not committed.
- **Aim convention:** each layer's aim is its own clear film + 1.0 (`AIM_ABOVE_CLEAR`), as for K64.
- **Saturation boost:** never change `hue_saturation_response.saturation_boost` in either Velvia stock, and never edit the `test_core` Velvia ordering assertions.
- **Goldens:** never rebaseline. The preview goldens use Velvia 50.
- **Corpus sources:** only the Commons MediaWiki API and the anonymous `https://api.openverse.org/v1/images/` (≤240 results per query). Use a polite user agent `FilmLabResearch/0.1 (research script)` and backoff on 429. Thumbnails are measured and then discarded; only metadata and metrics are committed.
- **Corpus exclusions:**
  - cross-processing: `xpro|cross.?process|c-?41`;
  - other films: `100f|rvp100f|velvia ?50|rvp50|provia|astia`;
  - heavy editing: the existing `EDITED` pattern.
- **Faithful reproduction, including faults:**
  - skin red-orange;
  - shade magenta/purple;
  - skies dense blue.
- **Never:**
  - milky shadows or a fog lift;
  - clear film rendering tinted;
  - "more saturation" scaled up from Provia.
- **No accuracy claims.**
- **Outputs:**
  - research outputs under `test-outputs/velvia100-research/` (1 GiB research budget);
  - review renders are ~1024 px preview JPEGs named `velvia_100_<subject>.jpg`.
- **Commits:**
  - never add Co-Authored-By lines;
  - stage only this plan's files (never `stock-character-axes-v1.md`, the two root JPEGs or `test-outputs/`);
  - never merge or push without asking.
- **Tests:** `ctest -C Release -R "dfee_tests$"` in `cpp_engine/out/build/windows-msvc-vcpkg`. Rebuild Release first.

## Review Focus

1. **The dash-dot (G) and dashed (B) curves arrive as many short segments.** If they are joined wrongly, a layer goes missing or its colour label is swapped. Expected: three monotone curves, with the dense end ordered G > B > R, about 3.8 / 3.7 / 3.35. The Task 1 engine test checks that order.
2. **Grey and clear film must project neutral, and clear film must be white.** Task 1 adds `velvia_100` to `test_reversal_clear_film_is_white`.
3. **Velvia 100F, Velvia 50 or cross-processed photos can leak into the corpus through loose tags.** The Task 2 self-test checks the filter on titles that should and shouldn't pass.
4. **Commons files that were themselves imported from Flickr show up twice, once from each source.** Task 2 de-duplicates by Flickr photo id, which the self-test checks.
5. **Openverse's anonymous rate limit, or a dead thumbnail URL, can abort the corpus run and lose work.** Expected: skip the item and record the error count. The Task 2 corpus step reports `failed: N`, and the run continues.

---

### Task 1: Velvia 100 Reversal Density From AF3-202E

**Files:**
- Modify: `tools/reversal_datasheet_data.py` (the `SHEETS` dict, and dashed-segment joining in `polylines` if needed)
- Modify: `profiles/stocks/velvia_100.yaml` (append a `reversal_density` block)
- Create: `docs/film-look-development/velvia100-reversal-data.md`, `docs/film-look-development/velvia100-reversal-data-overlay.png`
- Test: `cpp_engine/tests/test_core.cpp` (`test_reversal_stock_tables_load`, `test_reversal_clear_film_is_white`)

**Interfaces:**
- Consumes: `python tools/reversal_datasheet_data.py STOCK PDF OVERLAY_PNG`, which prints a `reversal_density:` YAML block; and `dfee::load_reversal_density_tables(profile) -> std::optional<ReversalDensityTables>`.
- Produces: `velvia_100.yaml` with `reversal_density.{log_h,red,green,blue,aim,crosstalk}`. On filmic_v5, `velvia_100` now runs the reversal stage.

- [ ] **Step 1: Cut the branch** `git checkout -b feat/velvia100-profile`.
- [ ] **Step 2: Write the failing tests.**
  - In `test_reversal_stock_tables_load`, add:
    ```cpp
    const auto v100 = dfee::load_reversal_density_tables(dfee::load_film_stock_profile(stocks / "velvia_100.yaml"));
    check(v100.has_value(), "Velvia 100 carries data-sheet tables");
    if (v100) {
        const auto& d = v100->mirrored.density;   // back() is the dense (unexposed) end
        check(d[1].back() > d[2].back() && d[2].back() > d[0].back(), "Velvia 100 D-max order G > B > R (AF3-202E)");
        check(std::abs(d[1].back() - 3.8F) < 0.15F && std::abs(d[0].back() - 3.35F) < 0.15F, "Velvia 100 D-max matches the sheet");
    }
    ```
  - In `test_reversal_clear_film_is_white`, extend the stock list to `{"kodachrome_64", "ektachrome_100", "velvia_100"}`.
- [ ] **Step 3: Build and run.** Run `cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release`, then dfee_tests. Expected: FAIL on "Velvia 100 carries data-sheet tables". The clear-film test dereferences the missing optional, so it may abort; either failure counts as RED.
- [ ] **Step 4: Add the `velvia_100` entry to `SHEETS`.**
  - **Source:** `"Fujifilm AF3-202E (2005), FUJICHROME Velvia 100 Professional [RVP100] Product Information Bulletin, page 8"`, with `page: 7`.
  - **Frames:** take `curves_frame` and `dyes_frame` from the page's tick/grid drawings, as the K64 comments do.
    - `curves_axes`: x from the tick labels (−3.0..1.0 labelled; the frame's left edge may be −3.5), D 0..4.0.
    - `dyes_axes`: 400..700 nm (check the right edge), D 0..1.0 plus the frame top.
  - **Curve order:** `curve_order_by_dmax: ("green", "blue", "red")`.
  - **Exclusions:** keep the legend's three short lines (bottom-left, inside the frame) out of the curve set, by `min_items` or by excluding the legend box.
  - **Dashed curves:** if they come back as more than 3 polylines, merge segments that share a dash pattern into one path, sorted by x.
- [ ] **Step 5: Run the tool.**
  `python tools/reversal_datasheet_data.py velvia_100 test-outputs/velvia100-research/src/bulletin.pdf docs/film-look-development/velvia100-reversal-data-overlay.png`
  - Expected: it prints a block, with the dense ends near R 3.35, G 3.8, B 3.7 and clear film near 0.12.
  - Open the overlay. Every sample dot must sit on its printed curve. If not, fix the frame and repeat.
- [ ] **Step 6: Append the block to `velvia_100.yaml`.** Write `velvia100-reversal-data.md` in the shape of `ektachrome100-reversal-data.md`:
  - the source and URL;
  - how it was read;
  - the D-max and clear-film table;
  - the aim;
  - the crosstalk;
  - the limits: a 2005 sheet; "general production runs"; Status A.
- [ ] **Step 7: Run dfee_tests.** Expected: PASS, with `test_reversal_stock_tables_load passed (3 stocks)`. The existing Velvia ordering assertions must still pass.
- [ ] **Step 8: Commit.**
  `git add tools/reversal_datasheet_data.py profiles/stocks/velvia_100.yaml docs/film-look-development/velvia100-reversal-data* cpp_engine/tests/test_core.cpp`
  `git commit -m "feat(profiles): Velvia 100 reversal density from Fujifilm AF3-202E"`

### Task 2: Velvia 100 Reference Corpus (Commons + Openverse)

**Files:**
- Modify: `tools/reversal_reference_metrics.py`
- Create: `docs/film-look-development/velvia100-reference-register.json`, `docs/film-look-development/velvia100-reference-metrics.json`

**Interfaces:**
- Consumes: the existing `measure(rgb) -> dict`, `aggregate(items) -> dict`, `select(items, total) -> list`, `_fetch(url) -> bytes` and `_api(params) -> dict`. Do not change `measure()`, so K64 and V100 metrics stay comparable.
- Produces:
  - **`FILMS: dict[str, dict]`**, keyed `kodachrome_64` and `velvia_100`. Each entry has:
    - `film_re`, the regex that must match;
    - `exclude_re`, matched against title, description and tags;
    - `commons_queries`, a list of search strings;
    - `openverse_queries`, a list of queries.
    For `velvia_100`:
    - `film_re`: `velvia\s*100(?!\s*f)|rvp\s*100(?!\s*f)|fujivelvia100`
    - `commons_queries`: `['"Velvia 100"']`
    - `openverse_queries`: `["velvia 100", "velvia100", "rvp100", "fuji velvia 100", "fujichrome velvia 100", "velvia 100 slide"]`
    - `exclude_re`: the Global Constraints exclusions.
  - **`openverse_items(query: str) -> list[dict]`** pages through `page_size=20` up to the limit and maps each result to the register item shape:
    - `source`, `title`, `creator`, `licence`, `licence_url`, `url` (`foreign_landing_url`);
    - `image_url`, taken from the result's `thumbnail` endpoint;
    - `tags`, `flickr_id`.
  - **`flickr_id(url: str) -> str | None`** reads the numeric id from `flickr.com/photos/<user>/<id>` and from Commons descriptions that cite Flickr.
  - **`eligible(item: dict, film: dict) -> bool`** returns true when `film_re` matches and `exclude_re` doesn't, and the item isn't edited.
  - **CLI:**
    - `register --stock STOCK OUT`
    - `corpus --stock STOCK REGISTER WORK OUT`
    - The old positional forms keep working for K64.

- [ ] **Step 1: Write the failing self-test cases.** Add to `self_test()`:
  ```python
  v = FILMS["velvia_100"]
  assert eligible({"title": "Velvia Badlands (Velvia 100)", "tags": ["645"]}, v)
  assert eligible({"title": "GF670W+ RVP100", "tags": []}, v)
  assert not eligible({"title": "Morning, Velvia 100F", "tags": []}, v)
  assert not eligible({"title": "Velvia 100 xpro", "tags": ["crossprocessed"]}, v)
  assert not eligible({"title": "Lake", "tags": ["velvia50", "velvia 100"]}, v)
  assert flickr_id("https://www.flickr.com/photos/someone/5340216871/") == "5340216871"
  items = [{"flickr_id": "1", "source": "commons"}, {"flickr_id": "1", "source": "openverse"}, {"flickr_id": None, "source": "commons"}]
  assert len(dedupe(items)) == 2 and dedupe(items)[0]["source"] == "commons"
  ```
  This needs **`dedupe(items: list[dict]) -> list[dict]`**: keep the first item for each `flickr_id`, with Commons first, and keep every item that has no id.
- [ ] **Step 2: Run** `python tools/reversal_reference_metrics.py --self-test`. Expected: FAIL with `NameError: FILMS`.
- [ ] **Step 3: Implement the interfaces above.**
  - Move the K64 regex and query into `FILMS["kodachrome_64"]`.
  - The register output records `{"stock", "sources": {...query lists...}, "dropped": {"excluded": n, "duplicate": n}, "items": [...]}`.
  - `select()` caps the landscape subject at 40% for `velvia_100`. The K64 caps stay as they are.
- [ ] **Step 4: Run the self-test.** Expected: `self-test passed`.
- [ ] **Step 5: Build the register.** Run `python tools/research_storage.py status` first. Then:
  `python tools/reversal_reference_metrics.py register --stock velvia_100 docs/film-look-development/velvia100-reference-register.json`
  - Expected: Commons ≥ 30 and Openverse ≥ 200 eligible items after dedupe.
  - Record the counts in the ledger. If Openverse is under 100, ledger a ruling and continue with what was found.
- [ ] **Step 6: Run the corpus.** Launch it through `python tools/research_storage.py run --output test-outputs/velvia100-research/corpus -- python tools/reversal_reference_metrics.py corpus --stock velvia_100 docs/film-look-development/velvia100-reference-register.json test-outputs/velvia100-research/corpus docs/film-look-development/velvia100-reference-metrics.json`.
  - Measure the whole eligible set, with no `select()` subsample, in up to 400 subject-balanced items.
  - Report `aggregate()` overall and per source (`by_source: {commons, openverse}`), plus `failed: N`.
  - Expected: the metrics JSON is written, and failures stay under 10%.
  - Delete the downloaded thumbnails after measuring. Run `research_storage.py status` afterwards.
- [ ] **Step 7: Commit.**
  `git add tools/reversal_reference_metrics.py docs/film-look-development/velvia100-reference-*.json`
  `git commit -m "research: Velvia 100 reference register and metrics (Commons + Openverse)"`

### Task 3: Velvia 100 Colour Character Guide

**Files:**
- Create: `docs/scene-to-film/velvia100-color-character-guide.md`

**Interfaces:**
- Consumes: the AF3-202E text (pages 1–7) and curves; the Task 1 data note; the Task 2 metrics, especially per-family chroma, lightness and hue share, and the Commons-vs-Openverse disagreement.
- Produces: the failure criteria that Task 4 judges against, as a list headed `## Failure Criteria`.

- [ ] **Step 1: Research.**
  - Read the bulletin's text pages: its colour claims and its exposure and filter advice.
  - Run web searches for published Velvia 100 comparisons against Velvia 50, 100F and Provia: hue biases, skin, greens, blues, shade casts.
  - Use primary or established reviews. Record each source as a URL with a one-line claim.
- [ ] **Step 2: Write the guide** in the K64 guide's structure:
  - **Intent.**
  - **Evidence and limits.**
  - **Film behaviour:** the curve shape from the Task 1 data and the dye crosstalk.
  - **A section for each family:** reds, oranges, yellows, greens, cyans, blues, violets, magentas, earth, skin, neutrals.
  - **Exposure and lighting.**
  - **`## Failure Criteria`:** 6–10 checkable statements, for example "greens never turn olive or neon-yellow", "clear sky blue stays blue, not cyan", "neutrals in open shade may go magenta but mid-grey in sun stays neutral".
  - **Source register.**
  - State the faithful-with-faults choice, and its faults, explicitly.
- [ ] **Step 3: Verify.** Every family section cites at least one source or metric, and every criterion can be judged on the review sheet. Re-read with that check in mind.
- [ ] **Step 4: Commit.**
  `git add docs/scene-to-film/velvia100-color-character-guide.md`
  `git commit -m "docs: Velvia 100 colour character guide"`

### Task 4: Fit Velvia 100 Colour and Review

**Files:**
- Modify: `profiles/stocks/velvia_100.yaml`. Allowed fields: `authored_character.default_edit_json`, `color_response`, `hue_chroma_gain`, `crossover`, `density`, `compression`, `color_character`, and `hue_saturation_response` except `saturation_boost`.
- Modify: `docs/scene-to-film/velvia100-color-character-guide.md` (an Implementation State section)
- Create: `docs/film-look-development/velvia100-reversal-review-01.md`

**Interfaces:**
- Consumes:
  - `test-outputs/k64-review/render.sh STOCK OUTDIR [FILES]`, which writes the 19 preview JPEGs named `<stock>_<subject>.jpg`;
  - the scratch `compare.py`. Copy it into `test-outputs/velvia100-research/compare.py` and point it at the V100 metrics JSON.
  - Task 3's `## Failure Criteria`.

- [ ] **Step 1: Render the before set.**
  - Stash the `reversal_density` block (cut it temporarily).
  - Render `before`, then restore the file with `git checkout -- profiles/stocks/velvia_100.yaml`.
  - Render `r0` with the reversal stage.
  - Output dirs: `test-outputs/velvia100-research/{before,r0}`. Run `compare.py` on each.
- [ ] **Step 2: Rounds r1..r4 (at most).** Each round:
  - edit the allowed fields;
  - render;
  - compare;
  - check the sheet against every failure criterion.
  Stop when the criteria hold and the remaining deltas are explained by scan flare or muting. Ledger each round's change and its key deltas. A delta that could only close by lifting shadows is not closed.
- [ ] **Step 3: Run dfee_tests.** Expected: PASS, including the Velvia ordering assertions and the shared `saturation_boost`.
- [ ] **Step 4: Write `velvia100-reversal-review-01.md`** in the shape of the K64 review:
  - what was compared;
  - limits;
  - a metrics table (corpus overall, Commons, Openverse, before, r0, final);
  - the round changes;
  - the failure criteria with a verdict each;
  - evidence paths.
  Add Implementation State to the guide.
- [ ] **Step 5: Commit.**
  `git add profiles/stocks/velvia_100.yaml docs/scene-to-film/velvia100-color-character-guide.md docs/film-look-development/velvia100-reversal-review-01.md`
  `git commit -m "feat(profiles): Velvia 100 colour character fitted to reference metrics"`
