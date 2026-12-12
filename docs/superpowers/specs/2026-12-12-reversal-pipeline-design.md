# Reversal Film Pipeline And Kodachrome 64 Profile: Design

Date: 2026-12-12. Branch: `perf/interactive-rendering` (or a new branch from it).

## Intent

Slide film is rendered today as if it were colour negative. Kodachrome 64 and the other
slide stocks go through the filmic_v5 negative stage: the film exposure is remapped on a
negative curve and Auto scan prints a dense or thin negative back to normal, then
neutralises casts. A transparency does none of that. The slide is the final picture: an
exposure error stays in it, highlights run out at clear film, shadows go to a very
deep dye black, and the colour cast of the light is recorded.

The user wants Kodachrome 64, a landmark stock with a large body of reference
photographs and description, rebuilt properly: a dedicated reversal pipeline, and a
K64 profile grounded in published Kodak data and statistics mined from many public
Kodachrome scans, instead of the earlier hand-authored values. The same pipeline
serves every slide stock; the others get a first datasheet fit now and their own deep
review later.

## Goals

1. A reversal stage that models a positive transparency: per-layer characteristic
   curves from scene exposure to dye density (Status A), dye cross-talk, and a scan that
   reads density back to display RGB with clear film as white and D-max as black.
2. Exposure on a slide is real. Overexposure thins the slide toward clear film;
   underexposure makes it dense, darker and more saturated. Nothing prints it back.
3. Auto scan on a slide fits the scan to the slide's own range (clear film to D-max)
   and keeps the slide's colour. A tungsten scene on daylight film stays orange.
4. All six reversal stocks move to the new stage: Kodachrome 64, Ektachrome 100,
   Provia 100F, Velvia 50, Velvia 100 and Astia 100. Each gets layer curves digitised from
   its own manufacturer data sheet.
5. Kodachrome 64 gets a complete profile. Its tone comes from the E-55/E-88 curves; its
   colour character (the per-hue body, density and restraint described in
   `docs/scene-to-film/kodachrome64-color-character-guide.md`) is fitted to statistics
   from a corpus of public Kodachrome scans.
6. Reviewable evidence: a provenance register for every reference, compact metric JSON,
   and review sheets on the representative RAW set.

## Non-Goals

- Spectral rendering (per-pixel spectra, spectral sensitivities times dye spectra). Not
  approved; see Approaches.
- Projected-slide viewing (lightbox or projector appearance). The output is a scanned
  slide.
- Reversal printing (Cibachrome / Ilfochrome). The print section is disabled for slides.
- Deep reference review of the five non-Kodachrome slide stocks. They get a data-sheet
  fit only.
- New inspector controls.
- Kodachrome 25 or 200, and the K-14 process variants.

## Anti-Goals (a technically working result that still fails)

- **Milky shadows.** Lifting slide blacks with a floor or fog. A slide's black is its
  deepest dye density; shadows stay deep and graded (memory: shadow lift must preserve
  true black).
- **A saturation slider in disguise.** Kodachrome is not "everything more saturated".
  The guide's family rules (dense reds with dark folds, restrained greens, blues that do
  not all go aqua, quiet skin) are the target; a global chroma boost fails them.
- **Negative behaviour leaking back.** Auto scan neutralising a slide's cast, or film
  exposure being undone, on any reversal stock.
- **Fitting to one photograph,** or to a scanner's sharpening, noise or a single
  scanner's colour.
- **Shipping or retaining reference images** beyond small study crops.
- **Changing negative or monochrome stocks.** Their output must stay bit-identical.

## Constraints

- **Evidence discipline** (memory: filmlab-evidence-discipline). Every number is
  labelled: manufacturer data, measured here, derived, or authored. No claim of
  accuracy or parity with real film.
- **Research storage** (AGENTS.md). Reference downloads go through
  `tools/research_storage.py run --output test-outputs/<child>`, inside the 1 GiB budget.
  After measurement, keep metrics, the provenance register and a few crops; delete the
  bulk images.
- **Licensing.** References are used only to study and measure. Record each source's
  licence and terms. Library of Congress FSA/OWI colour transparencies are public domain.
  Cushman (Indiana University), Flickr and Lomography items keep their owners' rights, so
  nothing of theirs is committed or shipped.
- **Goldens.** `cpp_engine/tests/golden/preview*/*velvia_50.png` will change. They are
  never rebaselined automatically: the change is shown to the user, who approves the new
  goldens.
- **Exactness.** `test_export_fingerprints` (Portra 400) and the six-RAW open fingerprints
  must not move.
