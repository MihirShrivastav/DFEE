# FilmLab analysis-to-emulation contract, version 1

Status: proposed design for review, not an implemented interface. This document
governs the existing FilmLab renderer, not the separate scene-to-film research
renderer. Goal: give a stock a consistent description of a picture while keeping
the stock, rather than the picture's overall statistics, responsible for its look.

Implementation update: `EmulationExposureV2` now provides the shared local
exposure handoff to existing color-response and crossover consumers. It validates
proxy geometry and finite values and applies material EV once to the lookup, not
the pixels. This is one implemented slice, not the complete feature contract.
It works with the existing developed-input luminance proxy, not the research
pipeline's scene-referred values. No stock or desktop default was changed.

## What exists today

The desktop requests `filmic_v4` and `scene_analysis_version=2`. Its native
preview analysis builds `SolverInput`, `ZoneMasks`, and `SpatialMasks` from a
developed preview. The solver uses tonal and spatial summaries, clipping estimates
and optional RAW camera-bias information. V2 uses broad bright-region area for
placement, suppresses placement for Preserve, and uses exposure-referenced local
zones in the color response and crossover. It can therefore change existing looks;
it is not merely collecting data. See `cpp_engine/src/session.cpp`, `solver.cpp`
and `renderer.cpp`. Current consumers include explicit scene assistance; the
restrictions below are migration requirements, not claims about all current code.

The separate research `SceneAnalysis` computes more detailed per-pixel exposure,
Oklch color and reliability heuristics in a technical linear ProPhoto/D50 path.
Its experimental `film_character` consumes some of those local features; desktop
FilmLab does not consume that entire object. Global distributions and spatial and
capture summaries there are not all material-response inputs. Do not substitute
one system's values for the other's simply because their names match.

## Intended flow and ownership

`RAW or rendered input -> declared input conversion -> local analysis -> explicit
exposure decision -> stock tone and color -> optional print/readout -> display`

1. The input adapter declares its color space, transfer function, white point,
   crop, orientation, dimensions and provenance. RAW conversion owns decoding,
   black correction, white balance and camera characterization. The current app
   RAW developer includes an Adobe-like rendering baseline; do not label its
   developed pixels untouched scene-linear RAW. Rendered input has already been
   developed; honor its embedded/declared profile and do not reapply camera WB.
2. Analysis reads a declared stage and never mutates it. The contract must name
   the exact linear working space and transform used for each producer. The
   research path's ProPhoto/D50 coefficients and 0.18 EV reference cannot be
   assumed valid for an arbitrary desktop buffer. A proposed adapter must provide
   an explicit transform and validate it, not silently reinterpret RGB values.
3. Scene, film and output exposure are distinct EV values. Each multiplier is
   applied at its named owner exactly once. A zone lookup can reference the
   resulting effective film exposure but must not multiply the image again.
   Preserve means no automatic scene placement; any Auto/Lift/Darken assistance
   is explicit and reported. No hidden histogram-driven stock recalibration.
4. The stock owns its tone curve, color and exposure response; print/readout and
   display own their own transforms. Analysis may select a local position on a
   fixed stock response, not infer a different stock from a photo's subjects.

## Feature handoff

All entries below are proposed unless described as current above. Valid means
finite, in a declared space and bound to the same image, crop and orientation.
Unavailable is distinct from zero. An unsupported color space or nonfinite input
must fail visibly at the adapter boundary, not render with silently wrong units.

