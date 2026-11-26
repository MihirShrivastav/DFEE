# Film Behavior Evaluation Protocol 01

2026-11-26. F1B design-only protocol. **No experiments below have run as part of
this dossier.** Proposed tolerances are engineering gates, not measurement errors
of real film. Read the [behavior specification](film-behavior-spec-01.md) and
[stock evidence atlas](stock-evidence-atlas-01.md) first.

Implementation update: [08](implementation-08.md) evaluates the authored record
grid through the separate processed E100 optical basis, with pre/post-display
metrics and explicit missingness. It does not implement coupled/creative candidates
or relabel the earlier independent Status records as dye amounts.

## Goal And Candidate Ladder

Determine whether added model complexity improves exposure-dependent color
behavior and actual photographs without concealing unsupported inputs.

| Candidate | Purpose | Promotion prerequisite |
| --- | --- | --- |
| A: Independent effective-record curves | Minimal negative/reversal material control | Typed state, audited reference curves, explicit mapping/readout |
| B: Local cross-record response | Test off-neutral interactions beyond A | A preserved on neutral reference; bounded behavior and identifiable parameters |
| C: Authored smooth residual | Explore useful behavior A/B cannot express | Explicit creative identity and a demonstrated gap; no stock-calibration claim |
| S: Spatial extension | Later transport/adjacency investigation | Local response accepted and separate spatial contract/evidence |

Approval to document this ladder is not approval to implement B/C or a custom
solver. A later implementation proposal must select the candidate's equations,
parameter bounds, interpolation and dependency reuse before coding. Stop an
unsupported candidate with a written reason rather than increasing effect strength.

## Reproducible Controls And Atlas

### Experiment Ledger

Record source/worker revisions, stock and generation, process, evidence class per
parameter, curve/domain version, working-space transform, mapping/illumination and
normalization assumptions. Keep scene EV, film EV, process settings, readout EV,
balance, viewing and encoding separate. Identify a diagnostic readout as authored.

Bind output and analysis to source pixel revision and orientation. Report invalid
domain/estimated-source counts separately from finite output. No fitting to
Lightroom brightness, scene medians, or this project's purple-lamp example.

### Effective-Record Atlas: No Camera Mapping Required

Use an explicitly authored unit reference `H_ref=(1,1,1)` for synthetic controls,
not a claim of equal physical film sensitivity or absolute lux-seconds. An audited
material calibration may later replace that reference under a new identity.

For 24 angles theta at 15-degree spacing, define positive record ratios:

```text
r(theta,c) = [1+c*cos(theta),
              1+c*cos(theta-2*pi/3),
              1+c*cos(theta+2*pi/3)]
H(t,theta,c) = 2^t * H_ref * r(theta,c)
t = -10 .. +10 EV, step 0.5
c = 0, 0.25, 0.5, 0.75, 0.95
```

These angles are effective-record directions, NOT perceptual hue angles or known
spectra. Their constant ratio sum separates record balance from overall scale.
Deduplicate c=0 to one neutral sample per exposure: 3,977 unique controls per
candidate/stock/process/reference. Add exact zero, single-record axes and two-record
mixtures as separately labeled boundary controls; they may be outside a particular
profile's supported range. Log zero uses the declared material limit, never an
undocumented floor.

For each control retain input exposure, material output and pre-/post-display
color. Mark unsupported curve tails; never invent extrapolated measurements to
complete the atlas. Select one fixed midscale readout balance per stock/process;
do not rebalance each EV row, hue or candidate to look neutral.

### Scene-To-Record And Perceptual Controls

Reuse the existing known-spectrum color benchmark, fixed splits and held-out
illuminants for mapping evaluation. Known spectra are benchmark facts, not inferred
RAW spectra. Keep its record-error gates; do not refit its acceptance set.

Add valid scene-space neutral/colored ramps and legitimate saturated colors to
exercise the whole chain. Report negative RGB with valid tristimulus coordinates,
nonpositive Y, above-one values and estimated highlights in separate strata. A
material-only atlas pass does not qualify the scene mapper's unsupported domain.

