# Black-and-White Negative Stage And V2 Profiles (Tri-X 400, T-Max 100, HP5 Plus): Design

Date: 2026-12-20. Branch: a new branch from `feat/kodachrome-25`.

## Intent

The 11 black-and-white stocks render acceptably but are hand-authored:
- a gamma, latitude, toe and shoulder per stock, fed to a generic negative curve built from
  the latitude alone;
- three fixed R/G/B weights for the grey conversion;
- Push/Pull as the same multipliers for every stock (+12 % gamma per stop, harder shoulder,
  earlier toe).

The user wants black-and-white brought to the "v2" standard the slide films reached:
manufacturer data where it exists, measured reference corpora, a fit on the 19-photo review
set, and a review record. For black-and-white the work is in tone, not colour. The film's
character is:
- the shape of its curve (toe, straight line, shoulder);
- its contrast at a given development;
- how it responds to under- and overexposure;
- how push and pull development change it;
- how its spectral sensitivity turns colours into greys (skies, skin, reds, foliage).

Three representative stocks go first:
- **Kodak Tri-X 400.** The classic punchy cubic-grain film.
- **Kodak T-Max 100.** Modern tabular grain, a long straight curve.
- **Ilford HP5 Plus.** Softer, very tolerant, the most-pushed film.

The other eight stocks keep today's path and borrow the method later.

## Goals

1. **A black-and-white negative stage driven by data-sheet curves.** Scene exposure becomes
   negative density through the stock's characteristic curve at its development time. A scan
   then turns density into a positive.
2. **Push and pull come from development.**
   - The Push/Pull control selects a development time.
   - The density curve for that time comes from the data sheet's curve family, interpolated
     between the published times.
   - Pushing raises contrast mainly in the mid and upper scale and adds little shadow
     density, because that is what the published families show.
3. **Exposure behaviour falls out of the curve.**
   - Underexposure puts shadows into the toe, so they lose separation and stay flat even
     after Auto scan prints the negative back.
   - Overexposure moves highlights up the curve. Where the stock has a shoulder (Tri-X) they
     compress; where the line runs straight (T-Max 100) they hold.
4. **Grey conversion from spectral sensitivity.** Each stock's three grey weights are
   derived from its published spectral sensitivity. This replaces today's authored weights,
   which use the same fields.
5. **V2 profiles for the three stocks**, each with:
   - a data note;
   - reference corpora (Openverse/Commons and Lomography, normal and pushed);
   - a tone guide with failure criteria;
   - a fit of at most 4 rounds on the review set, plus an exposure and push sweep;
   - a review record.

## Non-Goals

- The other eight monochrome stocks: Delta 100/400/3200, Acros 100, Pan F Plus 50, FP4 Plus,
  T-Max 400 and Eastman Double-X. They stay byte-identical on today's path.
- Developer choice in the UI. Each stock uses one reference developer, recorded in its data
  note.
- Silver-gelatin print or paper grade modelling, toning, lith or cross-processing.
- Chromogenic black-and-white (XP2, BW400CN).
- A grain engine rebuild. Grain keeps its stage; only stock values may be re-fitted
  (granularity from the data sheets where published).
- Spectral rendering per pixel. Spectral data is used offline, to derive three weights.
- New inspector controls.

## Anti-Goals (a technically working result that still fails)

- **Milky blacks.** Underexposure and Shadow Lift must never fog the blacks. A thin negative
  printed back shows flat, grainy shadows, not a grey veil (memory: shadow lift, no milky
  haze).
- **Push as a contrast slider.** If pushing only steepens the whole curve evenly, it has
  ignored the data. Shadows must stay thin when pushed.
- **Auto scan undoing push.** A pushed negative is contrastier, and a lab print of it shows
  that. Auto scan recentres exposure only. It never normalises contrast.
- **"Digital black-and-white."** A plain luminance conversion with an S-curve. Stocks must
  differ visibly in how they render skies, skin and reds, and in their tonal shape.
- **Fitting to one photograph,** to a scanner's or a user's edit, or to the old profile.

## Constraints