| Feature | Units and validity | Consumer and pixel effect | Missing/unreliable fallback |
| --- | --- | --- | --- |
| Input and exposure provenance | input kind, profile, space/white, transfer, applied WB and EV stages | Adapter and diagnostics; conversions and explicit EV affect pixels | Unsupported or ambiguous space: reject; missing optional metadata: mark unknown |
| Local luminance and exposure | linear luminance and log2 stops relative to a declared reference; nonpositive Y has no finite EV | Tone and stock zone selection; can affect pixels | Keep signed source for conversion; use a documented bounded low-exposure zone for nonpositive Y, not an invented luminance |
| Smooth local zones | normalized nonnegative weights with declared EV boundaries | Tone/crossover/color select a stock's fixed local response; can affect pixels | Recompute from valid local exposure; if impossible, use documented neutral response or reject if essential |
| Local hue, chroma, lightness | named perceptual space, hue radians with wrap, dimensionless C and L; hue undefined near neutral | Stock color mapping/compression; can affect pixels | Fade hue-specific effects smoothly to zero near neutral, preserving neutral axis |
| Hue reliability | heuristic 0..1 based on color separation/lightness, not physical certainty | Attenuates hue-dependent treatment; can affect pixels | Zero for undefined hue; never use as sensor clipping confidence |
| Highlight/capture reliability | per-channel mask if genuinely available; provenance and definition required | Diagnostic and any separately approved highlight handling; can affect pixels only in that named stage | Unknown stays unknown; do not infer spectrum, brightness or white color from clipping estimates |
| Global tonal/color summaries | histograms, quantiles or fractions, with domain, sampling and units | Diagnostics and explicit user-selected exposure/assistance; may affect pixels only when that option is active | Unavailable means no automatic assistance, not a fabricated statistic |
| Spatial estimates | region/edge/texture measures, scale and method | Diagnostics or separately approved spatial effects, not stock-wide palette inference | Disable optional consumer; never infer object identity or manufacture glow |
| Geometry and sampling | full and proxy dimensions, orientation, crop, mapping and filter | Same local position at preview/export; controls sampling, not artistic intent | Recompute or reject inconsistent mapping; no stretching masks to unrelated crops |
| Camera and capture metadata | camera/profile identity, WB, ISO and clipping provenance when known | RAW conversion and optional explicitly declared diagnostics/effects | Unknown stays unknown; ISO and WB do not recover lighting spectrum |

Cache keys must include image identity, decode/profile and settings affecting the
analyzed stage, crop/orientation, resolution and contract version. Preview and
export use the same declared placement and stock parameters; test sampling error
at equivalent image positions. A downsampled proxy is not identical to analyzing
the full image after nonlinear transforms, so record sampling and tolerance.

## Avoid counting effects twice

- The tone stage owns the stock's toe, midtone contrast and shoulder. The output
  transform owns display mapping; compare intermediate stages to catch a second
  contrast curve or automatic exposure adjustment.
- Color response owns hue-specific movement and local chroma treatment. Density
  and compression are separate existing operators, but their cumulative effect
  must be measured together; neither should secretly repeat highlight desaturation.
- Crossover is the stock's exposure-dependent color bias. Apply it once in its
  designated stage; camera WB and user tint remain separately named controls.
- Negative, reversal and monochrome profiles share the same contract. Their
  response/readout differs by declared stock type and parameters; monochrome has
  no post-conversion hue mapping, although input colors can affect its tonal mix.
- Grain, bloom and halation are independent effects and are not prerequisites for
  approving the tone/color migration.

## Evidence and limits

After the shared-exposure handoff was introduced, all eight Astia portrait
stage JPEGs (four stages at each analysis version) were byte-identical to the
retained pre-change outputs. This checks that example, not all stock/input modes.
The candidate run is `test-outputs/astia-contract-portrait-20261130`; the baseline
is `test-outputs/astia-stage-portrait-20261130`. Outputs remain regenerable.

The retained active-build stage comparison uses one profile and same controls,
with grain and halation requested off, at analysis versions 1 and 2. For Astia,
mean absolute difference in JPEG code values /255 at baseline, tone, color and
final was portrait: 0.000, 0.000, 4.079, 4.645; flower: 0.467, 0.484, 2.577,
2.914. Files: `test-outputs/astia-stage-portrait-20261130` and
`test-outputs/astia-stage-flower-20261130`. The largest jump occurs by the color
stage. JPEG quantization, stage ordering and possible multiple operators mean
this does not isolate one operator or prove a look. The versions are modes of
the current build, not a comparison against the old packaged executable.

## Migration and verification

1. Review this contract and audit actual space, exposure and cache ownership.
   Implement an adapter and identity/neutral cases before enabling new consumers.
2. Connect only signals with defined validity and a demonstrated use; report which
   path and fallback ran. Add tests for exposure once, fixed local response when
   unrelated content changes, neutral handling and smooth zone/hue transitions.
3. Migrate Astia first; isolate tone, hue, compression and crossover contributions
   and review photographs. Test negative and monochrome regression controls.
4. Test RAW and rendered inputs, bad/missing metadata, signed/HDR values, crop,
   orientation and preview/export consistency. Numerical passes do not approve a
   stock: photographic review is required.
5. Before release, document before/after examples and the compatibility impact.
   Per user decision, existing saved edits automatically adopt upgraded rendering
   when released; their appearance can change. This phase changes no saved edits,
   profiles or defaults. Do not imply old appearances are guaranteed.