Measure perceptual hue/chroma only after a declared colorimetric readout. Use the
existing qualified color-space implementation where available; review a maintained
library before adding conversions. Bind its white, adaptation and version. Exclude
undefined near-neutral/near-black hue from angle statistics, retaining its count.
Display-clipped differences cannot stand in for material-density differences.

## Numerical And Behavioral Gates

| Test | Required observation / failure classification |
| --- | --- |
| Exposure law before development | Qualified mapping/transport scales by 2^delta on valid interior samples. Use relative error <=1e-5 and absolute <=1e-7 for normalized synthetic reference controls; report boundary policies separately. No linearity demand after development. |
| Zero and limits | Exact zero exposure stays zero before development; material follows declared D-min/D-max limit, not necessarily numeric zero density or displayed black. No log NaN or fabricated tiny light. |
| Curve direction | Negative/reversal controls follow their declared effective-record directions in supported intervals; no assumption that every coupled off-neutral derivative must have the same sign. |
| Reference preservation | A matches audited curves within recorded transcription/numerical uncertainty. B/C match A on the reference locus to <=1e-6 density units, plus separately reported source uncertainty. |
| Disabled extensions | Zero coupling/residual/return gives the exact experimental baseline within the same arithmetic path. Approximate LUT implementations separately report approximation error; do not loosen the reference test to hide changes. |
| Finite/bounded output | Every valid supported input finite and within declared material-domain bounds. Out-of-domain values counted/flagged; never silently remapped to complete a photograph. |
| Continuity | Sweep neutral-to-colored paths and hue wrap. Refine flagged intervals to 1/32 EV and 1/256 ratio increments. Test left/right boundary limits within 1e-6 density units; report gradients/curvature and remaining interpolation risk, not a proof from sparse samples. |
| Hue seam | theta=0 and 2*pi yield matching reference outputs within 1e-6 density units; inspect derivatives around the seam and the near-neutral region. |
| Color separation | Track material finite differences and readout color distances for adjacent atlas controls. Report contraction/expansion, collapse counts and reversals by exposure/color, with absolute distances. No universal compression target. |
| Neutral interpretation | Preserve reference material locus without forcing equal status records. Test fixed readout balance separately; do not force every neutral-ramp point to white. |
| Content independence | Reuse identical patch pixels in different unrelated surrounds. With spatial/automatic readout effects disabled, local material output must be identical. |
| Profile/anchor independence | Evaluate with anchors removed and unrelated profiles renamed/reordered. Numeric material output and descriptor axes must remain unchanged. Descriptors disabled must not change material output. |
| Process separation | Exposure-only, process-only and readout-only changes retain distinct provenance and stage effects. Unsupported process combinations fail visibly. |
| Source independence | Swapping object labels/metadata without changing qualified pixel inputs changes no local response. No semantic color protection or glow trigger. |
| Source immutability | Viewing, atlas diagnostics and optional analysis do not mutate SceneInput or its revision. |

Material bounds must come from the chosen control's declared evidence/domain;
do not assign a D-max from a cropped graph. Proposed tolerances above apply to
normalized synthetic/unit tests, not arbitrary absolute exposure or recovered
spectra. Fixed tolerances must be approved before candidate results are inspected.

### Stock / Process Scenarios

- Portra/E100: independent curves, neutral reference, off-neutral trajectories,
  positive/negative density direction, explicit readout. No swapping Status A/M.
- CineStill/5219: tungsten and daylight hypotheses; separate generation, processing,
  exposure placement and readout. Missing process-specific curves remain missing,
  not a generic gamma-adjusted claim of C-41/ECN-2 equivalence.
- All families: no forced global hue or saturation trajectory. B&W controls omit
  color-record coupling while retaining spectral weighting/process requirements.
- Timing/aging: only use manufacturer-supported reference conditions; test that
  unsupported options are reported rather than filled with plausible casts.

## Photographic Review

Use existing read-only night, reflective-car and daylight-lighthouse RAWs and
supported genuine CFA portrait controls if available. The known Canon sRAW remains
unsupported; do not substitute an Adobe-developed image and call it scene input.
If no qualified skin control exists, mark the skin gate incomplete.

