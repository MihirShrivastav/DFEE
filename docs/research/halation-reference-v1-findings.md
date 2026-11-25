# Exposure-First Reference V1: Findings And Decision

Date: 2026-11-25. Branch: `scene-analysis-v2`.
Decision: **retain the offline transport reference; DO NOT integrate into the app.**
This completes the approved reference phase, not a production halation fix.

## What Was Implemented

See [the frozen contract and startup commands](halation-reference-v1-contract.md).
`tools/halation_reference.py` is independent of the application. Its input adapter
uses the existing full-size LibRaw camera decode and technical DCP characterization,
not the already developed default application RAW path. The adapter verifies exact
float-file round-trip and full/proxy means. There are no changes to rendering,
defaults, saved edits, UI, goldens, grain, bloom or installer.

Direct absorption, transmission, two-pass backing attenuation, normalized spatial
return and return absorption have a complete per-band energy ledger. An identity
response isolates transport; independent synthetic layer curves exercise processing
order. All fractions, curves and the virtual 36 x 24 mm gate are authored test
parameters, not CineStill measurements. Three decoded camera bands are only an
effective-band approximation. Energy conservation here does not establish spectral
or photographic fidelity.

## Numerical Results

- **22 reference tests pass.** Exposure scaling and superposition, equal-exposure
  treatment independent of object identity, growing source-area contribution,
  localized monotonic impulse/edge profiles, uniform-field interior response,
  complete loss accounting, anti-halation absorption, exact zero-return baseline,
  independent monotonic development, subpixel source integration, physical-scale
  convergence and rejection of under-resolved/invalid inputs are covered.
- Nine existing Release CTests pass, 63.94 seconds. Seven exposure-inspector,
  seven storage-guard and eight existing halation-inspector tests also pass.
  Timing is informational, not an acceptance blocker.
- Actual night / portrait / reflective cases complete at long-edge 1536 after
  **full-size** decode and area reduction. Maximum per-band energy-ledger residual
  across those cases is about `2.1e-12` relative-exposure-mm2, numerical roundoff.
- Authoritative returned-exposure previews (transport first, AREA reduce second)
  preserve their area integral to about `6.3e-14` relative error on these cases.
- Independently transporting at half resolution differs from that preview by
  **0.0904% night**, **0.0296% portrait**, **0.1073% reflective** relative L1.
  This is approximate, not an exact preview/export equivalence guarantee.
- Night 1536 versus 2048: **0.160995%** returned-field relative L1 difference;
  integrated return differs by `2.71e-6`, `3.34e-6`, `3.92e-6` relative RGB
  (less than **0.0004%** each). This is proxy convergence, not proof of full-size
  convergence for arbitrarily small lights or narrower scattering kernels.
- Synthetic Gaussian sigma 0.25 mm measures 0.25259 / 0.25065 / 0.25016 mm at
  successively doubled resolutions. The remaining width error is explicitly
  attributable to destination-cell integration and source-centre discretization.

Default assay fractions: direct .6 each, transmission .3 each, return absorption
`[.65,.12,.04]`, backing reflectance .2, per-traversal absorption .25, sigma .12 mm.
The uniform interior adds `[.0219375,.00405,.00135]` effective-band exposure per
unit incident exposure. This uniform warm change is accounted for, not canceled
by a hidden neutralizing operation. Radius/reflectance sensitivity uses .08/.24 mm
and .05/.4; these are analytical checks, not a search for a preferred stock look.

In the night image, mean red-band returned absorption is .0118614 in the lamp ROI
versus .0007027 in the no-entry-sign ROI (about **16.88 times** as much). That is
an exposure/area result, not classification: reflected surfaces still contribute
according to their measured proxy exposure. There is no lamp-size veto.

## Actual Image Review

Fixed-EV comparisons were opened and inspected, not inferred from test success.
The comparison columns use identical transforms and exposure; rows are 0 and -2 EV.
Overviews are reduced equally; selected crops retain proxy pixel scale.

- **Night identity response:** the lamp contributes instead of being rejected.
  No former sign-wide red cloud, detached outline or subtractive dark rim is
  apparent at the tested fractions. Return produces a subtle warm change, NOT
  the distinctive validated CineStill fringe sought by the user.
