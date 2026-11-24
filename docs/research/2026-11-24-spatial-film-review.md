# Spatial Film Review

2026-11-24. Branch `scene-analysis-v2`. TEX-01.
Status: source/evidence review complete; TEX-01A approved in the following user turn.
Implementation/evidence status is tracked in the film rendering worklog.
The review itself made no renderer, profile, dependency, endpoint, UI or installer changes.
NUM-02 spectral recovery stays PARKED. Do not reopen it to implement spatial effects.

## Findings In The Current System

1. **Grain already has useful structure and bounds.**
   `renderer.cpp:2291`, `FilmRenderer::apply_filmic_grain`, generates disc-filtered
   noise with authored roughness and channel correlation. It uses cached periodic
   tiles, two octaves for large images, deterministic explicit seeds and tonal
   modulation. It does not use the analyzer's texture-receptivity mask. Preserve
   this existing work; do not describe it as independent additive pixel noise.
2. **Its density is not the research negative's material density.**
   At `renderer.cpp:2499`, RGB is clamped to 0..1, transformed through log-density
   LUTs and perturbed with a tone-dependent amplitude. This is an output-image
   approximation. `FilmDensityPrototype::evaluate_material` instead returns
   negative density, transmittance and double-precision excess/image density.
   `session.cpp:2919` / `3645` pass rendered RGB to grain, not that material state.
   Renaming or moving the current loop would not establish physical equivalence.
3. **Print selection affects the camera-grain realization.**
   `session.cpp:171` hashes filename, camera stock, PRINT stock and grain-shape
   controls into the camera-grain seed. Both preview and export call it. Grain
   runs before print finish, and print has its own grain controls. This is an
   explicit identity coupling in source, not a newly measured image-quality bug.
   Removing it silently would change existing looks; it needs an explicit policy.
4. **Halation source placement is partly correct already.**
   The source is built before the stock curve from the exposure-stage image;
   composition happens later over rendered RGB. It uses a <=1024-edge max-pooled,
   clipped source proxy and a separate bloom RGB payload. This preserves tiny
   sources better than ordinary area reduction but is NOT an energy-conserving,
   unclipped secondary-exposure field. Do not feed that proxy into the material
   developer as if it already had calibrated exposure units. Keep bloom separate.
5. **Memory accounting needs precise descriptions, not a speculative rewrite.**
   The renderer's "~48 MB" field comment omits the second color octave. Retained
   large-image color planes can total `3*4*(2048^2+1728^2)=86163456` bytes
   (~82.17 MiB); monochrome shares channel planes, about 27.39 MiB for both square
   tiles. These are source-derived array capacities, NOT measured process peaks.
   The export estimator at `session.cpp:281` ALREADY budgets two octaves with a
   conservative dimension estimate and margin. No estimator defect was established.
   Generation temporaries, a previous cached field during replacement, input/output
   frames and per-thread cache multiplicity are additional process-memory concerns.

Geometry/cropping is a final spatial transform in the existing API. A lack of an
ROI origin parameter inside grain alone does not prove the app currently changes
grain on zoom: trace the caller and sampling policy before making that claim.

## Existing Tests And Gaps

`test_core.cpp` already checks flat-patch mean/endpoints, fine/high-speed stock
character, monochrome behavior, roughness, low-frequency blotches and halation
geometry. `test_halation_preserves_small_emitters_after_proxy_reduction` and
`test_halation_uses_precurve_exposure_source` cover important existing behavior.
Do not replace these with a new collection of happy-path grain screenshots.

The inspected session proxy-parity tests intentionally turn grain OFF. They do
not establish camera-grain-on parity between preview, print changes and exports,
or equivalence between output-log density and negative material density. No new
runtime measurement or native test execution was performed for this review.
Known legacy Debug toe assertions remain a separate issue, not permission to
weaken tests. Later verification must distinguish scoped Debug from full Debug.

## Evidence And Options