Use fixed film-exposure brackets -2, 0, +2 EV, constant readout/view settings and
equal display scale. Render only after mapping/domain qualification; separately
label incomplete-domain diagnostic views. Save native-proxy-scale selected crops,
not differently enlarged images that exaggerate one candidate's texture or glow.

| Subject | Inspect and trace by stage |
| --- | --- |
| Skin | Hue continuity through lit/shaded skin; distinction from lips/background; no semantic skin mask hiding errors |
| Foliage | Neighboring greens/yellows remain distinguishable; no uniform green-to-yellow shift presented as chemistry |
| Sky | Smooth gradients and saturated blues/cyans; no hue seams, black-transition pollution or unrelated-content dependence |
| Lamps | Observed versus estimated core/support; legitimate colored light; purple failures located before/after mapping/material/readout |
| Chrome | Near-neutral specular trajectories, colored reflections and clipping provenance; no automatic white replacement |
| Deep shadows | Signed-input domain, false casts, crushed separation, readout amplification; no log floors hiding unsupported samples |

For every artifact record: confirmed observation, suspected responsible stage,
counterexample/control, evidence still missing and accept/revise/hold result.
Never classify a visual failure as acceptable because unit tests passed. Reference
photographs are qualitative checks unless illumination/exposure/readout are matched.
No user images, visual references or goldens are overwritten or automatically
rebaselined. No results from earlier renderers count as new-model evidence.

## Efficiency, Commands And Retention

This milestone creates Markdown only. No new renderer command, endpoint, schema
or application startup procedure exists. These are current inspection commands,
not instructions for an unimplemented atlas runner:

```powershell
git branch --show-current
git status --short
python tools/research_storage.py status
Get-ChildItem profiles/stocks/*.yaml -Name
```

Future research must use the active native/desktop builds, shared research
dependencies and read-only RAW fixtures. Run producers sequentially through
`tools/research_storage.py run --output test-outputs/NEW_SESSION --limit-mib 64 -- COMMAND`.
`NEW_SESSION` and `COMMAND` are placeholders for the later approved producer, not a
runnable implementation supplied here. Check storage status before and after.
The session limit is 64 MiB, aggregate 1 GiB, destination reserve 5 GiB. No spill to C:.

Process compact grids/chunks; keep stage metrics and a few reviewed comparisons.
Avoid full spectral image tensors, cloned builds/environments and duplicated RAWs.
Record timing/peak memory without a load-sensitive runtime rejection threshold.
Validate preview approximations against the reference separately. Remove only
regenerable owned intermediates after review, with resolved paths checked and
retention/pruning recorded. No new performance or storage measurements are claimed.

## Review Gates And Deliverables

1. **Dossier gate (this delivery):** evidence/assumptions recorded; all stock IDs
   covered; behavior proposals and costs/test failures documented; no rendering
   or custom-model adoption. Accept documentation independently of model validity.
2. **A gate:** review material/exposure/readout types, reference curve direction,
   normalization and mapping-domain plan; implement approved controls and atlas
   instrumentation. Mapping evaluation may run in parallel with material controls.
3. **B gate:** only after A, select one established interaction approximation or
   review a clearly specified novel alternative. Qualify neutral preservation,
   parameter bounds, held-out behavior and incremental cost. If data cannot
   identify it, label authored or hold; do not claim stock calibration.
4. **C gate:** only if a documented A/B gap remains and creative-model review is
   approved. Require zero-strength equivalence, smoothness, boundedness and a
   distinct creative identity; reject complexity without visible benefit.
5. **Photographic gate:** accept/revise/hold on both numbers and images; report
   unsupported inputs and incomplete skin/lighting cases. Only then schedule
   spatial work, stock expansion and separate app promotion/compatibility review.

Each experiment delivers compact metrics, fixed comparisons, commands, evidence
classification, unresolved issues and a plain-English what/why/effect/next summary.
Do not run repeated open-ended tuning loops: record a failed hypothesis, concrete
reason and the next independent question. The approved dossier does not change
saved edits, shipping profiles, grain, halation, installer behavior or app dispatch.