- **Interactive speed.** The reversal stage must cost no more than the negative stage it
  replaces in the 1024 px preview. It is per-pixel table lookups, like `print_density_v1`'s
  LUTs.
- **Release builds** after desktop changes; offscreen UI scripts only (no input injection).

## Approaches Considered

Chosen by the user: **A**.

- **A. Density model from data sheets, palette fitted to reference scans (chosen).**
  Each stock gets positive layer curves (log exposure to Status A density) digitised from
  its data sheet, plus dye cross-talk. A scan step reads density back to display. The
  stock's colour character is fitted on top, against statistics mined from public
  scans. This reuses the `print_density_v1` machinery, which already models a positive
  transparency film (Kodak 2383). Slide behaviour (clear-film highlights, D-max blacks,
  no print-back) falls out of the model.
- **B. Keep the authored curves and skip the negative stage for slides.** Least code,
  but exposure stays a plain brightness shift and nothing models clear film or D-max.
  The agreed slide behaviour would be imitated, not produced.
- **C. Full spectral emulation.** Per-pixel spectra recovered from RGB, published
  spectral sensitivities and dye spectra, then a scanner model. RGB-to-spectrum recovery
  is underdetermined for real scenes, and this is a custom solver needing explicit
  approval (AGENTS.md). It would take weeks for an uncertain visible gain over A.

## Decided Behaviour

### The reversal stage (engine)

Chain per pixel, for `stock_type: color_reversal` on the filmic pipeline:

1. **Scene exposure per layer.** The scene-linear working RGB after pre-film
   normalization, Film exposure and white balance gives each layer's log exposure
   (log10 H). Mid-grey at normal exposure maps to the stock's aim point. Camera RGB
   stands in for the layer sensitivities. A per-stock 3x3 matrix is allowed if the data
   sheet's spectral sensitivities justify it, otherwise identity.
2. **Layer curves.** Each layer's analytical density from its own exposure. A reversal
   curve falls: D-max at low exposure, falling to D-min (clear film) at high exposure.
   Monotone cubic through the digitised table, flat beyond the ends, as
   `print_density_at` does.
3. **Cross-talk.** Status A integral density = cross-talk matrix x analytical density,
   the existing `PrintDensityTables` form. It comes from the data sheet's spectral dye
   density curves.
4. **Scan.** Transmittance relative to clear film, then a view transform. Clear film maps
   to display white; the stock's D-max maps to display black, with a toe and no floor.
   This replaces the negative stage's `recentre_ref_ev` print-back. With
   `use_negative_stage` off, the stage is bypassed for reversal stocks.
5. **Colour character.** The existing colour stages run after the scan with re-fitted
   per-stock values: `color_response`, `hue_saturation_response`, the `density` /
   `compression` / `color_character` sections and the authored character. The density
   model already adds dye saturation and cross-talk, so the old values (authored for the
   negative path) are not carried over unexamined.

Grain, acutance, halation and bloom keep their current stages and stock values.
Kodachrome's halation stays near zero because of its anti-halation layer.

Settled while writing (my calls, open to correction):
- **Which pipeline.** The reversal stage replaces the negative stage wherever the negative
  stage runs today (`is_negative_scan_pipeline_impl`, i.e. filmic_v5, the desktop
  default). Older pipelines keep today's slide rendering.
- **The tone curve is not applied twice.** For reversal stocks the layer curves replace the
  characteristic-curve tone stage; `tone_response` values stay in the YAML for older
  pipelines only.
- **Film-tab tone controls act on the layer curves.**
  - Film contrast scales slope about the aim point (as print contrast does, ±15 %).
  - Highlight rolloff softens the approach to clear film.
  - Shadow lift is a gamma toe that keeps D-max black, never a floor.
- **Input paths.** TIFF / rendered input and developed RAW reach the stage the same way
  they reach the negative stage now, as scene-linear working RGB after pre-film
  normalization. The stage does not care which one it gets.
- **Aim point.** At normal exposure an 18 % grey lands at the layer density that the scan
  shows as display mid-grey (0.18 linear). Each stock's data sheet sets where that sits on
  its curve.

### Controls (desktop)

- **Film exposure.** Shown on slides and changes the slide's density. For reversal
  stocks the caption under it describes the slide instead of a print-back: for example
  "Slide ⅓ stop dense" or "Slide 1 stop thin". Exact copy is the builder's call within
  the tooltip rules (memory: tooltips short and plain).
- **Auto scan.** For reversal stocks, sets the black and white points from the slide's
  own range (D-max and clear film, as rendered for this frame) and applies no colour
  neutralisation and no exposure recentring. The Auto scan tooltip says so when a slide
  stock is selected.