[Newson et al.](https://www.ipol.im/pub/art/2017/192/) describe a continuous-domain
Boolean/Monte Carlo grain model with arbitrary-resolution rendering. This is useful
for thinking about film coordinates, pixel integration and spatial correlation.
The current filtered-noise approximation is not that complete algorithm merely
because a code comment mentions Newson. No reference implementation is imported;
its published code is GPL-3.0-or-later. No legal compatibility conclusion is made.

[Spektrafilm](https://github.com/andreavolpato/spektrafilm) is a useful end-to-end
spectral architecture comparison, not measured truth for our profiles. Its repository
is GPL-licensed; no code, profile, dependency or speed claim is imported here.
Published grain indices alone do not specify a full density-conditioned spatial
and channel covariance model; missing characterization remains explicit.

| Approach | Benefit | Risk / decision |
| --- | --- | --- |
| Retune present output-log grain | Low integration cost | Does not answer material/view separation; no appearance-tuning cycle |
| Move current grain wholesale into negative density | Appears simple | Wrong units/domain, clipping and mean-compensation assumptions; reject |
| Full Monte Carlo/new particle engine | Explicit continuous geometry | New cost, calibration and licensing scope; defer, no replacement engine |
| Reuse existing bounded field, separate identity/sampling/application | Preserves investment and enables controlled material experiments | Must prove legacy parity and avoid extra caches; recommend first |
| Reuse clipped halation proxy as secondary exposure | Existing infrastructure | Loses source energy/headroom and has mismatched units; reject direct reuse |

## Proposed TEX-01A

ONE native-core milestone: reusable grain field with explicit identity/coordinates
and a compatibility assay. This is a foundation, not yet a new physical grain law.

1. Capture current source-build outputs and timing/memory baselines BEFORE editing
   renderer code. Use fixed seeds, mono/color flat patches, ramps, textured patches,
   grain off, and both sides of the 2048 tiling threshold. No random-seed screenshots
   or stale binary as the reference. Preserve unrelated local binding/server edits.
2. Extract existing noise preparation/cache storage into one narrow reusable native
   helper. Preserve RNG draw order, filtering, normalization, correlation, arithmetic,
   tile dimensions, cache lifetime/cardinality and existing grain application.
   No new noise law, histogram adaptation, profile fitting or thread-pool layer.
   Keep buffer ownership shared/read-only; do not clone planes or retain full-size
   frame intermediates just to expose the field. Count unique allocations, not
   three aliases of a monochrome plane.
3. Record explicit full-frame dimensions, source identity/seed and integer source
   coordinates with field sampling. A 1:1 ROI samples the SAME full-frame field at
   an offset, not a newly seeded/crop-width field. Only same-scale integer sampling
   is in scope: no unsupported claim of arbitrary-zoom/pixel-integration equivalence.
4. Keep Legacy identity as the existing default, including its print coupling.
   Add a separate explicit Material identity policy for CORE research consumers:
   camera-film field identity excludes print stock and output/view controls and
   requires a stable nonzero seed, never a hash of rendered pixels. No endpoint,
   desktop toggle, silent pipeline-version change or automatic policy migration.
   This establishes how a future material adapter can avoid print-driven reshuffling
   without altering existing saved looks now.
5. Add native tests for exact old-path parity, grain-off identity, deterministic
   field/ROI/order sampling, invalid geometry rejection, cache hit/miss behavior,
   unique-storage bounds and print/view-independent Material identity. Retain all
   existing mean/endpoint/color/roughness/halation tests. Test the field BEFORE
   print, since different print curves should of course alter final pixels.
6. Benchmark fixed 512x512, 2048x2048, 2304x2176 and 4096x3072 mono/color cases on
   the declared host: 10 cold and 30 warm samples, same build/threads/inputs.
   Proposed extraction budgets: warm p95 <=max(1.05*baseline, baseline+1 ms), cold
   p95 <=max(1.10*baseline, baseline+5 ms). Persistent and peak memory must not
   grow by >2 MiB versus matched old runs; no duplicate plane caches/full frames.
   Count cache replacement and per-thread storage, not just newly allocated tiles.
   The original 120-second cap stopped the first baseline. The user subsequently
   explicitly approved a longer deadline: see [the extended baseline contract](2026-11-24-grain-baseline-extended.md).
   Default 900 seconds, configurable; all corpus, parity and cost gates stay fixed.

Exact legacy output parity is the primary gate. The Material policy is tested
explicitly, never selected by an analysis-version flag. Log seed policy, geometry,
cache status and storage/timings outside pixel loops. Keep new public/core API
and any assay startup commands documented when implementation exists; no runnable
new command is advertised here. Commit implementation and actual evidence separately.

## Following Work And Stop Rules

Only after TEX-01A passes, review a material-grain adapter against measured or
explicitly authored variance/correlation versus negative density. Include zero/
near-base, mean/variance, both output views and output-EV independence. Do NOT
invent a universal density-noise law in this extraction milestone or label authored
strengths as measured granularity. Halation secondary exposure is a separate later
slice with energy/headroom/scale tests; no simultaneous bloom/halation rewrite.

If extraction cannot preserve appearance or bounded costs within this slice, stop
and document it; retain the current renderer. No repeated grain retuning, default
migration, spectral-recovery revival or renderer-wide refactor to force acceptance.

## User Impact

This review changes documentation only. The proposed first update would give us
a reusable, stable grain field for material experiments while keeping the app's
current look unchanged. It is intended to prevent duplicate work and added memory
cost before changing how grain responds to actual negative density. No new film
appearance, zoom fix, calibrated halation, CPU improvement or installer update is
claimed yet. Approval is requested for TEX-01A implementation and its fixed gates.
