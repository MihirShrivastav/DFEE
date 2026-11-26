# Exposure Placement Review 01

Date: 2026-11-27. Status: recommended policy; implementation review required.
Scope: next batch after [Implementation 12](implementation-12.md).

## Findings

The technical scene is processing-ceiling-relative, not camera-radiometrically
calibrated. Existing analysis supplies useful luminance distributions, but neither
those distributions nor camera WB identify intended subject brightness.

The old `profiles/raw/baseline_exposure.yaml` is explicitly fitted against edit-free
Lightroom renders. Its camera values and 0.28 EV fallback are not independent
calibration for this pipeline. Do not import them as new technical defaults.
Actual capture-mode compensation (for example, dynamic-range preservation modes)
must be audited separately from ordinary exposure-bias metadata and creative intent.

Derived from the retained native 512-edge analysis reports in
`test-outputs/tone-readout-20261127/*/technical/report.json`:

| Scene | EV to place positive-Y median at 0.18 | EV to place geometric mean at 0.18 |
| --- | ---: | ---: |
| Lighthouse | +1.785 | +2.051 |
| Night | +4.014 | +3.758 |
| Reflective car | +2.523 | +2.994 |
| Portrait | +0.606 | +0.798 |

These are calculations, not proposed settings or new photographic tests. The
median result is minus `image_key_ev`; geometric-mean result is minus `mean_ev`.
The native report computes EV over positive luminance only, with reference 0.18;
all four reports have zero nonpositive samples. Proxy quantiles are not full-size
quantiles. Existing full native identity medians and proxy medians need not match
exactly because AREA reduction changes the distribution.

No new RAW decode, render or bulk artifact was needed. A +4 EV night suggestion
is a warning about image-key normalization, not proof of a preferred exposure.
The previous +2 comparison already revealed substantially more sky noise.

## Established Options And Tradeoffs

1. **Explicit manual EV:** predictable, constant-time per pixel, no scene
   classification. Preserves dark/high-key intent but needs a human placement.
2. **Selected-area metering:** established exposure calculation against an explicit
   target. Requires a stable, intentionally selected region; no automatic skin,
   lamp or gray-card detection. A selected area is not automatically neutral or
   a known reflectance. Good fit for repeatable subject placement.
3. **Whole-image percentile or geometric-mean metering:** cheap and reproducible,
   but scene composition changes the result. Suitable as a deliberately requested
   suggestion, not an invisible correction or stock parameter. Clamping a poor
   estimate does not recover photographic intent.
4. **Highlight-to-white placement:** driven by speculars, clipped lamps and gamut
   limits; not a safe way to place the subject. Y=1 is not a display clipping
   boundary under ACES. Reject as the default brightness policy.
5. **Camera/profile baseline metadata:** potentially useful with qualified source
   semantics and once-only application. Missing metadata must remain missing;
   no fallback to the old Lightroom-fitted table. Not a prerequisite for manual
   authoring, and not proof of absolute exposure calibration.

Reuse decision: ordinary linear EV scaling already exists. Prefer explicit manual
placement plus an optional established area-meter calculation over a custom
scene-aware exposure solver. Do not add a metering library/environment for a
log-ratio calculation. Do not copy GPL application code into the native engine.

## Recommended Policy

- Technical scene remains immutable; scene and film EV keep their existing meanings.
- Readout exposure remains explicit, versioned and independent of stock identity.
  Zero stays the unplaced diagnostic baseline, not a promise of ready-made brightness.
- No automatic global histogram placement on opening a RAW or changing stocks.
- Optional user-selected area placement proposes one readout EV; accepting it
  stores the scalar, region, target and provenance. Do not recompute it when film
  controls, crop framing or unrelated scene content changes. Re-meter explicitly.
- Meter the technical scene, not the current stock-colored result, so changing
  stocks does not trigger compensating brightness changes. It is a reference
  placement, not guaranteed final display brightness after a nonlinear look/view.
- An explicit positive relative-Y target is an authored placement target, not
  recovered physical reflectance. Compute `EV=log2(target_Y/mean_region_Y)` using
  area-weighted linear samples of the selected region. Reject empty, nonfinite,
  nonpositive-mean regions and out-of-range results; do not silently clamp them.
- Report signed/nonpositive and capture-reliability limitations. Do not exclude
  bright samples by color, infer missing brightness or whiten them. Unqualified
  highlight regions require an explicit warning; no confidence score is invented.
- Store metering and applied readout EV separately. Manual EV edits supersede the
  proposed value without altering technical scene samples or film exposure.
- Keep existing identity tone default. Tone and palette must be authored/reviewed
  together; no automatic shadow lift or additional filmic display transform.

## Concrete Next Batch For Review

1. Extend the offline runner with explicit per-case readout EV and a versioned
   placement ledger, preserving existing comparison defaults. Add optional area
   metering with the above contract; no UI/app migration in this batch.
2. Test exact EV scaling, region geometry/AREA weighting, source immutability,
   invalid/black/signed inputs, stock independence and saved scalar reproducibility.
3. Use declared **authored review placements**, not calibration: lighthouse +2,
   reflective car +2, night +1, portrait +1 EV. Retain zero-EV controls. These come
   from Implementation 12 visual review; no runtime scene-name rules in the engine.
4. Research and author Portra 800's own exposure-zone palette/tone using existing
   native controls. Separate manufacturer descriptions, photographic observations
   and chosen coefficients. Do not rename the combined test recipe or transfer
   the optical paper model's coefficients without evidence.
5. One sequential four-RAW comparison batch: identity, prior combined control and
   proposed Portra at the same declared placement, plus useful crops. Inspect skin,
   daylight vegetation/sky, night signals/noise, chrome and uncertain lamp highlights.
   Keep source hashes, bounded artifacts, tests and an accept/revise decision.

This is an implementation roadmap for review, not an approved custom solver or
claim that a Portra profile has already been completed. Manual fixed placement
lets stock work proceed without solving automatic photographic intent first.

## Sources

- [darktable 5.6 exposure](https://docs.darktable.org/usermanual/5.6/en/module-reference/processing-modules/exposure/),
  checked 2026-11-27: separate manual/percentile modes, target-based area mapping,
  capture-mode compensation and limits of area matching. Reuse the established
  concept, not code or its exact stage/CIELab target semantics.
- [darktable Fujifilm dynamic-range script](https://docs.darktable.org/lua/stable/lua.scripts.manual/scripts/contrib/fujifilm_dynamic_range/),
  checked 2026-11-27: example of camera-specific metadata semantics. Its documented
  values are limited to tested cameras; do not apply them to our Fuji by analogy.
- [Adobe DNG resources](https://helpx.adobe.com/in/camera-raw/desktop/dng-and-file-formats/digital-negative.html),
  checked 2026-11-27: official specification/SDK entry point only. No numerical
  BaselineExposure interpretation or default was adopted from this overview.

Open issues: reliable capture-mode metadata on the fresh adapter, broader scene
coverage, per-pixel capture reliability and final Portra tone/color acceptance.
None justifies silently matching all images to one histogram or Lightroom render.
