# Scene-To-Film Design

Started: 2026-11-26. Branch: `scene-analysis-v2`.

Status: **native adapter and offline runner handoffs qualified on scoped inputs;
no app migration**.

**Gold 200 offline build:** the [implementation and review](gold200-implementation-02.md)
delivers an independent tone/palette/depth/compression/cast profile, exposure
brackets, restrained finish and render-command selection. The
[character guide](gold200-color-character-guide.md) and
[G1 cast qualification](gold200-cast-foundation-01.md) retain the evidence and
mechanism boundaries. App migration remains separate; this is authored appearance,
not measured film chemistry. The subsequent v2 candidate corrects barely visible
warmth and excessive blue/cyan gain; v1 remains frozen for comparison. The
`gold200` command now selects v2 for user visual review, not an exact-calibration claim.

**Render your own RAW:** [command guide](render-raw.md), for example
`.\render-raw.ps1 'E:\new_raws\9503186366.rw2' k64 -Exposure 2`.
Select Portra 800, K64 or Gold 200; clean PNG output, automatic guard and temporary cleanup.
Finished photos and settings go to `user-exports`, separate from research evidence.
Current limit: 1024-pixel long edge. K64 and Gold include their frozen finishes;
`-Finish off` keeps the original tone/color-only render. Portra is unchanged.

[Portra 800 / K64 comparison](stock-comparison-01.md): four matched RAW pairs,
same early exposure and view, all spatial effects off. Reviewed overview and
native crops show actual current tone/color differences; no profile retuning.

[Acutance implementation 32](implementation-32.md) delivers the approved offline
off/Gaussian/guided comparison with K64 v2 frozen, isolated hash-pinned dependencies,
96 synthetic checks and four reviewed RAWs with native crops. Retain the restrained
guided candidate offline; app/default and full-RAW sampling promotion remain held.
Authored halo tiles agree, but source-first and output-grid filtering differ:
photographic scale/parity and native fabric/bokeh evidence are the next gate.
The preceding [audit/proposal](kodachrome64-acutance-review-01.md) remains the source
and reuse-decision record. 470 research tests and fourteen native suites pass.
No shipping rendering changes.

[Tone/color interaction 31](implementation-31.md) isolates a small shadow/upper
response alternative with the v2 palette fixed. Four RAWs and matched -1/0/+1 EV
comparisons retain exact v2 controls. Benefits are modest, and upper brightness
misses an additional original target: retain for comparison, hold promotion.
Next major gap is separately researched acutance, not another saturation pass.
458 research tests and fourteen native suites pass; no app/default changes.

[Unseen RAW review 30](implementation-30.md) tries six newly added files with
frozen K64 v2: five render and are reviewed; Sony RX10 V lacks the installed
technical profile and remains explicitly pending. 450 research tests pass.
New yellow/red architecture, blue paint, foliage and sunlit skin expand evidence,
not final stock acceptance. No coefficients, defaults or shipping behavior change.

Latest: [K64 coordinated palette 29](implementation-29.md) implements one
exposure/hue/chroma-dependent v2 candidate and reviews six RAWs at -1/0/+1 EV.
505 numerical checks, 444 research tests and fourteen native suites pass.
Retain the authored candidate for review, not default promotion or measured K64
acceptance. Displayed yellow/highlights, warm-skin range and missing family
coverage remain open; tone and acutance are not declared finished.

Current camera-color result: [cross-camera review 01](camera-color-review-01.md)
selects an inverse-ColorMatrix/Bradford offline candidate after seven RAWs across
five manufacturers. [Stage v1](camera-color-stage-v1.md) requires fresh analysis
on corrected pixels. [Implementation 17](implementation-17.md) delivers the native
offline handoff and unchanged Portra controls on five RAWs. Next: tone/readout review;
app promotion and final tone/viewing remain held.

[Readout/depth review 02](readout-depth-review-02.md) replays 270 retained stage
traces and proposes a bounded depth/readout ablation. Numerical evidence is not
photographic acceptance; rendering-control changes await review of that batch.

The subsequent five-photo comparison is recorded in [implementation 18](implementation-18.md).
See [engine build status 01](engine-build-status-01.md) for implemented versus
unfinished visible-look features and next decision gates; not all analysis
signals or earlier spatial effects are integrated into this new path.