- **Print section.** Disabled for reversal stocks, with a one-line note (for example
  "Slides are scanned, not printed"). Print settings already saved on a photo are kept,
  not applied.
- **Push/Pull, Strength, Tonal cast, white balance, Scene light, grain, halation,
  scan tone sliders.** Unchanged in meaning. Push/Pull applies its existing development
  push to the layer curves' slope.

### Profiles (data)

- New YAML section per reversal stock, `reversal_density.*`, in the `PrintDensityTables`
  shape: `log_h`, per-layer `density`, `crosstalk`, D-min, D-max and the aim point.
- Each stock's numbers come with a data note in `docs/film-look-development/`
  (`<stock>-reversal-data.md`) in the format of `kodak-2383-print-data.md`: sources,
  digitisation method, and how far to trust each number.
- Digitisation reuses the approach of `tools/print_2383_data.py` (render the PDF page,
  locate the frame, track each curve, continue the toe and shoulder). Generalise the tool
  or add a sibling; do not hand-read values.
- Sources: Kodak E-55 / E-88 (Kodachrome 64), Kodak's current Ektachrome E100 data
  sheet, and Fujifilm's data sheets for Provia 100F, Velvia 50, Velvia 100 and Astia 100.
  Verify each URL when fetching; record page and figure.

### Reference corpus and metrics (Kodachrome 64)

- **Corpus.** Aim for 60-100 scans, with K64-era slides (1974-2010) weighted over earlier
  Kodachrome generations. Sources:
  - Flickr Kodachrome groups and Lomography's community archive for K64-era work;
  - Library of Congress FSA/OWI colour and the Cushman collection for the broader
    Kodachrome palette, labelled as earlier generations.
  - Spread the subjects: skin, foliage, sky and water, red and yellow materials,
    neutrals and night or tungsten scenes.
- **Provenance register** (committed JSON): URL, owner, licence/terms, the film and era as
  claimed, the scanner if stated, the subject tags, and a quality flag (damage, fading,
  heavy editing). The claim is recorded, not verified; faded or obviously edited scans
  are excluded from fitting.
- **Metrics per image, aggregated as medians and spreads**, never per-image targets:
  - per hue family (the guide's: red, orange, yellow, yellow-green and green, cyan, blue,
    violet, magenta, brown and earth, skin), chroma and lightness percentiles in OKLCH;
  - the neutral-axis cast in shadows, midtones and highlights;
  - shadow occupancy and depth (L percentiles of the darkest 5 %);
  - highlight roll-off (how chroma falls as L approaches white).
- **Comparison.** The same metrics on renders of the representative 19-RAW set (memory:
  representative review set), with preview JPEGs and readable file names (memory). A
  metric difference is a lead for review, not a pass/fail on its own; the user reviews
  the final sheets.

## Validation

- **Engine tests:**
  - a reversal stage unit test: monotone falling layer curves, clear film to display
    white, D-max to display black with a toe, and no print-back (a +1 stop film exposure
    makes the slide thinner, while a negative stock with Auto scan prints back);
  - Auto scan on a slide changes no colour balance;
  - negative and monochrome fingerprints unchanged.
- **Data checks:** each stock's digitised curve overlaid on its data-sheet figure (one
  small image per stock, kept as evidence).
- **UI:** an offscreen script for a slide stock covering the caption, the Auto scan
  tooltip, the disabled print section, and that changing the stock back to a negative
  restores negative behaviour.
- **Visual:** review sheets for K64 on the representative set, plus one sheet per other
  slide stock, for the user's approval. Velvia golden changes are presented for approval.

## Left To The Builder

- How the reversal stage is wired into `session.cpp`'s film pipeline and `solver.cpp`'s
  plan: a new plan flag beside `use_negative_stage`, and where in `apply_*` it runs.
- Whether `PrintDensityTables` and its loader are generalised or a sibling
  `ReversalDensityTables` is added. Prefer reuse where it stays readable.
- The view transform's exact toe shape, within the constraint that black is D-max, not
  a floor.
- How Auto scan's slide range is measured (from the rendered frame's density
  percentiles, or the stock's D-min and D-max directly), within decided behaviour.
- Corpus tooling (a fetch-and-measure script under `tools/`), batch sizes and the
  exclusion heuristics, within the storage and licensing constraints.
- The order of stocks after K64, and how the non-K64 colour values are re-fitted for a
  first pass (datasheet tone plus their existing character, toned down where the density
  model already adds saturation).