- **Evidence discipline** (memory: filmlab-evidence-discipline). Every number is labelled:
  manufacturer data, derived, inferred (HP5's push, see below), measured here, or authored.
  No claim of accuracy or parity with real film.
- **Research before reinvention** (AGENTS.md). Use established methods and record the reuse
  decision for each:
  - the existing monotone table machinery (`print_density_at`,
    `ReversalDensityTables`, `tools/reversal_datasheet_data.py`);
  - the existing negative stage and Auto scan;
  - a published spectral upsampling of sRGB for the weights. Candidate: Mallett & Yuksel
    2019, in the `colour-science` package, BSD-3. Verify the licence and API before use.

  No custom solver without approval.
- **Research runs take at most about 5–6 minutes each** (memory: research runs under six
  minutes): roughly 150 items, short pauses, one request at a time. Ask before anything
  longer.
- **Storage and licensing** as for the slide corpora. Runs go through
  `tools/research_storage.py`. Only links, metadata and metrics are kept for Lomography and
  other non-CC sources.
- **Old tests.** Profile upgrades are not bound by old goldens or assertions (memory: new
  profiles ignore old tests). Report failures and never rebaseline silently. The other eight
  monochrome stocks and all colour stocks must stay byte-identical.
- **Interactive speed.** The stage is per-pixel table lookups, no slower than today's
  negative stage in the 1024 px preview.
- **Release builds** after desktop changes. Offscreen UI scripts only.

## Approaches Considered

Chosen by the user: **A**.

- **A. Data-sheet curve families drive the film (chosen).** Trace each stock's characteristic
  curves at each published development time into tables. Push and pull select or blend
  curves, and exposure behaviour falls out of the toe and shoulder. Grey weights come from
  spectral sensitivity, and fits are checked against tone corpora. Needs a table-driven
  black-and-white negative stage.
- **B. Re-author today's parameters from the data sheets.** No engine change, but the curve
  shape stays the generic latitude formula, and push stays a uniform multiplier.
- **C. One traced curve, plus the contrast-against-time chart for push.** Real normal-curve
  shape, but push only scales slope and misses how the toe changes.

**Third stock.** HP5 Plus was kept over T-Max 400, by the user's choice, although Ilford
publishes only one curve (see Data).

## Data (verified 2026-12-20)

| | Curve families | Contrast-against-time | Spectral | Push times | Figures |
|---|---|---|---|---|---|
| **Tri-X 400**, Kodak F-4017 (2016) | D-76 6/8/10/12 min (35 mm, 120); T-Max dev 6/7/9/11 min (35 mm, 120) | 7 developers | 2 curves (D 0.3 and 1.0 above fog) | EI 800 (p. 7); EI 1600 and 3200 in T-Max developer (p. 6) | vector |
| **T-Max 100**, Kodak F-4016 | D-76 6/7.5/10 min; T-Max RS 8/10.5/13/15 min; T-Max dev 6/7/10/12 min | yes (p. 9) | 2 curves (D 0.3 and 1.0 above D-min) | in the processing tables | vector |
| **HP5 Plus**, Ilford (Nov 2018 and Jul 2004 editions) | **one curve**: Ilfotec HC 1+31, 6.5 min, relative log exposure axis | no | wedge spectrogram, tungsten 2850 K | development times per EI up to 3200, per developer | 2004 edition vector; 2018 raster |

- Kodak's sheets also give diffuse rms granularity (Tri-X 17, T-Max 100 8) and MTF.
- They describe latitude in plain words, for example Tri-X: "underexpose by one stop … slight
  loss in shadow detail"; two stops with push processing gives "an increase in contrast and
  graininess with further loss of shadow detail".
- Sources:
  - <https://kodakprofessional.com/sites/default/files/wysiwyg/film/f4017_trix_320400.pdf>;
  - <https://imaging.kodakalaris.com/sites/default/files/files/products/f4016_tmax_100.pdf>;
  - <https://125px.com/docs/film/ilford/HP5-Plus_201811.pdf> and
    <https://125px.com/docs/film/ilford/HP5+-200407.pdf>. ilfordphoto.com refused
    automated download.

**HP5's push is inferred, and labelled so.**
- Its normal curve and speed are data.
- For each push or pull, Ilford's development time for that EI, in the reference developer,
  is turned into a contrast index. This uses the time-to-contrast relationship Kodak
  publishes for Tri-X, a similar cubic-grain film, in the developer closest to Ilford's.
- The pushed curve is then built from HP5's own curve, with the slope change distributed
  along the curve as the Tri-X family distributes it (little in the toe, most in the upper
  straight line).
- The data note states this plainly.

## Decided Behaviour

### The black-and-white negative stage (engine)

For a monochrome stock with a `bw_negative_density` block, on the pipeline where today's
negative stage runs (`is_negative_scan_pipeline_impl`, filmic_v5, the desktop default).
Without the block, nothing changes.

1. **Grey exposure.**
   - The scene-linear working RGB, after pre-film normalisation, Film exposure and white
     balance, becomes one film exposure through the stock's grey weights. The existing
     `color_response.pan_weight_r/g/b` fields carry the derived weights.
   - Mid-grey at normal exposure lands at the exposure the stock's rated speed implies. The
     builder documents the ISO 6 speed-point relationship used for the anchor and applies it
     the same way to all three stocks, including HP5's relative axis.
2. **Development.** Push/Pull, in stops from −2 to +2 as today, maps to a development time
   through the stock's push table:
   - normal development is 0;
   - for Tri-X, Kodak's EI 800/1600/3200 times;
   - for HP5, Ilford's times;
   - pull times from the sheets, or from the contrast-against-time chart where no pull time
     is published.

   The density curve at that time is interpolated between the two nearest published curves:
   monotone in log H, and at constant log H between times. Beyond the published range it
   extrapolates by contrast index, capped and documented.
3. **Negative density.** Density = curve(log H): base plus fog at low exposure, the toe, the
   straight line, and the shoulder where the data shows one. Monotone cubic through the
   traced points, flat beyond the ends, as `print_density_at` does.
4. **Scan.**
   - The negative's transmittance is inverted to a positive with **one density-to-display
     contrast shared by every black-and-white stock** (the scan's "grade"). It is never set
     per stock: contrast differences between Tri-X, T-Max 100 and HP5 come only from their
     traced curves.
   - **Calibrating the grade, once.** Kodak designs normal development for printing a
     negative of contrast index about 0.56–0.58 on a normal (grade 2) paper with a diffusion
     enlarger. The grade is set so that a negative at that reference contrast index prints
     a mid-scale slope matching a normal print. The builder documents the source and value.
     A single sanity check against the pooled three-stock corpora's midtone contrast is
     allowed; a per-stock adjustment is not.
   - **Mid-grey is pinned across development.** When Push/Pull changes the development time,
     the scan offsets density so that mid-grey at the stock's speed anchor prints at the same
     display value as at normal development. This happens always, whether Auto scan is on or
     off, and keeps today's promise that Push/Pull never changes midtone brightness.
     Pushed shadows therefore print darker and blockier and highlights brighter: the push
     look.
   - **Auto scan** recentres Film exposure (density offset) as today's negative stage does
     (`recentre_ref_ev`), within its latitude limits. It never changes contrast, so a pushed
     negative prints contrastier, as in a darkroom.
   - Black and white points follow the negative's base-plus-fog and the scan's range, with a
     toe and no floor.
   - **Rendered and developed-RAW input** (the calibrated path) uses the stage at the
     strength the existing rendered-input adjustment sets for monochrome (0.55 at Rendered
     Input 100), as the slide stage does. Engine tests exercise the stage at full strength.
     The review and sweeps are judged on the real path. If the data-driven directions do
     not show clearly at that strength, the builder reports it to the user instead of
     changing the attenuation.
5. **Grain, halation and acutance** keep their stages. Push already scales grain. Granularity
   may be re-fitted from the data sheets' rms values.

Settled while writing (my calls, open to correction):
- **Push/Pull is development only.** It does not change exposure, as today: the control
  "never changes midtone brightness". Shooting Tri-X at EI 1600 is Film exposure −2 plus
  Push +2. A preset or caption for that combination can come later; it is not in scope.
- **The tone curve is not applied twice.** For the three stocks the density curve replaces
  the characteristic-curve stage and the generic negative curve. `characteristic_curve` and
  `tone_response` stay in the YAML for older pipelines.
- **Film-tab tone controls act on the stage** as they do on the slide stage:
  - Film contrast scales the scan's grade (±15 %);
  - Highlight rolloff softens the top of the scan;
  - Shadow lift is a black-preserving gamma toe, never a floor.
- **Reference developer per stock:**
  - Tri-X: Kodak T-Max developer, because Kodak's push tables use it and its family spans
    6–11 minutes. D-76 is traced too, as evidence.
  - T-Max 100: T-Max developer.
  - HP5: Ilfotec HC 1+31, the developer of its only curve.
- **35 mm curves** are used where 35 mm and 120 are both published.

### Profiles (data)

- **A new YAML block, `bw_negative_density`:**
  - `log_h` (absolute log10 lux-seconds; HP5's relative axis is anchored by its speed);
  - `development_minutes` (the published times);
  - one density row per time;
  - `base_fog`;
  - `reference_developer`;
  - `normal_minutes`;
  - `push_minutes`, keyed by stop from −2 to +2;
  - `grey_weights_source`.
- **Data notes:** `docs/film-look-development/<stock>-bw-negative-data.md`, in the format of
  the reversal data notes. They cover sources, page and figure, tracing method, an overlay
  image per figure, and trust per number.
- **Tracing** extends `tools/reversal_datasheet_data.py` or adds a sibling. Black-and-white
  sheets have up to four dashed curves per figure, told apart by dash pattern and legend
  order, with no colour. Never hand-read values.
- **Grey weights:** an offline tool. It integrates each stock's spectral sensitivity
  (converted from log sensitivity, and for HP5 from the tungsten wedge to an equal-energy
  basis) against the sRGB primaries' upsampled reflectance spectra under D65, normalised to
  sum to 1 so neutrals stay neutral. The weights and method go in the data note.

### Reference corpora and tone metrics

- **Corpora per stock:**
  - Openverse/Commons, and Lomography's "Recent" stream spread across its pages, about 150
    items each, within the time limit;
  - a **pushed** subset where tags or captions say so (EI 800/1600/3200, "pushed", "+1",
    "+2"), measured separately.
- **Exclusions:**
  - digital conversions and film-simulation presets;
  - toning, lith, sepia;
  - other films;
  - colour frames that are not black-and-white;
  - heavy edits.

  Strong colour filters (red, orange) are recorded as a tag and kept out of the main
  aggregate.
- **Tone metrics per image** (on L in OKLab, or Y), aggregated as medians and spreads:
  - **black depth:** L percentiles of the darkest 5 % and 1 %;
  - **highlight end:** percentiles 95 and 99, and separation within the top decile;
  - **midtone contrast:** the slope of L against rank between percentiles 25 and 75, and a
    local-contrast measure (mean gradient magnitude at a fixed scale);
  - **tonal spread:** histogram shape, as the occupancy of five L bands;
  - **shadow detail:** gradient energy within the darkest quartile;
  - **neutrality check:** residual chroma, to catch toned or colour frames that slipped in.
- **The metrics tool** gains a monochrome mode. It reuses the register, selection and
  per-author caps of `tools/reversal_reference_metrics.py`, including the Lomography
  register tool.

### Review

- **The 19-photo review set** for each stock, at r0 (old profile) and each round, as preview
  JPEGs with readable names (memories: representative review set, readable file names).
  Scored against that stock's corpus, and against the other two stocks for separation.
- **An exposure and push sweep on two photos**, a portrait and a sky-and-foliage scene, per
  stock:
  - Film exposure −2, −1, 0, +1, +2;
  - Push −1, 0, +1, +2;
  - measured with the same tone metrics.
- **Directions that must hold:**
  - underexposure loses shadow separation;
  - overexposure compresses highlights only where the curve has a shoulder;
  - push raises mid and upper contrast more than shadow density;
  - pull flattens.
- **Fit scope:** at most 4 rounds per stock. A fit changes only grain values and, if the data
  support it, a documented weight adjustment. It never touches the traced curves or the
  shared scan grade.
- **Per stock:** a tone guide, `docs/scene-to-film/<stock>-tone-character-guide.md`, and a
  review record, `docs/film-look-development/<stock>-bw-review-01.md`.

## Validation

- **Engine tests:**
  - **Curves:** the traced curve at normal development round-trips through the stage, and
    interpolation between two published times lies between them.
  - **Push:** at +1, the density difference between grey +2 EV and grey −2 EV grows, while
    shadow density (−3 EV) grows less than that difference.
  - **Auto scan:** recentres a −1 EV negative's midtone, and leaves a pushed negative's
    contrast higher than normal's.
  - **Mid-grey pin:** Push −2 to +2 leaves mid-grey's display value unchanged, with Auto scan
    on and off.
  - **Black:** no floor; Shadow Lift keeps black at black.
  - **Fingerprints:** the eight untouched monochrome stocks and the colour stocks are
    byte-identical.
- **Data checks:** an overlay image per traced figure.
- **Visual:** review sheets and the sweep sheets for the user's approval. The badge is set
  after the user's review.

## Left To The Builder

- Wiring into `solver.cpp` and `session.cpp`: a plan flag beside `use_negative_stage` and
  `use_reversal_stage`, and where it runs.
- Whether the tables reuse `PrintDensityTables` or a sibling type, and how interpolation
  between development times is stored (precomputed per Push value, or at plan time).
- The scan's toe shape and the documented source for the reference contrast index, within
  "one shared grade", "no floor" and "Auto scan never normalises contrast".
- Dash-pattern separation in the tracing tool.
- Corpus query lists and exclusion regexes, within the limits above.
- The order of the three stocks. Tri-X first is suggested: its data is the richest.