[Finished tone targets 01](finished-tone-targets-01.md) defines explicit authored
shadow/middle/highlight goals and a numerically feasible existing-PCHIP proposal.
[Implementation 19](implementation-19.md) implements and qualifies that native
candidate, then reviews three arms across five RAWs. Accept it as the next offline
tonal foundation; final Portra and app/default promotion remain held. Next: bounded
color/depth and neighboring-exposure review on this frozen tonal foundation.

[Implementation 20](implementation-20.md) closes that bounded pass: four new
look-development photos plus the portrait anchor, fixed-profile exposure brackets,
reviewed crops and one explicit unsupported Olympus camera. Keep the local look
frozen for spatial assembly; no app/default migration or new stock calibration.

[Implementation 21](implementation-21.md) starts spatial assembly with an isolated
authored readout-grain adapter. Scene tone/color remains fixed; grain off is exact.
Halation/bloom are next, then Kodachrome 64 as requested. No app/default migration.

[Halation/bloom review 01](halation-bloom-review-01.md) audits the existing transport
and proposes an explicit signed-scene source boundary and pre-character stage
order. The user approved implementation; no legacy glow compositor is promoted.

[Implementation 22](implementation-22.md) delivers the approved isolated native
spatial stage, fresh-analysis handoff and guarded photo runner. Numerical checks
pass; [photographic findings 22](spatial-findings-22.md) record the actual review
and scoped decision, not implied production readiness.

[Implementation 23](implementation-23.md) completes the scoped combined grain/
spatial review on night, portrait and flower with unchanged controls. Next is the
[Kodachrome 64 evidence audit and roadmap](kodachrome64-review-01.md): independent
reversal tone/color targets for review, not a renamed Portra or shipping change.

[Implementation 24](implementation-24.md) delivers its independent tone-only
candidate: eleven absolute neutral targets, native/independent curve checks and
flower/portrait/night review. Accept as the K64 color-authoring foundation, not a
finished stock or measured K-14 calibration. Next: independent palette/depth and
colored exposure checks; desktop and existing stock profiles remain unchanged.

The [detailed K64 character guide](kodachrome64-color-character-guide.md) now covers
its own per-color, tone, exposure, texture and lighting goals at the same level
as the Portra guide. The [first K64 color design](kodachrome64-color-design-v1.md)
translates those into authored effective-response targets and a bounded next
implementation batch. These documents do not add or qualify a color profile.

[Implementation 25](implementation-25.md) subsequently delivers that fresh K64
color candidate with unchanged tone: separate hue/chroma/depth controls, controlled
extreme growth and zero additional cast. The 8,213-swatch/four-ablation atlas passes
506 response checks; six RAWs and -1/0/+1 exposure brackets were reviewed. Retain
for appearance review, not final stock acceptance or app promotion. Bright exposed
colors, texture/acutance, lighting and parity remain separate open gates.

[Implementation 26](implementation-26.md) diagnoses the pale high-exposure result:
extra authored pre-view tone lift contributes to the display color change, while
the local color stage partly offsets it. Retained traces replay exactly; actual
petal/skin crops were inspected with same-exposure bypass/tone/full controls.
No rendering coefficients changed. Next proposed gate: bounded K64 upper-tone
alternatives with an explicit brightness/color tradeoff, not global saturation.

## Purpose

[Implementation 28](implementation-28.md) delivers the approved whole-response
metrology and body/shoulder matrix: stronger central contrast at fixed gray,
seven regional responses, eleven family diagnostics and six-photo review.
Original target misses and ROI coverage limits are explicit; no stock/app default
is replaced. Next is actual family-specific palette refinement, not texture as
a substitute. Lossless archives and cleanup regression protect retained evidence.

The [K64 tone/palette refinement roadmap](kodachrome64-tone-palette-review-02.md)
extends contrast review to black/shadow emergence, lower-middle body, central
separation and the upper response, then family-specific color. It is researched
design for review, not new coefficients or a completed stock appearance.

[Implementation 27](implementation-27.md) compares original/mild/firm K64 upper
responses with exactly frozen palette and viewing. Six RAWs and native crops
were inspected; the color improvement is modest and comes with lower highlight
brightness. Original target misses remain visible. Mild is retained for the next
family comparison, not promoted over v1; all [family completion rows](kodachrome64-family-coverage-01.md)
remain partial. Native evidence is losslessly archived, not discarded.

Define a fresh boundary between technically processed RAW pixels and film
emulation. Reuse qualified implementation, not legacy rendering assumptions.
There is no Adobe-like developed photograph between the new RAW input and film.

Read in order:

