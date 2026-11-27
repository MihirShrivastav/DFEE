# Film Character Roadmap 01

Date: 2026-11-27. Branch: `scene-analysis-v2`.
Status: native analysis prerequisite implemented in [10](implementation-10.md),
approved native color consumer delivered in [11](implementation-11.md).
Explicit tone/readout comparison is delivered in [12](implementation-12.md).
Placement ledger and the first authored Portra candidate are delivered in
[13](implementation-13.md); stock appearance acceptance and app integration remain
separate gates.

Shared fundamentals requested before stock tuning are delivered in
[14](implementation-14.md): native scene-tone, selective lightness and shaped
chroma curves with stage traces and five-scene controls. Placement/view ownership
remains open; the muted Portra candidate is not accepted and has not been retuned.

Update: [15](implementation-15.md) closes scoped offline exposure-stage ownership.
Input placement and creative film EV precede the look; output brightness remains
separate, ACES stays fixed. Proceed to own-space stock authoring under declared
conditions. Automatic camera exposure calibration remains unknown, not a reason
to postpone the next bounded profile experiment.

The first own-space color-authoring batch is now recorded in the
[Portra v2 implementation](portra800-profile-v2.md), with five RAWs, explicit color
targets and retained stage measurements. The separate [character guide](portra800-color-character-guide.md)
describes the photographic appearance in detail. V2 is an offline candidate for
review; broader skin/lighting acceptance and app integration remain open.

## Goal And Updated Direction

Deliver convincing, attractive, stock-distinctive photographs. Physical film
understanding is useful evidence, not a requirement to reproduce the chemical
mechanism in code. Authored color and tone transforms are legitimate components,
not a lesser fallback when measurements are unavailable. Label their provenance.

Keep the existing optical path as an experimental comparator. Its incomplete
spectral data prevent physical accuracy claims, not progress on a practical look.
Do not require a spectral solver or chemical coupling to build film character.
Shipping rendering, saved edits and source profiles remain unchanged here.

## Original Starting Point

These points describe the optical comparator when this roadmap was written.
Implementations 10-13 add a separate native character branch and explicit readout;
they do not retrofit these features into the optical paper comparator.

- `SceneFilmPipeline.render` applies input gamut policy, exposure mapping,
  independent development, optical/paper readout and output gamut policy.
- It does not consume the richer scene-analysis features. The material contract
  and dossier contain proposals which are not implemented color behavior.
- There is no dedicated authored exposure-dependent hue/chroma/cast stage.
- Portra 800 uses fixed filtration and scalar printer gain. Its negative-to-paper
  result is conditional on incomplete spectral support, not a stock-color target.
- Inspection of the existing Nikon portrait overview confirms the +2 film-EV
  row is brighter and paler. This is an observation, not a diagnosis: film
  exposure and output brightness are changing together in that comparison.
- Implementation 09 records zero final clamp delta for supported overview samples.
  That rules out final clipping there, not loss of color in earlier stages.

No new renders were generated for this roadmap. Existing evidence remains at
`test-outputs/portra800-raw-20261126`; source photos are untouched.

## Research And Reuse Decision

Sources checked on 2026-11-27:

1. [darktable color equalizer](https://docs.darktable.org/usermanual/development/en/module-reference/processing-modules/color-equalizer/)
   demonstrates scene-referred hue-selective hue, saturation and brightness
   adjustments. Reuse the established control concept; do not assume its working
   space or implementation drops directly into our signed ProPhoto input.
2. [darktable RGB primaries](https://docs.darktable.org/usermanual/development/en/module-reference/processing-modules/rgb-primaries/)
   describes primary mixing and neutral-preserving colorimetry controls. A small
   mixer is cheap, but cannot alone express arbitrary exposure-dependent color.
3. [darktable sigmoid](https://docs.darktable.org/usermanual/development/en/module-reference/processing-modules/sigmoid/)
   illustrates the interaction of tone rendering and hue preservation. Do not
   stack another display transform onto an already rendered paper output.
4. [Richard Photo Lab exposure comparisons](https://richardphotolab.com/blogs/post/find-your-film-stock-and-exposure-comparisons)
   supplies Portra 800 exposure examples with declared open-shade lighting,
   incident metering and neutral-preference Noritsu scans. These are observations
   of film plus lab readout, not isolated chemistry. Its exposure terminology does
   not establish a push-development experiment.
5. [Kodak Portra 800, January 2025 E-4040](https://www.kodakprofessional.com/sites/default/files/2025-07/e4040.pdf)
   supports daylight balance, balanced color and natural skin as qualitative
   constraints. It does not specify numerical hue shifts for our renderer.

Recommend conventional curves, channel mixing and hue-selective controls, with
explicit stage ownership. No novel solver is proposed. Inspect implementation
licenses before copying code; conceptual reuse is not code integration approval.

Alternatives: primary mixing alone is fast but underexpressive; a single 3D LUT
is useful for later acceleration but less traceable for initial authoring and
does not encode external analysis context; a full optical model has useful
controls but incomplete data and is not necessary for the visual objective.

## Proposed Architecture

```text
technical scene + input reliability
    -> explicit exposure placement
    -> versioned film-character transform
       (tone / hue / chroma / neutral-axis cast, separately inspectable)
    -> declared readout and one display rendering
    -> output encoding

optional qualified analysis -> bounded, reported assistance controls
optical comparator         -> separate comparison, not mandatory chemistry
grain / halation / bloom   -> separately owned spatial stages, not this batch
```

First compare an authored character stage on the existing positive readout with
a simple independently rendered scene-based branch. The former preserves current
work but may compensate for a defective paper rendering; the latter avoids that
dependency but needs its own tone/readout qualification. Choose using actual
photographs and stage controls, not presumed physical superiority.

Profile definition: own identity, tone response, hue-selective adjustments,
chroma response/compression, neutral-axis drift and smooth exposure dependence.
All parameters carry conditions and measured/observed/derived/authored labels.
No stock is defined as offsets from another stock. Hue shifts fade near neutral;
casts are separately authored and must not be accidentally neutral-preserved away.
Perceptual chroma, RGB saturation and neighboring-color convergence are distinct.

Feature use must name the signal and purpose. Begin with local exposure and color
coordinates plus propagated highlight reliability. Audit availability/alignment
before use; this document does not qualify existing rich-analysis fields. Global
histograms can inform diagnostics or an explicit assistance mode, not silently
change stock identity. Do not infer spectra from WB or invent missing highlights.
Fixed mode must remain local; optional adaptive mode reports its context and
bounded changes, and is tested separately for scene/preview stability.

## Sequenced Batch And Gates

**Prerequisite ANALYSIS-01..03:** the [analysis handoff audit](analysis-handoff-01.md)
now takes priority. Qualify and bind local exposure/color signals before stock
tuning, with explicit global assistance and honest spatial/reliability capability
states. [Implementation 10](implementation-10.md) now supplies native/offline
attachment; [11](implementation-11.md) delivers the reviewed local color consumer.
This supersedes the
earlier ordering that postponed analysis integration until COLOR-04.

1. **COLOR-01: diagnose and specify.** Instrument pre/post input mapping,
   development, paper readout and output mapping on the same samples. Record
   exposure, luminance, chroma, hue where defined and neighboring-color separation.
   Keep raw photometric comparisons separate from explicitly labeled view-only
   brightness-normalized diagnostic comparisons. No matching in default output.
   Build Portra 800's own evidence sheet across skin, reds, greens, blue/cyan,
   neutral shadows and highlights. Multiple examples/conditions, not one JPEG.
2. **COLOR-02: implement reviewed controls.** Select working coordinates, stage
   placement, established interpolation and explicit parameter bounds after
   COLOR-01. Add independent tone, hue, chroma/compression and cast controls with
   zero-strength bypasses. Do not double-count behavior already in the comparator.
   No custom residual/coupling solver is implicitly approved by this roadmap.
3. **COLOR-03: author and review Portra 800.** Render daylight, night, portrait and
   reflective-car cases in one sequential batch. Compare baseline, tone-only,
   color-only and combined results. Inspect skin/detail, color separation and
   highlights; preserve failures and revise the responsible stage.
4. **COLOR-04: further assistance and delivery.** Extend the established handoff
   only for demonstrated cross-image needs. Compare assistance off/on.
   Measure CPU/memory and preview/export agreement before any app proposal.

Required controls: exact disabled bypass, neutral/cast ownership, smooth hue wrap,
near-neutral stability, signed/HDR policy, uncertain-highlight behavior, exposure
versus readout separation, no banding or color collapse, fixed-mode locality and
source immutability. Numerical passes cannot replace photographic acceptance.

## Limits, Storage And Next Decision

Retain the optical uncertainty and pink underexposed-chrome issue; these do not
block an explicitly authored rendering branch. Do not disguise them as solved
by adding saturation or tint. No exact Portra calibration claim is supported.

Future producers use the shared research venv, active build and guarded runner;
64 MiB session cap, existing 1 GiB aggregate limit and 5 GiB free-space reserve.
Retain compact stage reports and selected comparisons, prune regenerable proxies.
No service, endpoint or new startup command is introduced by this document.

Next: COLOR-01 tone/readout diagnosis and researched stock authoring. ANALYSIS-02
and the approved ANALYSIS-03 local color controls are implemented in 10/11.
No custom solver or automatic exposure-fitting policy is implicitly authorized.

2026-11-27 progression: tone/exposure ownership and the conventional local controls
are implemented; COLOR-03 now has [v3 implementation/review](portra800-profile-v3.md).
The approved hue/chroma pack is an offline candidate with one narrow authored
target miss, not app promotion. Current next gate is photographic appearance and
broader corpus review. This supersedes the older COLOR-01 next-step sentence above.

Subsequent user review rejects v3's flat appearance. The current priority is
[curve/readout design 01](film-curves-readout-design-01.md): establish the composite
tonal response before more hue/chroma profiling. CURVE-01 reuses existing PCHIP
with fixed ACES; readout/color-depth and spatial experiments have separate gates.

CURVE-01 delivered in [16](implementation-16.md): standard v2 is the preferred
offline foundation after one shared-toe correction and repeated five-RAW review.
235 Python/11 native tests pass; proxy sampling differences are measured rather
than hidden. Next is CURVE-02 color depth/readout, not another palette-only or
spatial workaround. Stock appearance/app acceptance remains separate.
