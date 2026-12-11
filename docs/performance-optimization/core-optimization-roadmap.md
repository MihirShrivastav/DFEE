# Core Optimization Roadmap

## Goal and safeguards

Reduce time to the correct photo and settled edit for RAW opens, photo switches,
stock changes and slider interactions. Keep the existing renderer and saved-edit
appearance as the reference. Do not confuse worker completion with an image
actually presented on screen. Keep candidates opt-in until their gates pass.

## Work order

1. **Measure first RAW open.** Instrument metadata open, unpack/decode, camera
   profile lookup, development, conversion, analysis and first preview. Use
   several camera formats including DNG, cold and warm filesystem conditions,
   with source photos read-only. Test whether the duplicate metadata open is
   material before changing it. Compare output pixels and metadata exactly.
2. **Finish recent-photo reuse.** Account for active and retained cache memory;
   invalidate on file identity, decoder configuration and profile assets. Test
   A-B-A, edits, rapid switching, in-place changes and memory pressure. Compare
   hashes, settled results and process memory, not only worker times.
3. **Profile changes.** Separate first-use grain generation, stock profile
   parsing and each render stage. Test safe reuse only for inputs that truly do
   not depend on the selected stock. Preserve deterministic grain and compare
   full pixels, not merely JPEGs.
4. **Slider changes.** Map controls to their earliest affected stage and audit
   dependencies before caching intermediate results. Start with high-frequency
   controls and a bounded, exact checkpoint; verify all upstream edits,
   resolution, source, stock, auto analysis, grain and geometry invalidate it.
5. **Math and memory.** Benchmark the existing parallel auto-scan candidate on
   real photos, sizes and thread counts; inspect allocation and overall peak
   memory. Only consider pass fusion, SIMD or alternate algorithms after a hot
   path is measured. Preserve arithmetic or explicitly review visual changes.
6. **Interaction and release.** Test sustained drag, rapid changes and final
   settled results with frame-associated timing; verify undo, stock switching,
   zoom, export, legacy edits and stale-result rejection. Enable only candidates
   that pass correctness and memory gates on representative hardware.

## Measurement rules

Alternate baseline and candidate order, state cold/warm conditions, report sample
counts and per-stage as well as end-to-end distributions, and retain compact
guarded artifacts. No large export or automatic visual rebaseline. Prior
single-fixture results are hypotheses, not promised application speedups.

## Existing evidence and choices

- The [photo-switch study](photo-switch-baseline.md) measured a promising
  single-previous-photo cache, but it lacks complete invalidation and accounting.
- The [parallel scan study](../research/2026-12-10-parallel-scan-balance-candidate.md)
  has matching tested output and a bounded additional sample buffer, but still
  requires broader validation. It is not enabled by default.
- Adobe documents reusing early RAW processing and different preview sizes in
  [Lightroom performance guidance](https://helpx.adobe.com/lightroom-classic/desktop/technical-support/performance-guidelines/optimize-performance-lightroom.html).
  This supports testing caching; it does not establish equivalent behavior or
  performance in DFEE.
- LibRaw documents its [RAW processing and half-size options](https://www.libraw.org/docs/API-datastruct-eng.html).
  DFEE already uses half-size draft processing; any decode setting changes need
  output and camera-format validation rather than assuming a free speedup.