1. [Available data and gaps](data-inventory.md): what exists, where, and what is
   missing. An existing field is not necessarily qualified for the new path.
2. [Scene input contract v1](scene-input-contract-v1.md): proposed meanings,
   responsibilities, validation and compatibility rules.
3. [Work plan and decisions](work-plan.md): completion status, open questions,
   research gates and reproducible inspection commands.
4. [Implementation 01](implementation-01.md): native API, tests, limitations and
   initial commands.
5. [Implementation 02](implementation-02.md): current runner integration,
   real Bayer/X-Trans results, nominal fallback and retention decision.
6. [Emulation roadmap 01](emulation-roadmap-01.md): source-reviewed material
   architecture and first implementation batch, pending user review.
7. [Stock evidence atlas 01](stock-evidence-atlas-01.md): anchor-stock comparisons,
   generation/process distinctions and evidence gaps for all 33 current profiles.
8. [Film behavior specification 01](film-behavior-spec-01.md): exposure-dependent
   color, compression, crossover, interaction and creative-model proposals.
9. [Film behavior evaluation 01](film-behavior-evaluation-01.md): synthetic atlas,
   invariants, photographic review and implementation approval gates.
10. [Material contract v1 draft](material-contract-v1-draft.md): profile-independent
    exposure/material/readout boundaries and proposed independent-control batch.
11. [Response-space v1 draft](film-response-space-v1-draft.md): fixed feature-space
    zones/pointers, evidence/missingness and observational descriptor semantics.
12. [Implementation 03](implementation-03.md): independent effective-record native
    controls, audited Portra/E100 fixtures, numerical results and startup commands.
13. [Mapping/readout review 01](mapping-readout-review-01.md): next combined batch,
    candidate domain/dependency checks and explicit authored diagnostic readout.
14. [Implementation 04A](implementation-04a.md): isolated research venv, actual
    upstream JIT validation and forward-mapping benchmark results.
15. [Implementation 04B](implementation-04b.md): typed boundary, authored diagnostic
    readout and real RAW findings; numerical controls accepted, photographic output held.
16. [Readout/support review 01](readout-support-review-01.md): established optical
    and RGB-inversion approaches, source gaps and proposed next bounded batch.
17. [Implementation 05](implementation-05.md): full-vector source audit, typed
    optical controls, missing-spectrum bounds and the negative/paper qualification limit.
18. [Implementation 06](implementation-06.md): separate processed optical exposure
    contract, E100 RAW comparisons and explicit TH-KG3/CMY printer controls.
19. [Implementation 07](implementation-07.md): assembled offline pipeline, explicit
    exposure ledger, qualified authored gamut policies and four real RAW scene checks.
20. [Implementation 08](implementation-08.md): exposure/color response atlas,
    separation of material/display effects and inherited plateau-curve diagnosis.
21. [Implementation 09](implementation-09.md): bounded E100 correction, stock-specific
    Portra 800 negative/paper path and actual daylight/night/full-RAW portrait renders.
22. [Film character roadmap 01](film-character-roadmap-01.md): practical authored
    film looks, verified color-feature gaps, established techniques and the next
    diagnosis/implementation batch and color-design checkpoints.
23. [Analysis handoff 01](analysis-handoff-01.md): source/report-verified feature
    inventory, compatibility findings and the prioritized analysis-to-renderer
    contract, followed by the implementation below.
24. [Implementation 10](implementation-10.md): native typed feature bundle,
    local row signals, bounded rich summaries and real-RAW report attachment.
25. [Character consumer review 01](character-consumer-review-01.md): native feature
    consumer, scene-referred branch choice, conventional color controls and batched
    photographic evaluation approved for implementation.
26. [Implementation 11](implementation-11.md): native exposure-dependent color
    consumer, unclipped conversions, opt-in RAW adapter and authored photographic
    controls; tone/readout and stock authoring remain open.
27. [Implementation 12](implementation-12.md): separate film/readout exposure
    brackets, established OCIO tone grading and fixed four-scene evaluation.
28. [Exposure placement review 01](exposure-placement-review-01.md): measured
    metering tradeoffs, explicit placement policy and the proposed Portra batch.
29. [Implementation 13](implementation-13.md): explicit placement ledger, optional
    area metering and a native authored Portra 800 color/tone candidate.
30. [Photographic expansion 01](photographic-expansion-01.md): coastal flower
    review and the confirmed pink-portrait sRAW input-support limitation.
