# Grain engine rebuild: one realistic grain on the negative

Status: design, for approval. Date: 2026-12-07. Branch: `film-stage-completion`.

## Intent

Grain is the weakest part of the engine. The user wants one realistic grain system to
replace the three that exist today, and controls that are calibrated and predictable.

Measured problems (`test-outputs/grain-analysis-20261207/`, neutral step wedge, real export,
grain on minus off):

- **Grain lives in a narrow tonal band.** Portra 400 grain is zero below OKLab L 0.2. It is
  25% of peak at L 0.35, peaks at L 0.70 and is gone by L 0.93. Shadows and dark scenes
  look digitally clean. The cause is a hand-built tone envelope plus a "blocked shadow"
  taper that reaches zero at L 0.19 (`experiments/grain_field_candidate.inc:491-502`).
- **Exposure has no effect.** Grain at film EV −2, 0 and +2 is identical, because it is
  applied to the finished image after the tone and colour stages.
- **The classic model vanishes at viewing size.** It keeps 64% of its 1:1 grain at screen
  fit and 17% at a thumbnail. Correlated keeps 84% and 45%.
- **Colour grain is essentially absent** (OKLab a/b std ≈ 0.0001).
- **Amount is skewed.** The slider (0–2) replaces the stock strength (0.13–0.45) with an
  absolute value. Portra 400's own grain sits at about 8% of the slider's travel, and 30%
  is about 3.5× the film's grain.

## Goals

1. **One grain model.** It uses correlated structure for every stock, colour and
   monochrome. The classic kernel, the model switch and the old pre-filmic grain path all
   go, on the schedule in "Rollout".
2. **Grain is generated on the negative**, in negative density at each pixel's real
   exposure, before the scan re-centring. The scan's lift of a thin negative and its
   compression of a dense one produce the exposure behaviour; no extra rules do.
3. **Natural tonal behaviour, no hard cut-offs.** Grain is present across the range. It
   eases off towards highlights and keeps a little texture near black, without vanishing
   at a mid-shadow tone.
4. **Exposure-dependent quality.**
   - Underexposure: coarser, more prominent grain, strongest in the shadows.
   - Overexposure: finer, quieter grain.
5. **It reads at viewing size**, not only at 1:1, because it keeps grain's low-frequency
   clumping.
6. **Physical per-stock description.** A few properties per stock replace the per-tone
   hand-tuning knobs:
   - granularity, anchored to datasheet RMS granularity where published;
   - grain size;
   - roughness;
   - colour (dye-layer) independence.
7. **Calibrated controls, like halation's.** Amount and Size are relative to the film: 100
   is this stock's own grain.

## Non-goals and anti-goals

- **No particle (Boolean) simulation.** Individual crystals do not appear at extreme zoom.
  Approach A or C below can replace the noise field later if that is ever wanted.
- **No change to `filmic_v4` output.** v4 renders stay byte-identical until the old grain is
  removed (see Rollout).
- **Anti-goal: milky or speckled blacks.** Near black, grain must not lift the black level
  or turn into coloured speckle. See [[shadow-lift-no-milky-haze]].
- **Anti-goal: digital-noise look.** No per-pixel white noise, and no RGB confetti at 1:1.
- **Anti-goal: a dial that is mostly "too much".** The whole Amount range must be usable.

## Constraints

- **Pipeline.** Runs only under `filmic_v5` (`use_negative_stage`). It must work for RAW
  and TIFF inputs, and it must not be weakened by the RAW/TIFF tone blend
  (`tone_response_strength` about 0.44): grain is a property of the negative, not of the
  stock curve's blend weight.
- **Reuse the existing field machinery:**
  - the frame-referred, tiled, two-octave periodic field;
  - deterministic seeds;
  - the preview's full-frame field projected to the view by box integral
    (`prepare_filmic_grain_field`, `project_filmic_grain_field`).

  Preview and export must show the same grain at the same viewing scale. Memory stays
  within today's bound (≈82 MiB for both colour octaves).
- **Performance.** Preview grain time is no more than 20% slower than today on the same
  frame.
- **Storage and research rules** as in `AGENTS.md`.
- **Goldens.** None are rebaselined without approval. Goldens rendered under v4 must not
  move.

## Approaches considered

