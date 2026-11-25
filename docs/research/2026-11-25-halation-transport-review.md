# Halation: Replace Color Heuristics With Exposure Transport

Status: proposed design for user review, not implemented. Date: 2026-11-25.
Supersedes HAL-02D's stage/blend comparison as the immediate next step: first
establish what exposure information survives decoding. No production changes.

## Correct The Premise

Halation is light transport and additional exposure of film, not recognition of
red/orange objects. Red-selective response is not inherently wrong: the film's
layer arrangement and wavelength-dependent transmission matter. What is wrong
is treating a large red working-RGB value as proof of a strong halation source,
then compensating for false positives with a size-sensitive contrast veto.

Film receives light, not object identities. A reflected highlight can legitimately
halate. A lamp and a reflection producing identical incident spectral exposure
must receive identical treatment. Conversely, ordinary red paint must not gain a
special glow simply because its hue is red. Replacing this with a lamp/skin/paint
classifier would introduce another nonphysical dependency.

Primary references:
- [CineStill FAQ: halation and rem-jet](https://cinestill.film/pages/frequently-asked-questions)
  describes reflected light exposing the red-sensitive layer and reduced halation
  with anti-halation backing.
- [Dehancer: nature and simulation of halation](https://www.dehancer.com/learn/articles/halation-in-dehancer)
  describes layer-selective return exposure, red/orange variation, visible contrast,
  reflective highlights and film-format-dependent apparent radius. Its explanation
  is supporting context, not published calibration data for our implementation.

## Newly Verified Pipeline Constraint

Correction after the exposure audit: the DEFAULT RAW path uses the Adobe/DCP
developer, including tone/display rendering, then linearizes its limited output.
The separate LEGACY path in `cpp_engine/src/raw_decode.cpp` configures
linear-gamma 16-bit sRGB output, `highlight = 0`, and converts samples to floats
clamped to [0,1]. Neither path is an unbounded scene-exposure field. Capture
ahead of film normalization/baseline avoids additional clipping but cannot undo
clipping already introduced at RAW decode/color conversion.

This does not establish how much recoverable sensor headroom the particular RAW
contains. That requires measurements before/after white balance, color conversion,
and output quantization. Sensor saturation cannot be recovered; conversion-clipped
but unsaturated sensor information may still be usable. Do not invent brightness
above clipping or claim it recovered from a single saturated RGB sample.

## Proposed Model

Use an exposure-domain transport approximation:

    transmitted exposure -> wavelength-selective spatial scattering -> return exposure
    film response(direct exposure + return exposure) -> display rendering

Direct and return path coefficients need a bounded incident-energy budget. Use
nonnegative, normalized scattering kernels; do not peak-pool all bright samples
as though each occupied a whole proxy cell. Bright-source area and integrated
energy must survive reduction. Preserve subpixel lights through area/energy-aware
sampling or a separate sparse contribution, not a preview-only strength boost.

Use a small number of effective spectral bands/layer responses initially. RGB
cannot uniquely recover spectra, so explicitly call this an RGB-based transport
approximation, not measured film chemistry. Stock backing/return fraction,
effective layer coupling and physical spread determine the halo, rather than
red-object promotion. No full spectral inverse solver is proposed.

Develop direct and scattered exposure together, before the stock's nonlinear
response. Adding red light after RAW baseline clipping is only a comparison
control, not a physically complete implementation. A usable prototype must make
the exposure/normalization/film-response boundary explicit; moving the existing
screen compositor earlier is insufficient.

Visible halos should emerge from the difference between developed exposure with
and without scattering. Contrast can affect visibility without vetoing source
interiors. A uniform field has no localized halo edge, but may have a small stock
density/color change: requiring identically zero scattered exposure there is not
a general physical law. Keep creative threshold/color controls separate from
the modeled transport, with documented exposure-domain meanings.

## Bounded Roadmap And Acceptance

1. **Exposure audit first.** Measure RAW sensor/output clipping and representative
   lamp/sign/skin values across decode, WB/color conversion, preview reduction and
   film normalization. Distinguish actual sensor saturation from processing loss.
   Do not alter the normal RAW decoder yet. Report the usable exposure range and
   what cannot be recovered. Stop and review this finding before a decode upgrade.
2. **Offline transport prototype.** With explicit exposure assumptions, compare
   bounded band-selective scattering developed jointly against the current late
   screen blend. Start with analytic patches and the same night RAW; no UI/default
   tuning or automatic golden replacement. A wider dynamic-range working branch
   may be needed; do not silently change every existing RAW render to obtain it.
3. **Logic and visual review.** Cover dim/bright red paint, equal-exposure lamp and
   reflection, neutral/tinted lights, extended sources, source-area and +/-EV sweeps,
   clipped highlights and portraits. Inspect radial profiles and equal-scale
   on/off crops. Require continuous exposure response, no arbitrary source-size
   collapse, a localized fringe at the actual lamp and no unrelated purple wash.
   Uniform-field exposure and visible edge behavior are tested separately.
4. **Integration only after acceptance.** Keep proxy memory bounded, make frame
   scale/film format consistent in preview/export, preserve exact off bypass and
   separate bloom/grain, then test full RAW/TIFF exports and actual app interaction.
   TIFF is an explicitly limited approximation because original exposure/spectra
   are unavailable. Preserve old saved rendering behavior through an explicit
   version/migration decision rather than silently replacing it.

No semantic segmentation, learned brightness hallucination, grain work, parked
spectral solver or repeated radius/gain search. Film/material measurements are
not available, so stock coefficients must be labeled authored approximations.
The immediate deliverable is an exposure audit and a reviewed prototype contract,
not a claim that this architecture already produces faithful CineStill output.
