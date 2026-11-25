# Scene-Referred RAW Baseline Review

Date: 2026-11-25. Branch: `scene-analysis-v2`.
Status: researched proposal for user review. Documentation only; no decoder,
renderer, default, saved-edit, stock, grain or halation changes in this review.

## Direction And Scope

User direction: move beyond matching Lightroom's developed appearance as the input
to film emulation. Build a more controlled foundation, informed by photography
and cinema practice, for negative and slide film, halation and eventually grain.
Preserve the observation that less-rendered RAW views may be a useful foundation;
do not mistake flat appearance for log encoding or validated scene exposure.

Recommendation: own the orchestration, exposure conventions and film/output
contracts, while reusing proven decoding and camera characterization. "Our own"
does not mean inventing a demosaicer or discarding useful DCP color matrices.
Technical profile matrices and an Adobe-developed look are different things.

This refines rather than restarts the
[November 18 RAW-first roadmap](2026-11-18-film-rendering-upgrade-roadmap.md).
The important next deliverable is a validated **zero-film camera baseline**, not
another speculative film curve, matrix fit, spectral solver or glow adjustment.

## Verified Current Boundaries

| Existing stage | Observation | Decision |
| --- | --- | --- |
| Default `decode_developed_raw` | Adobe-parity development occurs before film; de-encoding sRGB does not remove that rendering. | Keep as the compatibility path, not the new physical input. |
| `dcp::decode_raw` / `develop_scene_linear` | Technical camera RGB and signed ProPhoto/D50 characterization already exist, without look/tone rendering at the latter stage. Earlier integer decode limits remain. | Reuse and audit; do not create a third equivalent decoder. |
| Current film normalization | Bright values can be driven toward neutral before material tone/color. | Do not carry this operation into a claimed exposure-preserving baseline. |
| Current material stack | Rendered tone, color, grain and spatial appearance operators; Kodachrome profile explicitly compensates for a developed RAW baseline. | A double-rendering concern is supported, but this does not diagnose every slide failure. |
| Density prototype / reference output | Material and positive viewing responsibilities already separated; input records and output are still approximations. | Retain useful infrastructure and disclose its limits; no finished stock claim. |
| HAL-03 | Bounded transport passes analytical tests; technical clipped lamp and synthetic development have unacceptable color behavior. | Keep reference and tests; no production promotion. |
| COL-01A / spectral recovery | One matrix candidate rejected; recovery investigation parked without a qualified replacement. | Neither is reopened or silently accepted by this baseline review. |

Sources: `cpp_engine/src/raw_decode.cpp`, `dcp_developer.cpp`, `renderer.cpp`,
`solver.cpp`, `profiles/stocks/kodachrome_64.yaml`, the density/output contracts,
and [HAL-03 findings](halation-reference-v1-findings.md).

## Industry Lessons And Limits

Primary sources checked for this review on 2026-11-25:

- [ACES input transforms](https://docs.acescentral.com/system-components/input-transforms/)
  separate camera characterization into a relative-exposure interchange domain.
- [ACES output transforms](https://docs.acescentral.com/system-components/output-transforms/)
  separate scene-to-display rendering from device encoding. ACES 2 also explicitly
  addresses tone and color-volume mapping. This is an architecture reference, not
  a film-chemistry model or a decision to migrate the app to ACES.
- [ARRI LogC](https://www.arri.com/en/learn/camera-systems/image-science/log-c)
  distinguishes scene-based logarithmic encoding from the transform needed for
  display. Log encoding is not itself film emulation or a source of extra sensor
  information. Do not apply ARRI camera-specific characterization to other cameras.
- [darktable tone mapping](https://darktable-org.github.io/dtdocs/en/overview/workflow/tone-mapping/)
  illustrates the photographic scene-referred approach of deferring display-range
  compression. This development manual is an architectural reference, not a pinned
  library or permission to copy its implementation/licensed assets.
- [Kodak E100 technical data](https://business.kodakmoments.com/sites/default/files/files/products/e4000_ektachrome_100.pdf)
  describes transparency film, E-6 processing and published characteristic records.
  Use reversal-specific evidence, not a generic negative curve plus saturation.
  These data alone do not calibrate a digital camera, scanner, dye model or Kodachrome.

Engineering inference: the useful common principle is separation of capture,
material/look behavior and viewing. A flat input plus a cinema LUT is not enough.

## Approaches Compared

| Approach | Benefit | Limitation | Recommendation |
| --- | --- | --- | --- |
| Continue compensating over the Lightroom-like baseline | Existing edits stay familiar. | Already rendered tone/color and lost highlight information constrain material behavior. | Compatibility only. |
| Reuse technical RAW, native linear ProPhoto/D50, explicit view and versioned film boundary | Smallest change, existing tests/context and no new full-image color-space migration. | Requires exposure/view validation and a defensible effective-film mapping; not spectral energy. | First baseline candidate. |
| Migrate immediately to a complete ACES working/output stack | Established interchange and display framework. | Dependency, color-space and output-look changes; does not identify film-layer response or fix saturated sources. | Compare as a reference, not an immediate rewrite. |
| Make a flat/log image and grade or LUT it | Familiar controls and efficient look delivery. | Flatness is not validation; misses the identified physical-domain boundaries. | Optional future encoding/view, not the transport/material foundation. |
| Reconstruct spectra for every pixel | More explicit hypothetical spectral evaluation. | Underdetermined inputs; prior route unqualified; runtime/data burden. | Remains parked. |

## Proposed Architecture

```text
RAW decode + level/reliability evidence
  -> technical camera characterization + declared WB / reference exposure
  -> scene-referred working image
       -> no-film diagnostic view -> display                 [baseline branch]
       -> effective film-band exposure + pre-development transport
          -> negative OR reversal material response
          -> declared positive readout / print / transparency view
          -> output gamut handling + device encoding          [film branch]
```

Important contracts:

- Reference scene data are not required to look flat or attractive when directly
  displayed. Users see a controlled view; film never reads back that displayed view.
- Keep floating-point values above one and valid signed colorimetric coordinates
  at the technical working boundary. They are not nonnegative physical band energies.
  The effective-band transport representation needs its own explicit mapping and
  tests; do not silently clip signed ProPhoto and call it photon conservation.
- Full sensor radiance/headroom is not established by that float representation.
  The existing decode has earlier integer limits and the night RAW has a ceiling
  plateau. Avoidable processing loss and irrecoverable capture loss stay distinct.
- Define exposure placement independently of scene median, film ISO and display
  brightness. The existing Lightroom-parity exposure table is not absolute camera
  radiometric calibration. Without known-light targets, do not claim lux-seconds.
- Technical WB/adopted white and virtual film illuminant/filtration are separate
  concepts. Do not neutralize every tungsten room or sunset, or assume as-shot WB
  supplies a measured illuminant spectrum. Mixed lighting remains uncertain.
- Negative development and reversal development/readout need separate contracts.
  A negative-positive reference output cannot simply be renamed as slide output.
  Start with documented E100, not an assumed Kodachrome/E100 equivalence.
- Do not run a full scene-to-display tone transform blindly after a film readout
  which already establishes positive tone. Specify where dynamic range is mapped
  in each branch, to avoid replacing the current double-rendering problem with a
  film-plus-full-ACES double rendering.
- Halation remains pre-development secondary exposure. A better baseline enables
  correct inputs but does not establish stock PSF/return coefficients by itself.
- Grain may eventually be related to material-density variation and output scale,
  but changing the baseline does not automatically fix artificial grain. Retain
  deterministic/bounded infrastructure; grain implementation remains parked.

## Bounded Implementation Sequence For Review

### BASE-01A: Zero-Film Baseline Contract And Reference

Reuse the existing technical RAW API, audit WB / exposure conventions, and add
one explicit, versioned no-film viewing reference. Keep input exposure controls
separate from display-only controls. Select the viewing implementation only after
comparing the existing native views with an established scene-to-display reference;
do not start a new arbitrary S-curve tuning cycle. State whether it is authored or
an identified standard transform, and review dependencies/licenses before reuse.

Use fixed synthetic neutral/colored ramps plus existing night, portrait, reflective
and daylight RAWs. Include known failing slide examples when identifiable; those
are validation subjects, not sources for invented physical parameters. No new RAW
copies or full-resolution dump collections. Initial output is compact metrics and
equal-scale selected views under the existing research storage supervisor.

Acceptance: pre-view exposure scaling, no look/tone leakage into technical data,
explicit signed/above-one handling, neutral and colored exposure trajectories,
processing/capture-clipping distinction, unchanged underlying data when changing
only the view, orientation/geometry correctness and stable preview sampling.
Inspect skin, sky, foliage, lamps and chrome; diagnose the existing magenta core
by stage without automatic whitening or guessed radiance. A clear warning for
irrecoverable input uncertainty is valid; a concealed failure is not.

First review deliverable: which domains are trustworthy, what causes the dark /
contrasty diagnostic appearance, selected baseline-view rationale, fixed visual
comparisons and unresolved issues. Stop for review before fitting film response.

### BASE-01B: Film Input And Readout Qualification

Define effective film exposures using the already implemented benchmark and
previous rejection/uncertainty findings. Compare viable mappings and freeze one
candidate and held-out gates before fitting. Reuse density infrastructure where
valid; retire HAL-03 synthetic curves as photographic candidates. No camera RGB
equals-film-layer identity assumption without explicit qualification.

Separate negative material + defined positive readout from reversal material +
transparency readout. Start with one documented negative stock and E100 only when
source/readout contracts are available. Stock fidelity, camera consistency and
diagnostic view attractiveness are three different tests. Missing measurements
remain open issues, not permission to call a hand-tuned match calibrated.

### BASE-01C: Spatial Revalidation And Versioned App Integration

Only an accepted pointwise baseline/material path earns HAL-03 re-evaluation,
bounded preview/export integration and later density-aware grain review. Preserve
old app renders and saved edits through a separately versioned path. Audit all
downstream linear-sRGB assumptions before sending wide-gamut scene data into them.
Use fixed reporting, active builds, cancellation and memory checks; CPU timings on
the user's occupied laptop are informative, not a standalone rejection gate.

## Current Decision

Recommend approving **BASE-01A first**, not an all-stock rewrite or a new spectral
research cycle. It is an offline validation milestone; production behavior remains
unchanged until review. This document creates no new app endpoint or startup mode.