| | Approach | Trade-off | Decision |
|---|---|---|---|
| A | Boolean particle model (Newson et al.; the fast 2023 statistics method) | Most physical. Needs new machinery. A US patent on real-time film grain rendering (USPTO 12705810) is unchecked, so there is licensing risk. | Not chosen |
| **B** | **Correlated noise field applied in negative density, with physics taken from the particle-model literature** | Approximate at particle scale, faithful at viewing scale. Reuses the existing field, preview and determinism. Fast; no licensing question. | **Chosen by the user** |
| C | Our own implementation of A's 2017 analytic maths | More faithful than B. A novel solver needs explicit approval, and the tuning cost is high. | Not chosen |
| — | Keep display-space grain and retune its tone curve (AV1-style intensity scaling) | Cheap, but cannot respond to exposure. | Dropped |

Sources:
- [Newson et al., Realistic Film Grain Rendering (IPOL 2017)](https://www.ipol.im/pub/art/2017/192/article.pdf)
- [Stochastic Film Grain Model for Resolution-Independent Rendering (CGF 2017)](https://diglib.eg.org:443/handle/10.1111/cgf13159)
- [Analysis of a Physically Realistic Film Grain Model, and a Gaussian synthesis (2017)](https://hal.archives-ouvertes.fr/hal-01494123)
- [Film Grain Rendering and Parameter Estimation (ACM 2023)](https://unpaywall.org/10.1145%2F3592127)
- [USPTO 12705810](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/12705810)
- [AV1 film grain synthesis (Norkin)](https://norkin.org/research/film_grain/)
- [Film grain and RMS granularity](https://wikipedia.com/wiki/Film_grain)

## Design (decided)

### Where grain is applied

- **In the tone stage.** Grain is added inside `apply_film_tone_response`'s negative stage,
  as a perturbation of each channel's negative density at the pixel's actual exposure
  (`log_e`, before `scan_display_logE`). The scan re-centring, the negative's toe and
  shoulder, the stock curve and every later stage then act on grainy density, as on film.
- **Order.** Grain comes after early halation, which is exposure on the film, and before
  the colour stages and late halation.
- **The field.** The tone stage receives the grain field and the pixel's frame coordinates
  (origin plus view projection), so preview and export sample the same field.
- **Tone blend.** The tone blend must not scale grain down. The grain's density
  perturbation is carried to the output at the full negative-stage slope, whatever the
  tone strength. How is left to the builder; the test is that grain at strength 0.44
  matches strength 1.0 within 10% at viewing scale.

### Amplitude: granularity versus negative density

- **Curve shape.** Grain standard deviation in negative density, σ_D, follows the coverage
  variance of the particle model. With p the fraction of the negative's density range in
  use at that exposure (0 at base plus fog, 1 at d_max):

  σ_D(p) = G · sqrt(p (1 − p) + ε) / sqrt(p_ref (1 − p_ref))

  - G is the stock's granularity at the reference density p_ref (normal mid-grey).
  - ε is a small floor, so the curve tends smoothly to a little grain at base plus fog
    rather than to zero.

  This replaces the tone envelope, `peak_zone`, the three zone responses and both tapers.
  The builder may refine the shape (for example density-weighted granularity) within the
  acceptance targets below. A hand-placed zone curve is not acceptable.
- **The scan does the rest.** It lifts underexposed shadows (more visible grain) and
  compresses the shoulder (quieter grain). The display curve's slope sets the visible
  amount. The design relies on this rather than adding exposure rules.

### Size and quality versus exposure

- **Coarser when thin.** The field mixes towards a coarser scale where the negative is
  thin: few exposed grains, and the larger, faster ones. The mix weight rises smoothly as
  p falls below the reference, and its strength is the stock's `underexposure_coarsening`.
  This uses the existing two-octave structure: a fine field and a coarse field, both
  precomputed, so there is no per-pixel kernel. The coarse field is low-frequency, so it
  is stored at quarter resolution and upsampled when sampled. That adds about 1/16 to the
  field memory and keeps it within the bound. (My call.)
- **Finer when dense.** Overexposed, dense areas use the fine field only, and the shoulder
  compresses them further.
- **Colour.**
  - The dye layers share most of their structure (`layer_correlation`).
  - The independent part is small at normal exposure and grows as p falls, which gives
    colour mottle in thin shadows.
  - The independent part is bounded so blacks never turn into RGB confetti.
  - Monochrome stocks use one shared field.

### Per-stock properties (profile schema)

A `grain:` block per stock, holding these properties:

| Key | Meaning |
|---|---|
| `granularity` | G. Datasheet diffuse RMS granularity where published; where only Print Grain Index exists, a cited conversion or an ordering consistent with it. Provenance recorded in the profile. |
| `size` | Base grain scale, frame-referred. |
| `roughness` | Particle hardness (today's Character). |
| `layer_correlation` | How much structure the dye layers share. |
| `underexposure_coarsening` | Strength of the coarser mix in thin areas. |

- The keys `peak_zone`, `shadow_response`, `midtone_response`, `highlight_response`,
  `overexposure_smoothing`, `default_model`, `target_pgi` and `strength` are retired. The
  last two are replaced by `granularity`.
- **Calibration target:**
  - at EV 0, each V2 stock's peak visible grain on the wedge at viewing scale is within
    ±15% of today's correlated render of the same stock;
  - the ordering between stocks is preserved (for example Vision3 250D < Portra 160 <
    Portra 400 < Portra 800 < CineStill 800T).

  Today's look at the peak is accepted; the gaps at the ends are what is being fixed.

### Controls (Texture tab)

| Control | Range | Meaning |
|---|---|---|
| Amount | 0–200, 100 = film's own | Multiplier on G (σ scales linearly). 0 = off; 200 = 2× the film's grain. |
| Size | 0–200, 100 = film's own | Exponential multiplier on grain scale: 0 → 0.5×, 200 → 2×. |
| Character | 0–100, 50 = film's own | Roughness around the stock's own value. |
| "Match film speed" switch | — | Auto: Amount, Size and Character follow the stock. Today's ISO scaling is already inactive under analysis v2. |

- **The Stock/Classic/Correlated switch is removed.**
- **Labels and tooltips** follow the halation pattern and [[tooltips-short-and-plain]], for
  example Amount: "Sets how strong the grain is. 100 is this film's own amount."
- **Migrating saved edits and presets.** Old absolute values convert to the new scale:
  - Amount = old strength ÷ the stock's old `grain.strength` × 100, clamped to 0–200;
  - Size likewise from `grain.size`;
  - stored `grain_model` and `grain_correlated` values are ignored;
  - the conversion is tested.
- **Push/Pull** keeps its existing grain multipliers (`push.grain_strength_mult`,
  `grain_size_mult`), applied to G and size.

## Acceptance targets (measured with the wedge harness at viewing scale, 1600 px fit)

| Behaviour | Target |
|---|---|
| Shadows have grain | At EV 0, grain at L 0.20 ≥ 25% of peak; at L 0.30 ≥ 45% of peak. |
| No hard cut-off | Grain-versus-L is smooth: no band-to-band drop greater than 40% of peak. |
| Near black stays black | Mean L in the darkest band changes by < 0.005 with grain on; colour std there ≤ 0.004. |
| Underexposure | At EV −2 (Auto scan), shadow grain (L 0.2–0.4) ≥ 1.5× its EV 0 value, and the dominant grain scale is coarser. |
| Overexposure | At EV +2, mid and highlight grain (L 0.5–0.85) ≤ 0.8× EV 0. |
| Viewing scale | Screen fit keeps ≥ 80% of 1:1; thumbnail ≥ 40%. |
| Controls | Amount 100 equals the stock render exactly; Amount 200 gives 1.9–2.1× visible σ; Amount 0 gives no grain; equal slider steps give equal σ steps. |
| Tone blend | Grain at strength 0.44 within 10% of strength 1.0. |
| v4 untouched | `filmic_v4` renders are byte-identical before and after. |

A visual review gate (wedge, the portrait and night frames at −2/0/+2, crops at fit and 1:1)
precedes promotion. The user has the final say on the look.

## Rollout

1. Build the new grain behind `filmic_v5`. Under v4, the old grain stays untouched.
2. Profiles: add the new keys to the 9 V2 stocks first. Non-V2 stocks get derived values
   (G from their old strength) so they render reasonably; per [[film-stock-profiles-model]]
   they are not tuned.
3. Controls: under v5, the new Amount/Size/Character semantics, the migration, and removing
   the model switch.
4. When the desktop default moves to `filmic_v5` (the pending phase 4), delete:
   - the old grain paths (classic kernel, legacy `apply_film_grain`, the display-space
     envelope);
   - the `grain_model` / `grain_correlated` plumbing;
   - the research environment switches.

   The two-octave field and the projection stay.

## Left to the builder

- The exact σ_D(p) refinement, ε, and the coarse-mix curve, within the targets above.
- How the field reaches the tone stage (a parameter, or a field object in the plan), and
  how origin and projection are handled for preview regions.
- The exact way grain is kept at full strength under the tone blend.
- Per-stock values and their provenance notes.
- The test layout. Each acceptance target gets an automated check where practical, using
  throwing checks, because `assert` is compiled out in Release
  ([[engine-tests-hollow-in-release]]).

## Calls made by Claude (for the user to check)

- σ_D follows the coverage-variance shape sqrt(p(1 − p)), with a small floor at base plus
  fog.
- Under- and overexposure behaviour comes from the scan and the display slope, plus a
  coarse-field mix for thin areas. There are no separate exposure rules.
- The numbers in the acceptance targets (25%/45% shadow grain, 1.5× at −2 EV, ≤0.8× at
  +2 EV, 80%/40% viewing scale) are proposals.
- Amount is linear in σ around 100; Size is exponential (0.5×–2×).
- "Match film speed" means "the film's own grain", because ISO scaling is already off
  under analysis v2.
- Old saved values migrate by ratio to the stock's old default.
- The old grain is removed with the v5 default switch, not before, so v4 renders stay
  stable until then.

## Result (2026-12-07, branch film-stage-completion)

Built behind `filmic_v5` as designed; `filmic_v4` grain is untouched. Measured with
`tools/grain_wedge.py` (Portra 400, Auto scan, export at full resolution, grain std in
OKLab L) and the engine tests `test_negative_grain_*`.

| Target | Measured | |
|---|---|---|
| Shadows have grain (L 0.20 ≥ 25%, L 0.30 ≥ 45% of peak) | 62% and 69% of peak (fit) | met |
| No hard cut-off (band drop ≤ 40% of peak) | largest step ≈ 20% (a band near L 0.43, see below) | met |
| Near black stays black | colour std 0.0001–0.0003 in the darkest band; mean shift < 0.005 (test) | met |
| Underexposure (EV −2 shadows ≥ 1.5×, coarser) | ≈ 1.65×; correlation length longer (test) | met |
| Overexposure (EV +2 mids/highs ≤ 0.8×) | ≈ 0.74× | met |
| Viewing scale (fit ≥ 80%, thumbnail ≥ 40% of 1:1) | 85% and 46% | met |
| Controls (Amount 100 exact, 200 → 2×, 0 off) | exact in the solver (test); G is linear in Amount | met |
| Tone blend (strength 0.44 within 10% of 1.0) | within 10% (test) | met |
| v4 untouched | v4 plans ignore negative grain (test); v4 display grain code unchanged | met |
| Calibration (EV 0 peak within ±15% of today) | 9 V2 stocks within −7%…+0%; ordering kept | met |

Calls made while building (all recorded in the execution ledger):

- **σ_D shape.** The binomial shape sqrt(p(1 − p)) could not meet the underexposure target:
  at the same output tone a thin negative has lower p, so it gave 0.75× at EV −2, and the
  shadows reached only 21% of peak. Following "Coarser when thin" (thin areas are carried
  by the larger, faster grains) and Selwyn's law (σ_D² ∝ grain area × density), σ_D is
  now `G · (p + 0.10)^−0.75 · sqrt(1 − p)`, normalised to G at p_ref. This is a
  density-weighted granularity, as the builder notes allowed. Its cost is that deep
  shadows at EV 0 now carry clearly more grain than the old envelope.
- **Display-range wedge.** The cut-off check covers bands up to display white; above white
  the stock curve is flat and the grain ends there.
- **Preview and export.** Preview grain on a flat crop reads 1.25× the downscaled export.
  The existing v4 display grain measures 1.26× by the same method (an 8-bit preview plus
  the projection), so v5 keeps today's agreement rather than meeting the 10% figure.
- **Speed.** Preview tone plus grain on P1000486: v5 809 ms against v4 865 ms (median of
  5), mostly the shared field generation.
- **Provenance.** Each V2 stock has `grain.granularity` and a `granularity_source` note.
  - Portra 400 and 800 cite Kodak data sheets.
  - Vision3 250D, CineStill 800T, Superia 400 and Kodachrome 64 say "not published" or
    "not verified" rather than quoting unchecked numbers.
  - Every G is fitted to today's EV 0 look, as specified.
- **Desktop.**
  - Amount, Size and Character are relative to the film. "Match film speed" off starts
    them at 100/100/50, and the model switch is gone.
  - An old custom edit shows its knobs at the film's value until one is moved; that
    retires its absolute values.
- **Open.**
  - A band near L 0.43 sits about 20% above its neighbours at every EV: the stock curve's
    slope there, now visible because grain rides the curve.
  - The old grain paths are removed at the `filmic_v5` default switch (Rollout §4).
