# Camera-To-Film Boundary: Next Batch Review

2026-11-26. Research/proposal only; **no new film mapping implemented**.

## Where We Are

The offline baseline now has supported Bayer RCD and Fuji X-Trans Markesteijn float
paths, technical camera characterization and a separately controlled ACES view.
The Fuji input experiment can remove the false purple core, but its observed
plateau classifier is not qualified as a universal clipping policy. Original
observations and reconstruction estimates must stay distinguishable.

That finishes the float-transport prerequisite. The next major task is not another
demosaicer/threshold survey: it is defining what film receives and how negative
and reversal development differ. Canon sRAW remains a separate input case; a
genuine CFA skin control is still missing from the integrated acceptance corpus.

## Existing Code And Decisions To Retain

- `develop_scene_linear` produces signed, unbounded linear ProPhoto/D50. Its WB,
  profile, relative scale and view-only exposure have explicit provenance.
- `FilmDensityPrototype` already separates material density/transmittance from
  diagnostic positive viewing. Reuse that boundary and its numerical/shadow tests.
- The experimental Portra profile uses identity `record_matrix`; that is a control,
  not measured film-layer sensitivity. The old constrained candidate failed the
  published COL-01A gate. Do not rebrand or refit it under a new task name.
- The prior recovery solver remains parked. No custom per-pixel spectral solver,
  sign clipping disguised as energy conservation, automatic exposure matching or
  unmeasured chemical coupling is approved by this review.

## Industry And Implementation References

[ACES input transforms](https://docs.acescentral.com/system-components/input-transforms/)
define camera-to-relative-exposure conversion, not a film's spectral sensitivity.
[Kodak's guide](https://www.kodak.com/content/products-brochures/Film/kodak-essential-reference-guide-for-filmmakers.pdf)
provides the physical exposure/development framework; the existing stock datasheet
fixtures remain the material evidence. These support separating camera preparation,
film records, material development and output, not calling ACES film chemistry.

The maintained [spektrafilm reference](https://github.com/andreavolpato/spektrafilm)
(formerly agx-emulsion) now documents separate linear-in/linear-out runtime and LUT
builder packages. It is a useful existing implementation to audit before building
another mapping. Its reference reconstructs hypothetical spectra and separates
negative, print and readout stages; it does not recover unique source spectra.
The current default installation includes GUI/LUT dependencies, so **do not install
it blindly** into this project. Audit a pinned core/API and required assets first.
Its code/data/LUT terms differ in the current documentation and need artifact-level
review before reuse; no shipping license conclusion or package adoption is made here.

[Jakob/Hanika 2019](https://rgl.epfl.ch/publications/Jakob2019Spectral) is an established
efficient spectral-upsampling reference, but its reflectance-domain guarantees
cannot simply be applied to arbitrary signed HDR scene coordinates or clipped
mixed-light sources. Citing it does not authorize reopening our failed solver.

## Approaches And Tradeoffs

| Approach | What it buys | Concrete limit / decision |
| --- | --- | --- |
| Existing identity effective records | Fast control; existing density machinery can be exercised immediately | Not film sensitivity or calibrated color. Keep as a labeled baseline only. |
| Another authored or constrained 3x3 fit | Small CPU/storage cost | Repeats the rejected experiment unless new evidence changes its assumptions. Do not restart it. |
| Audit one established forward reference, then evaluate a compact mapping/LUT | Reuses established machinery; potentially practical runtime | Domain, illumination, positivity, interpolation and licensing must be checked. Candidate review first; no automatic adoption. |
| Per-pixel custom spectral inversion | Explicit hypotheses in principle | Underidentified, expensive and already parked. Not the default next step. |
| A cinema look LUT applied to the ACES preview | Quick pleasing appearance | Already display-rendered input and no valid pre-development exposure for halation. Reject as this task's physical foundation. |

**Recommendation:** implement the explicit scene-to-material boundary and separate
negative/reversal scaffolding first, using identity only as the named control.
Audit ONE established forward reference as a potential later mapping candidate,
against our existing fixed spectral-forward benchmark. Do not invent another
solver or download a new stack merely to postpone material work.

## Proposed Combined Implementation Batch

1. Define a versioned scene-input/film-record contract before modifying material
   math. Retain signed scene RGB, actual camera/WB/DCP identity, explicit scene and
   film exposure separately, and known clipping/estimate provenance. Do not call
   interpolated/reconstructed RGB three independent sensor measurements. Current
   count-only provenance is not a per-pixel reliability/influence mask; expose that
   missing capability rather than claim spatially exact certainty.
2. Connect the existing density control through that interface without changing
   its mapping or goldens. Name it `identity_effective_records_control`, carry
   negative/zero/above-one diagnostics, and retain the explicit unsupported-domain
   behavior. A signed colorimetric coordinate is not a negative photon count; do
   not silently floor it and call the boundary physically valid.
3. Define negative versus reversal material/readout contracts using the existing
   negative fixture and reviewed E100 evidence. Separate exposure-to-density from
   dye/readout/print/view conventions; don't invert a finished negative picture
   and label it slide film. Keep measured curves distinct from authored viewing.
4. Run one bundled no-spatial comparison on the established daylight/reflection
   controls and a genuine CFA skin input if available. Keep uncertain Fuji lamp
   samples explicitly uncertain. Include exposure ramps and colored controls;
   compare density and positive readout separately, not just attractive previews.
5. In the same review, pin/audit the chosen existing reference's minimal core,
   domains, assets, licensing and memory/CPU costs. Only a suitable, reviewed
   candidate earns a mapping implementation/evaluation; otherwise retain the
   interface/material progress and document the specific gap. No open-ended tuning.

Exit: working explicit boundary plus a negative/reversal comparison and a clear
mapping accept/revise/hold decision. No all-stock calibration, app migration,
installer, grain or renewed halation integration in this batch. ACES remains the
no-film viewing reference; a positive film readout must not be blindly rendered
through a second complete scene-to-display tone transform.

Use the active build, read-only RAWs, one shared dependency cache and guarded
sequential producers. Retain compact reports/crops under a declared 64 MiB session
budget; make dependency/asset costs explicit before downloads. Missing calibration
captures limit accuracy claims, not the ability to build this controlled pipeline.