- **Clipped lamp:** the flat magenta core is already present in the technical
  zero-return baseline, including the -2 EV view. Returning exposure does not fix
  it. The earlier CFA audit found a large near-ceiling plateau, while camera-white
  and color-matrix treatment also affect its appearance. These observations do
  not uniquely identify the original lamp spectrum or recover its true radiance.
  No whitening, guessed spectrum or extra brightness was used to conceal it.
- **Synthetic development:** both zero-return and with-return night views have
  an unacceptable purple cast and badly rendered highlights. Thus these curves
  are useful processing-order fixtures but **rejected as photographic rendering**.
  This is not evidence that stronger returned exposure would be correct.
- **Portrait:** identity comparisons show a small global warm change rather than
  broad red skin/fabric halos. The uniform color/density effect is real in this
  model but its magnitude is uncalibrated. It cannot be called a faithful stock
  response merely because no strong artifact is visible.
- **Reflective highlights:** the actual red-car/chrome control has a mild warm
  change, not a sign-like red-object glow. No obvious detached fringe or dark rim
  is visible at overview inspection scale. Fine reflective-highlight fidelity is
  not established by that limited visual check.

The old production late-screen result is retained only as historical rejected
evidence (HAL-02C / HAL-02D); it is not a matched-exposure physical ground truth.
No production captures or reference tolerances were rebaselined to accept this.

## Evidence And Retention

Compact reports remain in `test-outputs`:

| Run | Report |
| --- | --- |
| Analytical suite | `hal03-reference-synthetic-release/report.json` |
| Night | `hal03-reference-night-final/report.json` |
| Portrait | `hal03-reference-portrait-final/report.json` |
| Reflections | `hal03-reference-reflective-final/report.json` |
| Night convergence | `hal03-reference-night-2048-final/report.json` |

Eight reviewed PNGs, copied with SHA-256 equality checks before pruning, remain
under `test-outputs/_retained/hal03-reference-reviewed/`: `night_lamp.png`,
`night_sign.png`, `night_overview.png`, `night_synthetic_layers.png`,
`portrait_overview.png`, `portrait_forehead.png`, `reflective_overview.png`, and
`night_2048_lamp.png`. In particular, preserve the rejected purple baseline image.

The first 2048 attempt exceeded its 96 MiB artifact budget and was stopped by the
storage guard. Its report is incomplete and is NOT acceptance evidence. Redundant
large overview outputs were replaced with compact overviews; the final 2048 run
completed within the **same** budget. TIFF compression was requested but the float
writer produced near-uncompressed-size files; only sample losslessness was verified.
Early adapter reports' `lossless_deflate_TIFF` storage label is consequently not a
verified compression claim; current code records the distinction explicitly.

After inspection, the established cleanup script was dry-run, its exact 69 paths
reviewed, then applied. It removed **502,115,897 bytes** of regenerable proxies and
redundant PNGs, retaining JSON, commands, input metadata and the selected comparisons
above. Manifest: `_retained/cleanup-20261125-153954-465/cleanup-manifest.json`.
**PFM/TIFF files and original comparison paths referenced by run reports have been
pruned.** Use retained PNG paths above; reproducing numerical proxy analysis needs
a new guarded run from the original read-only RAW, not a copied fixture collection.
For convergence, rerun the lower-resolution input before `--compare-to`.

Storage started at 97.98 MiB generated / 20.76 GiB free. It finishes at 108.56 MiB
generated / 20.74 GiB free, well below 1 GiB with more than 5 GiB free. No new RAW
collections, dependency environments, build snapshots or bulk C: evidence were made.

## Open Issues And Next Segment

1. Define and validate camera-effective-band -> film-layer exposure and layer/dye
   -> positive color readout. Authored camera-band identity and independent curves
   are not enough, especially around strongly clipped, mixed-color sources.
2. Keep the RAW ceiling/plateau uncertainty explicit. Missing saturated brightness
   and spectrum cannot be manufactured from this photograph. Separate processing
   losses that can be avoided from sensor information that is unavailable.
3. Obtain measured transport / PSF / sensitometry evidence if making a calibrated
   stock claim. Qualitative CineStill photographs cannot determine those parameters.
4. Only after a usable zero-return color baseline and a visually accepted return
   response, consider a separately versioned RAW app path, preview/export sampling,
   full-frame/crop geometry and saved-edit compatibility. Narrower kernels require
   another resolution audit, not a preview gain compensation.

Stop this segment here. Keep the valid transport and tests; do not integrate the
failed color rendering or keep tuning glow to compensate for it.