31. [Color engine gap review 02](color-engine-gap-review-02.md): rejected muted
    appearance, actual missing controls and the proposed stage-trace/profiling batch.
32. [Implementation 14](implementation-14.md): shared scene-tone, selective
    lightness and shaped chroma controls, independent stage tracing, five-RAW
    findings and unchanged-profile compatibility; no stock tuning or app promotion.
33. [Implementation 15](implementation-15.md): explicit input/film/readout exposure
    ownership, source/view-bound replay guards and five-RAW early/late comparisons;
    shared stage policy accepted, next gate is stock authoring.
34. [Portra 800 color character guide](portra800-color-character-guide.md): detailed
    photographic interpretation by color family, saturation, depth, compression,
    contrast, exposure and readout, with evidence boundaries and review criteria.
35. [Portra 800 profile v2](portra800-profile-v2.md): authored own-space targets,
    native coefficients, 1,940-point atlas and five-RAW findings; offline candidate,
    not a shipping/default or measured calibration.
36. [Portra 800 parameter design v3](portra800-parameter-design-v3.md): audited
    v2 gaps, proposed effective-response windows, complete parameter pack and
    bounded tuning sequence; design only, not a renderer/default change.
37. [Portra 800 profile v3](portra800-profile-v3.md): implemented offline candidate,
    full proposal verification, hue/chroma ablations, effective target exception
    and five-RAW review. V2 and shipping defaults remain unchanged.
38. [Film curves/readout design 01](film-curves-readout-design-01.md): response to
    the rejected washed-out appearance; verified curve-domain audit, established
    alternatives, tone/color-depth contract and CURVE-01..03 implementation gates.
39. [Implementation 16](implementation-16.md): CURVE-01 derivatives, independent
    checks, replacement tone packs, five-RAW findings, toe revision and sampling
    evidence. No palette retune, new view, spatial filter or app promotion.

Items 7-9 form the exposure-dependent film behavior dossier. They document the
approved research scope, not an approved custom solver or completed new emulation.
Start with the evidence labels, then the behavior proposals and evaluation ladder.
Items 10-11 are F2 design drafts, not implemented types or frozen schemas. Each
material stands on its own declared conditions, never another stock's contrast
or palette. Anchors test the contract; they do not define the coordinate system.
Implementation 03 delivers the sample-level independent evaluator and a subset of
material descriptors. It does not implement the complete image/mapping/readout
contracts or qualify perceptual color features. App behavior remains unchanged.

## Stage Boundaries

```text
RAW observation
  -> technical preparation / explicitly recorded highlight estimates
  -> SceneInput v1 (signed relative colorimetric RGB, immutable)
  -> versioned scene-to-film mapping (effective exposure bands)
  -> film exposure transport and material development
  -> negative print/readout OR reversal readout
  -> explicit output/view encoding
```

Analysis is a sidecar to `SceneInput`, not an image-development step. It may
inform an explicitly enabled exposure recommendation or diagnostics. It does not
silently rewrite pixels, stock characteristics or what a given exposure means.
Spatial transport may require its own separately declared band representation;
this diagram does not prescribe an unreviewed spectral/transport ordering.

The contract has three independent parts: required technical input, optional
analysis, and future film mapping. Decoder-relative scale is not calibrated
film exposure. Technical WB is already applied; user WB is a separate optional
adjustment, and film illumination is an explicitly declared assumption.

The Adobe-compatible app route remains separately identified as legacy.
The ACES no-film reference view is a diagnostic branch, not film input or film
chemistry. A film readout must not automatically receive another complete
scene-to-display rendering transform.

## Scope Of This Delivery

The initial native adapter, validator and isolated policy selector are implemented.
No saved-edit migration, new native dependency or installer change.
The user has accepted observed-plateau highlight treatment as the intended new
RAW-path default despite its known valid-near-white counterexample. That is a
policy decision, not evidence of recovered highlight truth or completed app wiring.
The native selector implements eligible plateau treatment with a recorded nominal-
ceiling fallback when conditions are unmet. The runner now exposes this through
`--clip-policy auto`; its original default remains `nominal`. New `--reports-only`
checks the complete handoff without viewing or image files. Automatic and explicit
policies do not change the app's decode path. Actual Sony, Fuji and lighthouse
handoffs passed; sRAW remains unsupported on this technical route.

Historical experiments remain in [research](../research/film-rendering-worklog.md).
This folder is the forward design entry point; do not copy old experiment logs
here or present them as new implementation.
