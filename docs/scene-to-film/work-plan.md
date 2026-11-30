# Work Plan And Decisions

Updated: 2026-11-27. Goal: progress from the qualified scene-input boundary to a
source-reviewed material design and controlled implementation proposal. Native
boundary, scoped offline runner qualification and F1B behavior dossier delivered;
shipping behavior is unchanged. Independent controls and the approved mapping/
diagnostic-readout experiment are delivered. Numerical controls are accepted;
photographic promotion is held. Scoped optics/source audit is now implemented;
the separate optical exposure handoff and printer controls are implemented.
Exposure ownership and tested input/output domain handling are now assembled;
calibrated exposure placement, material response and spectral provenance remain open.

## Current Direction: Practical Film Character

2026-11-30 **Direction updated: improve existing FilmLab stocks.** The proposed
[analysis contract](../film-look-development/analysis-emulation-contract-v1.md)
and [Astia research](../film-look-development/astia-100f-behavior.md) replace
the earlier Gold-first next step. The existing renderer remains the foundation;
the separate scene-to-film pipeline supplies research, not an automatic app
migration. Astia is the first planned stock after contract review. No shipping
look changes in this phase. Existing edits will adopt future approved behavior,
with release compatibility documented. Grain and halation remain separate open
work. Earlier entries below are historical, not the current priority.

2026-11-30 **Plain-English plan and current Gold cleanup**:
The new [film look development folder](../film-look-development/README.md) owns
the user-facing plan and stop rules; the [Gold sequence](../film-look-development/gold200-plan.md)
records completed work and the next gate. V10 combined now has a complete explicit
profile, independent of old revision builders. Its profile hash and representative
stage outputs are exact; three focused tests pass and both research tools build.
Historical controls and default v7 remain unchanged. No renders or look changes.
Next: establish a cohesive finished tone/depth response, not another cast patch.

2026-11-30 **Gold look ownership reopened**: [FilmLab/new-path audit and proposed roadmap](gold200-look-ownership-review-01.md).
The user prefers stronger stock transformation over preservation of the no-film
appearance. Shipping FilmLab already owns a more complete tone/color/depth stack;
the new path has real tone/color controls, but inherited lift, hue-only density,
cast protection and final-view interaction need coordinated review. Reuse existing
operators first; chroma-dependent density is a conditional extension, not an
approved solver. Local analysis is consumed; global summaries remain diagnostics,
not hidden retuning. Next: review the roadmap, then a small matched tone/depth
comparison before broad tests. No code, defaults or renders changed in this audit.

2026-11-30 **Protected Gold cast: candidate held for review**:
[diagnosis, additive contract and v8-v10 findings](gold200-implementation-02.md).
Confirmed that the cast cancels blue chroma/reinforces reds, while tone and color
boost compound bright paint. User approved opt-in chroma protection and focused
profile refinement. Matched previews improve car/skin/blue separation; latest
paired review overall 7.6/10, not the 8/10 target. Standard command remains v7;
no default or desktop promotion. Seven focused tests pass; clean finish-off
previews delivered. Next: user visual review, then a small finish/night check if
preferred. Do not keep raising global color/contrast to overcome inherited haze.

2026-11-30 **Gold critique-driven v7**: [iteration record](gold200-implementation-02.md).
Five candidate revisions followed fresh subagent image critiques, not numerical
passes as appearance approval. Final scoped review: overall 8.2/10, camper 8.5,
portrait 7.8, flower 8.3; no mandatory visual corrections, optional portrait amber
separation remains. Offline command selects v7; shipping profiles, saved edits,
other stocks and finish are unchanged. Scores are subjective, not calibration;
night/extreme-light and broader skin coverage remain subsequent gates.

2026-11-29 **Gold v2 warmth/palette revision**: [targets and staged findings](gold200-implementation-02.md).
User rejected v1's barely visible warmth and blue-heavy palette. V1 remains
frozen; new cast-only/palette-only/combined controls retain its exact tone and
finishing. Six fixed-placement RAWs plus three exposure sweeps and two native-
crop finish checks are reviewed. Offline `gold200` advances to the combined v2
candidate for user review; no desktop or prior-stock changes. See the linked
record for full profile hash, final tests, clean exports and remaining limits.
This supersedes v1 appearance-acceptance language below, not its historical tests.

2026-11-29 **Complete Gold offline build**: [implementation, decisions and commands](gold200-implementation-02.md).
Independent Gold tone/roll-off, hue/chroma compression and density, restrained
exposure-dependent cast; six RAWs and controlled -2..+3 EV/readout sweeps; separate
fine grain/minimal bloom/very weak halation reviewed on native crops. `gold200`
joins the render command with separately recorded placement, film EV and readout
EV. Portra/K64 coefficients and app/saved edits remain unchanged. Exact calibration,
broader skin/lighting coverage, desktop migration and full-resolution export are
not claimed. Final checks: 506 research tests (zero failures/errors/skips), all
15 native suites, exact unchanged Portra/K64 PNGs. Seven unique RAWs including a
Sony portrait holdout were reviewed. Clean Gold flower/portrait/holdout exports
are in `user-exports/gold200-*`. Accept authored offline v1 for user review;
broader skin/mixed-light coverage and shared highlight reliability remain open.
Retained research is about 23.41 MiB, D: free 19.18 GiB. This supersedes the
G2-next-task statements below.

2026-11-29 **Gold G1 cast foundation delivered**: [findings and commands](gold200-cast-foundation-01.md).
One isolated native diagnostic reuses the actual evaluator; 8,381 synthetic
coordinates/control, dense neutral response, tone/EV/readout isolation and two
reviewed RAW brackets. Exact off/disabled/black behavior, signed/HDR safety and
source locality pass. Final regression run: 496 research tests, no failures,
errors or skips; fifteen native suites pass. Reuse three-zone casts for first
Gold authoring; no demonstrated
target requires an extension. These are small authored diagnostic controls, not
Gold coefficients or completed Gold renders. No stock/default/app changes.
Next G2: independent Gold curve/roll-off, palette, compression/depth and neutral
trajectory, reviewed as one appearance; do not let cast hide flat tone.

2026-11-29 **Gold 200 documentation started** following acceptance of the stronger
K64 appearance. [Character/exposure guide](gold200-color-character-guide.md)
audits the existing three-zone cast and legacy Gold assumptions, defines the
whole tone/palette/texture target, and separates local exposure, creative film
EV, readout compensation and illumination. Four R1 exposure scans were opened;
ordinary exposure differences are not exaggerated into a mandatory cast shift.
G0 documentation is delivered; no Gold rendering or engine changes. Next gate G1:
qualify neutral/off-neutral exposure response and establish whether the current
blend actually needs an extension before authoring a full Gold profile. Broader
skin/mixed-light evidence and repeatable cast direction remain open. Preserve
K64, Portra, shipping Gold and prior edits; no histogram-driven stock retuning.

2026-11-29 **K64 look reopened and strengthened** after user review identified
remaining washout. [Reassessment](kodachrome64-punch-review.md) includes four
photographer-identified K64 scan references, two four-arm tone/density iterations,
and fixed-profile lighthouse/boat holdouts. The first revision was too modest;
the second gives deeper blue/green response and stronger tonal separation.
Offline `k64` now selects `kodachrome64-punch-combined02`; the prior profile stays
unchanged. Fine-grain/bloom/halation settings, Portra and the desktop app stay
unchanged. This supersedes the claim below that K64 appearance was finished.
Photographic acceptance is not inferred from mid-gray slope or safety tests.
489 research tests and fourteen native suites pass; after the full-profile hash
correction, fifteen focused checks and a finished 640-pixel flower export pass.
Reviewed export: `user-exports/k64-deeper-flower/render.png`. Final research usage
1011.17 MiB, with no new environment or retained float proxies.
Next gate: user review of the stronger look, broader skin/lighting coverage and
the existing full-resolution/app parity work; not more blind saturation boosts.

2026-11-29 **K64 authored offline look frozen**: unchanged v2 tone/palette plus
fine grain, minimal bloom and very weak halation, enabled in the existing RAW
command. Extra acutance stays off after comparison. Six overview/native-crop
comparisons and two CLI exports reviewed, including user `001.ARW`; no per-photo
retuning. See [frozen finish and evidence](render-raw.md#frozen-k64-finish).
Existing native grain now supports binary transport, exact against its file API,
avoiding large float artifacts. Actual native header supplies oriented geometry;
exposure is applied once and analysis refreshed. 485 research tests and fourteen
native suites pass; eleven focused tests cover the final adapter. Next: another
stock. Full-resolution/app migration and universal sampling parity remain shared
engine work, not a claim of completed measured K64 calibration.
Final aggregate: 1009.86 / 1024 MiB, D: free 18.15 GiB. Two historical material
reports are retained losslessly as gzip; no photos or image references removed.

2026-11-29 export-folder follow-up: finished single-RAW renders now publish to
fresh `user-exports` directories with `render.png` and `settings.json`; technical
processing remains guarded in `test-outputs`. Verified image copies replace
duplicate processing PNGs, with explicit `export.json` records. Existing user
exports are never overwritten or included in research cleanup. The two earlier
smoke renders were published there without re-rendering. Eight focused tests pass.

2026-11-29 [single-RAW command](render-raw.md): `render-raw.ps1` and
`tools/render_raw.py` accept a filename, `portra800`/`k64`, input EV and size.
Clean 8-bit PNG output, automatic guarded child process, unique directories,
versioned profile hashes independent of old research sessions, and intermediate
cleanup. No engine, stock coefficients, app or spatial defaults changed.
Current native limit is explicit: 1024-pixel long edge, not full-resolution export.
Both PowerShell smoke runs passed; K64 is pixel-exact with its earlier comparison.
Seven focused tests and all 481 research tests pass, zero skips. The initial
empty-ROI protocol failure is diagnosed and covered by a regression; the tiny
temporary native ROI is discarded. Final aggregate 1009.83 / 1024 MiB, free
18.16 GiB. Existing source-scale/spatial/app completion gates remain unchanged.

2026-11-29 [Portra/K64 pairs](stock-comparison-01.md): four shared-decode,
matched-exposure comparisons delivered, with all eight overview/native-crop PNGs
reviewed. No profile or renderer changes. Four focused tests pass. Initial
compact/full metadata mismatch is diagnosed and retained as failed evidence.
Final batch is complete; all 24 float proxies pruned. The existing source-scale
spatial/preview-parity next gate remains unchanged.

2026-11-29 [acutance implementation 32](implementation-32.md): approved experiment
implemented, K64 v2 tone/palette fixed. One minimal isolated contrib worker avoids
cv2 conflicts. The initial weak-edge failure is retained; a synthetic-only control
sweep leads to a 0.007 threshold with all 96 checks passing. Four RAWs and all twelve
overview/native-crop comparisons reviewed. Retain guided filtering as an offline
candidate, not app/default promotion. Authored source-origin tiles match exactly;
view/reduction/filter-order differences are quantified, not concealed as parity.
Next: photographic source-scale/preview consistency, native cloth and bokeh.
Existing tone/skin/family/camera/app gaps stay explicit. Compact retention and
reproduction commands are in 32; source photos and references are untouched.
470 research tests and fourteen native suites pass. All 24 proxies pruned;
photo session retains 13.14 MiB. Final aggregate 1003.95 / 1024 MiB, D: free
18.19 GiB. No C: spill or shipping changes.

2026-11-29 bounded response study: [31](implementation-31.md). Retained 243 v2
samples replay exactly; 49 numerical isolation/safety checks pass on four controls.
Four RAWs have v2/balanced matched -1/0/+1 EV comparisons and all nominal v2
overview hashes match prior renders. The benefit is modest; upper/balanced miss
original windows at -1,+2,+3,+5 (v2 misses -1,+2,+3). Hold promotion, retain the
comparison and original target ledger. Do not continue tiny curve tweaks or
silently change targets. Next: researched acutance/detail-response proposal with
native crops; family/skin, illumination and camera/app gaps stay explicit.
458 research tests and fourteen native suites pass. All 56 float proxies pruned;
photo evidence retained losslessly/compactly at 4.39 MiB. Final aggregate
1010.63 / 1024 MiB, D: free 18.36 GiB. No source/reference cleanup or C: spill.

2026-11-29 new holdouts: [30](implementation-30.md). Five of six newly supplied
RAWs render under one unchanged v2 profile and shared +2 EV placement, compared
with no-film and old-palette controls. All fifteen overview/crop comparisons
reviewed; crops are reduced automatic locations, not native-scale qualification.
One Sony RX10 V is explicitly pending a matching installed technical profile;
do not substitute RX10 IV characterization. 450 research tests pass. Strong
yellow/red paint works here, without closing the bright/near-neutral-yellow
question. Retain v2, review warm skin and missing families; no app promotion.
Verified historical report compression reclaims 10.13 MiB. New photo evidence
retains 3.32 MiB; all 60 proxies pruned. Final aggregate 1010.53 / 1024 MiB.

2026-11-29 coordinated K64 palette delivered: [29](implementation-29.md).
One frozen v2 profile on body/mild tone covers six RAWs and -1/0/+1 EV brackets;
same-tone old-palette baselines match prior hashes exactly. 505 numerical checks,
444 research tests and fourteen native suites pass. Retain v2 for review, not
app/default promotion. Moderate colors gain body, weak warm colors stay restrained;
one yellow gains material chroma but not displayed chroma. Next bounded gate:
warm-skin strength, final-view yellow/gold/highlights, missing family evidence.
Tone target misses and separate acutance remain open. Storage scanner's vanished
directory race is fixed narrowly; the interrupted run is not a passing result.
Final aggregate 1017.30 MiB / 1024 MiB, free 18.36 GiB; another 11 MiB batch
requires reviewed headroom. Photo proxies pruned, compact evidence retained.

2026-11-28 whole-response contrast implemented: [28](implementation-28.md).
Four native controls preserve the palette and gray placement; 8,241 primary
coordinates/control independently replay, seven regional slopes and eleven
family-coordinate trajectories are recorded. Gray slope rises 1.3432 -> 1.5267
for body, with explicit -1 EV original-target miss; body-mild additionally misses
the old +2/+3 windows. Six RAWs reviewed at 384-pixel overview/native 128 crops;
crop inspection misses and extra landscape/horizon probes are labeled, not
material qualification. Retain body/body-mild for next palette pass, no defaults.
Next: actual family hue/chroma/depth/compression refinement, then finalist brackets.
433 research tests and fourteen native suites pass. Lossless report archival
reclaims 16.94 MiB; cleanup now preserves JSON archives with regression coverage.
Final retained aggregate 1012.58 MiB / 1024 MiB, 18.38 GiB free; no float proxies
remain from the main or extra crop run. Another 16 MiB batch needs headroom review.

2026-11-28 user priority: K64 tonal structure is first-class, not a shoulder-only
or saturation pass. [Tone/palette review 02](kodachrome64-tone-palette-review-02.md)
audits missing regional contrast constraints, rechecks Kodak/ACES evidence and
proposes whole-response metrology followed by a four-arm body/upper-response
comparison and family refinement. No coefficients or targets changed. Separate
acutance remains open. Review the roadmap and reclaim owned research headroom
before a useful-scale photographic batch; do not treat tiny overviews as qualification.

2026-11-28 K64 shoulder comparison delivered: [27](implementation-27.md).
Original/mild/firm share exactly the same palette and view; 8,213 swatches per
control replay through native traces. All six nominal RAWs have unchanged camera
baselines and inspected compact overviews/native crops. Improvements are modest,
not a completed palette; mild misses two original neutral windows, firm three.
Retain mild as a comparison control, hold v1 replacement and final stock acceptance.
Next: per-family hue/chroma/depth/compression evaluation with original/mild controls.
48 PFMs pruned after checks; native JSON evidence retained losslessly in gzip.
Session peak 1.71 MiB under the 2 MiB budget; retained photo/numeric evidence 0.87 MiB.
All 424 research tests and fourteen native suites pass, no skips. Interrupted
initial regression attempt is not a result; the separate final report is complete.
Final aggregate 1022.71 MiB / 1024 MiB; further producer reservations need review.

2026-11-28 K64 completeness requirement: the [family coverage ledger](kodachrome64-family-coverage-01.md)
maps every color-family section of the guide to actual controls and missing
qualification. All eleven rows remain partial, not accepted stock fidelity.
Next: review the proposed upper-tone alternatives with palette fixed, then
family-specific hue/richness/compression/depth evaluation and photographic gaps.
Do not declare color finished because authored numerical windows pass or use
texture to disguise incomplete palette behavior. Documentation audit only;
no coefficients, defaults, numerical targets or rendering artifacts changed.

2026-11-28 K64 bright-color diagnosis: [26](implementation-26.md). All 216 retained
traces replay exactly through native controls; opt-in native crop traces check
actual pixels. Petal/skin probes isolate an extra 1.1-1.3 EV upper-tone lift before
pinned viewing, with material color retained and color controls partly restoring
display color. Brightest petal center is already nearly neutral in the direct
view: no invented highlight recoloring. Initial portrait ROI was near hairline;
the corrected skin ROI and historical miss are both labeled/retained. No rendering
coefficient, view or default changed. Next proposal: compare two bounded K64
shoulders with frozen palette/view, preserving gray/lower knots; review any change
to authored upper-neutral targets rather than silently rebaseline. All 416 research
tests and fourteen native suites pass; no skips. Retained evidence 2.05 MiB, no
photo PFMs; aggregate 1021.84 MiB, 18.37 GiB free. Storage headroom must be checked
before another batch; no new environment, build clone, C: spill or cap increase.

2026-11-28 K64 local color delivered: [25](implementation-25.md),
[parameter manifest](kodachrome64-parameters-v1.json). Fresh independent palette
on frozen K64 tone; moderate-color expansion, extreme-growth compression,
selective depth and restrained hue organization, zero added cast. All 506 authored
checks pass on 8,213 swatches/four ablations; final-binary atlas independently
replayed. Six RAWs reviewed with -1/0/+1 film brackets; five anchor camera baselines
unchanged, boat held out from K64 authoring. Native unrelated-content/immutability
checks pass. All 409 research tests and fourteen native suites pass, no skips.
Retain authored local candidate for appearance review, hold final stock/app
acceptance. High-exposure pale petals/skin remain a composite question, not a
diagnosed single-stage fault. Texture/acutance/film balance/parity remain open.
No shipping YAML/default changes, source copies, new environments or retained
photo PFMs. Largest session peak 3,760,505 bytes; photo evidence 3.36 MiB.
Final aggregate 1019.80 MiB / 1024 MiB, 18.37 GiB free. Final diagnostic-protocol
tightening rejects extra/boolean RGB channels; final atlas results are identical,
409 tests pass again in 99.65 seconds, and the focused native target passes.
The atlas-checked and regressions-final directories are the final binary-bound
records; earlier small preflights remain explicitly historical.

2026-11-28 K64 documentation gap closed: [detailed character guide](kodachrome64-color-character-guide.md)
and [first color design](kodachrome64-color-design-v1.md). Existing audit/tone
documents were not equivalent to Portra's per-color guide. The new guide separates
manufacturer facts, the actually inspected user JPEG, authored interpretation and
unknown measurements. Warm/cool families, skin/neutrals, depth/compression, reversal
tone, exposure, texture and lighting are explicit; no universal cast or Portra
copy. Proposed own-space targets include separate C/L, C and L/depth checks,
continuity, neutral drift and extreme-chroma growth. No color coefficients changed,
new renders or artifacts; tests from 24 remain the last engine validation, not a
claim of a tested color pack. Next: fresh K64-C builder/atlas, then multi-photo
review under frozen tone/view before texture or app promotion.

2026-11-28 Kodachrome tone delivery: [24](implementation-24.md). Fresh identity
profile plus its own authored scene-EV curve; no Portra/legacy coefficients.
Reviewed and pinned E-88 PDF, no numerical density digitization. Eleven neutral
windows pass, composite slope 1.3432, 257 native samples/thirteen joins/eighteen
signed/HDR/colored controls independently replayed. Flower, portrait and night
comparisons reviewed at fixed input placements; technical camera data unchanged.
Accept scoped tone foundation, hold finished stock and app migration. All 398
research tests and fourteen native suites pass. No retained photo PFMs; aggregate
1015.90 MiB, 18.38 GiB free. Next K64-C palette/chroma/depth/compression targets,
colored exposure sweeps, then combined photographic review. Bright yellow/skin
roll-off, acutance, film balance and parity remain explicit open gates.

2026-11-27 combined stage review: [23](implementation-23.md). Four-arm off/grain/
spatial/combined comparisons reviewed on night lamp boundaries, portrait and flower.
Same material-field identity, seed and source geometry; frozen scene profile/view
and unchanged effect controls. Native zero-strength equality, repeatability,
immutable buffers, controls/geometry and staged pruning checked. Accept scoped
offline composition; strong-stock behavior and parity remain held. All 388 research
tests pass with zero failures/errors/skips; all 13 native suites pass. No guard
failures or retained new PFMs this milestone; 1014.57 MiB aggregate, 18.39 GiB free.
Next [Kodachrome 64 roadmap](kodachrome64-review-01.md), now researched/audited for
review. Its own tonal targets come before native palette authoring; shipping
profile, parked spectral work and existing accepted Portra controls stay unchanged.

2026-11-27 halation/bloom delivery: [22](implementation-22.md),
[findings](spatial-findings-22.md). Native scene-linear redistribution and authored
Y-driven return precede frozen character, with EV once, new pixel identity and
fresh analysis. Off retains the original path. Night, portrait, red-car and flower
reviewed; wider native lamp boundary inspected. Accept conservative offline
candidate for combined-look review; hold strong/stock-specific defaults and app
migration. All 384 research tests and all 13 native suites pass; final qualification
matches the prior accepted full profile. Two guard-stopped attempts are documented;
completed cases retained, unfinished proxies pruned, technical overview explicitly
bounded. 1010.87 MiB aggregate, no retained new spatial PFMs. Next combined grain/
spatial review (subsequently completed in 23), then Kodachrome 64.
Selectivity/acutance/parity remain open.

2026-11-27 halation/bloom audit: [review 01](halation-bloom-review-01.md).
Existing camera-band transport is not interchangeable with signed scene color.
Recommend established convolution, separate optical redistribution and explicitly
authored luminance-driven return; document spectral limitations rather than invent
film chemistry. This proposal was subsequently approved and implemented in 22.
No renders/default changes. Storage checked: 1002.15 MiB aggregate, 18.42 GiB free.

2026-11-27 grain integration: [21](implementation-21.md). Reuse the existing native
field/application only in a declared bounded readout domain; signed/HDR scene
input remains immutable. Flower/skin/night comparisons reviewed, off exact, native
crop identity and control range tested. OCIO transfer overshoot and unsigned JSON
source-ID validation were diagnosed and fixed in the new adapter. Accept offline
candidate; no app/default promotion. Next halation/bloom, combined review, then
**Kodachrome 64**, per explicit user request. Acutance/app/export gaps remain open.
Current run: 12 native suites and 375 research Python tests pass, no research skips,
failures or errors; 1002.15 MiB aggregate, no retained new photo PFM intermediates.

2026-11-27 frozen-look holdouts: [20](implementation-20.md). Four new successfully
rendered subjects plus the portrait anchor reviewed at -1/0/+1 film EV, unchanged
accepted curve/palette/depth/view. Nine distinct successful RAWs across this and
the preceding set. OM-5 Mark II explicitly unsupported: no installed technical
DCP, no substitute camera matrix. Accept/freeze this local look for next assembly;
stop this tuning loop. Spatial character, capture/illumination and app/export
gates remain open. Completed cases are safely reusable without another decode;
unsupported cases and failed initial master remain honestly labeled.
Current regression run: 369 research tests, zero failures/errors/skips; all 11
native suites pass. Artifact occupancy 995.27 MiB, zero retained new photo PFMs.

2026-11-27 native finished-tone trial: [19](implementation-19.md). Exact authored
knots, unchanged standard palette/depth/camera/view, native/reference qualification
and three-arm/five-RAW photographic review completed. All retained baseline PNGs
match exactly; all fifteen comparison images inspected. Accept the candidate as
the next offline tonal foundation, not a shipping default or final Portra match.
Keep it fixed for bounded color/depth and exposure-sweep review. Zero new photo
PFMs retained; compact evidence is 14.01 MiB. Spatial and app gates remain open.
Current milestone: all 11 native suites and 363 research Python tests pass; zero
research skips/failures/errors. Legacy app/export qualification is not included.

2026-11-27 finished-tone targets: [target design 01](finished-tone-targets-01.md).
Explicit display-linear neutral bands and a composite middle-slope goal replace
generic "more contrast" tweaking. Reference PCHIP proposal meets those authored
goals, and retained native control replay is bit-exact. No native curve/default or
photo changed. Next review: one experimental native tone-only replacement and
three-arm/five-case photographic check, unchanged palette/depth/camera/view.

2026-11-27 photographic depth/readout batch: [18](implementation-18.md). Five RAWs,
six arms and native crops completed; all retained baseline PNGs match exactly.
Hold blanket brightness/depth-removal defaults. [Engine status 01](engine-build-status-01.md)
lists unfinished tonal/roll-off, color-depth, spatial/illumination, stock-family
and app-delivery work. Chemistry reconstruction is not a completion gate. 356
research/unit Python tests pass without skips, alongside 11 native/four desktop
suites; full legacy Python app/export qualification is not green.

2026-11-27 CURVE-02 diagnostic replay: [readout/depth review 02](readout-depth-review-02.md).
270 retained traces across five corrected-input cases replay successfully. Sampled
depth shaping darkens colors while the standard curve often lifts daylight tones;
late brightness also changes viewed chroma. No blanket exposure/contrast fix is
selected. Proposed next: six-arm existing-control depth/readout ablation, four
material variants per RAW, no new formula or default. Review before implementation.

2026-11-27 native camera-color integration: [17](implementation-17.md). Explicit
inverse ColorMatrix/Bradford now runs directly before analysis in the offline
character path. Seven-camera matrices agree with the independent reference within
8.89e-16; all five unchanged Portra comparisons are reviewed. 148 Python tests and
11 native suites pass. Accept this scoped handoff, not app migration or final stock
matching. Next: bounded tone/readout review on the corrected input; retain dark
placement, uncertain clipped highlights and unsupported Canon sRAW as open issues.

2026-11-27 camera-color batch complete: [review 01](camera-color-review-01.md) and
[stage contract v1](camera-color-stage-v1.md). Seven RAWs/five makes compared using
the current matrix, bounded DCP corrections and standard inverse ColorMatrix/
Bradford. Select the last as the offline candidate; bounded DCP clips real signed/
HDR values and is not the film-input default. 146 Python tests and 11 native targets
pass. Original Canon sRAW remains unsupported; a separate existing full Bayer
Canon provides coverage. No app changes. Next: explicit native offline route,
new scene identity and fresh rich analysis, then unchanged Portra controls. Existing
Canon pink speculars, uncertain lamp core and final placement/view remain open.

2026-11-27 flower appearance rejection: **pause CURVE-02/Portra profiling**.
[RAW color baseline diagnosis 01](raw-color-baseline-diagnosis-01.md) confirms that
the matrix-only technical path omits the selected Panasonic DCP's substantial
camera HueSat corrections; +2 EV/ACES further reduces bright color. Repair is not
the global cause. Embedded camera preview is colorful. Diagnostic-only tools and
evidence delivered; no renderer/default changes. Next gate: review and qualify a
complete, explicitly owned camera-color conversion across cameras, then revisit
placement/viewing before film tuning. Do not patch this in Portra parameters.

CURVE-01 implementation: [16](implementation-16.md), initial code `d9114d6`.
Analytic PCHIP derivatives, independent SciPy checks, six controlled variants,
five-RAW/native-crop review and sampling diagnostics delivered. A single shared-toe
revision (`598cd1b`) removes the first pack's viewed-black regression, without
changing palette, midtone slope, gray pivot or the sole ACES display transform.
235 Python/11 native tests pass. Standard v2 is the preferred offline tonal
foundation, not final stock/app acceptance. Previously next: CURVE-02 depth/color/readout
interaction; no microcontrast filter or further unbounded curve-retuning loop.
Final review, preview differences and retention are recorded in 16.

2026-11-27 priority correction: the user rejects v3's washed-out appearance.
[Curve/readout design 01](film-curves-readout-design-01.md) audits actual tone,
readout/view ownership, legacy/material curve domain mismatches and retained
neutral measurements. It proposes CURVE-01 (existing-PCHIP response diagnostics
and replacement tone controls), then color depth/readout, then spatial response.
Further palette-only tuning and app promotion are held. Design/research delivered;
implementation awaits review of this concrete roadmap, not a new solver approval.

The user clarified that convincing, attractive stock character is the objective,
not literal chemical simulation. Authored behavior informed by research and
photographs is legitimate; physical-data gaps must not indefinitely block it.
[Film character roadmap 01](film-character-roadmap-01.md) records the verified
implementation gaps, research/reuse choices and proposed COLOR-01..04 sequence.
Film-character rendering remains unchanged. Existing qualification
limits remain relevant to physical claims, not prerequisites for an authored look.
The [analysis handoff audit](analysis-handoff-01.md) is complete. Its missing
native attachment is now implemented in [10](implementation-10.md), with typed
local/global/spatial features, explicit limitations and scoped controls.
**ANALYSIS-03 native consumer implemented in [11](implementation-11.md). Next:
explicit tone/readout diagnosis and Portra character authoring.** Global adaptive controls
must be explicit; spatial/reliability maps are not required for local color work.
Native/offline feature integration and the local color consumer are implemented;
authored controls now affect photos. No stock match or shipping-app promotion is claimed.
[Character consumer review 01](character-consumer-review-01.md) now specifies that
checkpoint: native scene-referred authored branch, unclipped conversions, explicit
feature consumption, bounded conventional color controls and photographic review.
The user approved it; implementation/results are recorded in 11. No new rendering
math approval is inferred for tone, automatic placement or stock parameter tuning.

This direction supersedes the sequencing of the older qualification-only next
gate below; those open issues are retained as comparator limitations, not a
requirement to finish physical calibration before COLOR-01.

### Previous Batch: Material Qualification

The pipeline assembly and [08](implementation-08.md)'s optical response atlas are
complete. [09](implementation-09.md) delivers a bounded, explicitly authored E100
correction and conditional Portra 800 daylight/night/genuine portrait renders.
Negative spectral support and a chrome-color finding remain open; no app promotion
or new chemical coupling. Original source profiles and comparators remain intact.

### Previous Batch: Pipeline Assembly

1. Exposure ledger (complete, `cdbaf39`): explicit scene/film/readout EV; zero defaults,
   no image-statistics fitting or claim of calibrated film-plane exposure.
2. Color-domain stages (controls complete, `6253ca7`): pinned upstream xy input compression and OkLch
   output mapping, independently selectable from the strict reference. Preserve
   original input/missingness and report remapping as authored, not chemistry.
3. End-to-end runner (complete; see [07](implementation-07.md)): stages assembled,
   controls pass and four actual RAW scenes reviewed under the storage guard.
   sRAW remains unsupported. App promotion stays separate.

## Completed

- [Implementation 11](implementation-11.md), `3bae02d` / `a860736`: approved native
  color consumer and matched unclipped conversion, opt-in adapter and six authored
  controls rendered on four real RAWs. Manual overview/lamp/chrome/skin review;
  11 native / 188 Python reference / seven storage tests pass. Local capabilities
  are actually consumed; inactive controls bypass exactly. Tone/readout/Portra
  authoring remain open, not hidden behind a generic combined recipe or saturation.
- [Implementation 10](implementation-10.md), code `d3bf051`: native immutable
  feature bundle, typed summaries/local signals, padded-stride/orientation-safe
  proxy and offline attachment. Four real RAW handoffs verified, 11 native /
  184 Python reference / seven storage tests pass. Analysis took 0.17..0.29 seconds
  per case; only compact reports retained. Film consumer and app integration remain
  separate, and spatial/capture-reliability limits are explicit.
- [Implementation 09](implementation-09.md): established anchored isotonic E100
  candidate removes reversals without shifting the reference or optical origin.
  Portra 800 uses its own source/filters and a declared conditional paper readout.
  Daylight/night and a genuine Nikon full-RAW portrait rendered; the misnamed
  Canon candidate is actually a car interior and is recorded as such. 183 reference
  Python, seven storage and 11 native targets pass. Stock accuracy/app adoption held.
- [Implementation 08](implementation-08.md): optical exposure/color atlas and
  independent numerical/color-metric controls delivered. 3,676 of 3,977 authored
  controls supported, 301 explicitly below profile support. Color convergence is
  measurable before display mapping. Diagnosed inherited processed-curve reversals;
  do not hide them with display balancing or call them calibrated film behavior.
  171 reference Python tests pass; renderer and shipping app remain unchanged.
- [Implementation 07](implementation-07.md): explicit exposure ledger, independent
  authored xy/OkLch gamut policies and assembled E100 runner delivered. Four actual
  RAWs compared, 4,500 night overview lookup failures resolved by declared remap,
  no final clipping needed in supported candidate overview brackets. 163 reference,
  seven storage and 11 active native tests pass. Calibration/tails remain explicit.
- [Implementation 06](implementation-06.md): profile-bound optical exposure
  handoff and TH-KG3/CMY printer controls implemented. Three actual E100 RAW
  comparisons reviewed; sRAW remains unsupported. No repeated white normalization
  or Status-state relabeling. 146 Python reference, seven storage and 11 native
  targets pass. Relative exposure/output gamut and full negative support held.
- [Implementation 05](implementation-05.md): full source-vector audit and pinned
  optical/paper comparator implemented. Physics and basis/chunking tests pass;
  missing spectra have explicit passive bounds. The Status-to-optical bridge is
  rejected as incompatible, and negative print conditions remain unqualified.
  140 reference Python, seven storage and 11 native targets pass. No app promotion.
- [Implementation 04A](implementation-04a.md) and [04B](implementation-04b.md):
  pinned upstream JIT mapper passes fixed benchmark gates; typed boundary and
  authored readout agree with native controls. Actual night/car/lighthouse views
  expose support gaps, compressed negatives and steep/saturated reversal output.
  130 reference Python, seven storage and 11 active native test targets pass.
  sRAW/skin, physical readout and photographic acceptance remain unqualified.
- [Implementation 03](implementation-03.md): independent supported-domain PCHIP
  controls for one/three records, either density direction, explicit unknown zero/
  tails, separate Portra/E100 source bindings and compact response-window reports.
  Eleven native and 84 focused Python tests pass. Each material received 3,977
  controls; all E100 knots match the hash-pinned vector audit. No image/rendered-
  color acceptance, camera mapper, readout or app promotion implied.
- F2 design drafts: [material contract](material-contract-v1-draft.md) separates
  exposure input, independent effective-record response, typed state and readout;
  [response space](film-response-space-v1-draft.md) defines observational zones and
  pointers. No stock-relative definitions, nearest-stock data filling or implicit
  inverse model. Draft interfaces/coordinates await review; no native API added.
- F1B evidence slice: [stock evidence atlas 01](stock-evidence-atlas-01.md) audits
  all 33 profile identities and deeply compares CineStill/5219 and Portra/E100.
  Current 5219 undercoat construction is distinct from historical remjet; existing
  crossover coefficients remain authored. This is documentation, not calibration.
- F1B model/evaluation slice: [behavior specification](film-behavior-spec-01.md)
  records seven behavior families with inputs, stage ownership, evidence, cost,
  failures and tests. [Evaluation protocol](film-behavior-evaluation-01.md) defines
  independent/coupled/creative candidates, compact atlas and review gates. These
  are unimplemented proposals; no new image/benchmark evidence is claimed.
- Audited current technical scene output, float RAW hook, analysis structures and
  key domain assumptions against source, not only historical reports.
- Separated shipping developed-RAW behavior from offline scene-linear capability.
- Drafted `SceneInput`/analysis responsibilities, data inventory, exposure ledger,
  uncertainty states, module boundaries and validation gates.
- Recorded user acceptance of intended plateau default with its known failure
  mode. This supersedes the prior requirement to keep that policy opt-in as a
  product direction; it does not retroactively change code or test evidence.
- Addressed all four contract-review findings in the design: decoder/film scale
  separation, technical/user/illumination WB ownership, deterministic plateau
  eligibility with nominal fallback, and signed-Y accounting before clamping.
- Separated required input, optional analysis and future film mapping. No new
  API was claimed by the initial documentation-only edits.
- [Implementation 01](implementation-01.md) adds the native ownership/validation
  boundary, signed-Y statistics, optional EV summary and isolated policy selector.
  Ten native tests and 64 focused Python checks pass; actual-photo adapter/runner
  qualification was pending at that initial slice.
- [Implementation 02](implementation-02.md) connects the runner to verified source/
  worker identities and selected/applied policy evidence. Sony, Fuji and daylight
  lighthouse OFF/ON handoffs pass; sRAW is explicitly unsupported. Ten native CTests
  and 76 focused Python tests pass; 0.196 MiB retained, no new images.

## Next Gates

| Gate | Status | Exit condition |
| --- | --- | --- |
| C1: Review this contract | Review recommendations incorporated | Initial native types and metadata report implemented; material mapping remains a separate contract. |
| C2: Implement adapter and qualification | Accepted for tested full-frame offline scope | Real Bayer/X-Trans and nominal fallback handoffs pass. Rich analysis, sRAW and spatial reliability remain explicitly unsupported. No new chemistry. |
| F1: Research material approaches | Source review and comprehensive F1B design dossier documented | [Roadmap 01](emulation-roadmap-01.md), [stock atlas](stock-evidence-atlas-01.md), [behavior spec](film-behavior-spec-01.md) and [evaluation protocol](film-behavior-evaluation-01.md) separate evidence/proposals and define the next gate. No candidate qualification claimed. |
| F2: Review film exposure/material contracts | Sample-level independent controls delivered; full image/mapping/readout contracts still open | [Implementation 03](implementation-03.md) qualifies numerical controls and basic descriptor scope, not camera/film calibration. |
| F3: Offline modular prototype | Numerical controls and scoped mapper accepted; authored photographic diagnostic held | Qualify positive readout and curve-support policy; preserve domain/missingness and do not retune individual photos. |
| P1: App promotion | Not started | Separate explicit integration, defaults, compatibility and preview/export acceptance. |

## Open Questions And Priority

The approved [readout/support batch](readout-support-review-01.md) is implemented
in [05](implementation-05.md). Optical math and source audit are accepted for scope;
the separate processed optical handoff and explicit printer illumination/filtering
are implemented in [06](implementation-06.md). [07](implementation-07.md) assembles
exposure/gamut stages and closes tested local domain handling. Next is material
response/exposure qualification and spectral provenance, not pipeline rebuilding.
Do not splice external spectra into current Status records.

The approved [mapping/readout batch](mapping-readout-review-01.md) is complete;
[04B](implementation-04b.md) records measured outcomes and the photographic hold.

1. **Next gate F2/F3 negative readout quality:** E100's bounded correction is
   implemented/tested in 09. Review Portra 800's actual brackets and trace the
   underexposed chrome cast, with spectral support and fixed printer conditions
   explicit. No per-image balancing, invented tails or film-relative contracts.
   Keep the assembled pipeline and original comparators; no rebuild or new
   chemical coupling is needed for this gate. Resolve
   sensitivity provenance and negative spectral support before complete print
   claims; park unqualifiable data rather than endlessly balancing it. Existing
   Status records cannot be relabeled as dye amounts. Do not repeat the completed
   source coverage audit or substitute stronger casts/RAW tuning for qualification.
   Descriptors remain observational; anchors never define another stock's axes.
2. **Mapping limitations:** Retain the accepted reference candidate's strict
   domain, >2 EV worst benchmark error, uncalibrated film scale and explicit
   non-recovered spectra. Signed-domain repair requires separate reviewed evidence.
3. **Required for F2:** Which stock/process data are genuinely measured, and what
   negative versus reversal outputs and readout assumptions are defensible?
4. **Before spatial integration:** How to propagate observation/estimate support
   into aligned output maps without claiming calibrated uncertainty probabilities?
5. **Before app promotion:** RAW-kind coverage (including sRAW), expanded/calibrated
   skin qualification beyond the supported full Nikon portrait in 09,
   licensing, preview consistency and versioned default/preset compatibility.
6. **Before candidate B/C:** Select and approve interaction/residual equations,
   evidence class, parameter bounds and neutral-reference preservation. No custom
   model is implicitly approved by documenting creative possibilities.

## Review Decisions And Integration Status

- **Scale:** C2 transports decoder-relative samples without promising cross-camera
  calibration. F2 must identify film normalization, evidence and supported domain;
  unit gain remains an explicitly uncalibrated control, not a hidden calibration.
- **WB:** technical WB is already applied, user WB is optional/versioned/identity
  by default, and film illumination may be unknown. No automatic second WB or
  silent daylight assumption. The mapper must declare how it handles unknown input.
- **Highlights:** the implemented `observed_plateau_else_nominal_v1` selector uses
  the existing full-frame eligibility checks (matching maxima within 0.98..1 of
  nominal, at least 100 plateau sites per CFA channel), otherwise nominal 1.0.
  Record the reason; never swallow worker failures as policy ineligibility.
- **Analysis:** compute signed Y before any floor; report negative/zero/positive
  counts and unavailable log statistics when appropriate. Rich analysis is optional.
- **Material independence:** define each stock from its own declared data/conditions,
  not comparative offsets from another film. Fixed response-space zones/pointers
  are observational descriptors, not automatic unique film tags or inverse fitting
  targets. Independent numeric output must survive anchor removal/profile renaming.

These close design ambiguity and scoped handoff qualification, not every physical
qualification gap. Camera normalization evidence, material mapping, richer optional
analysis, spatial reliability and app integration remain open. Generated reports
were not rewritten to disguise missing visual or unsupported-input qualification.

Do not make progress depend on impossible recovery of lost highlight information.
Do not reopen the rejected record matrix or parked spectral solver without new
evidence and explicit review. Do not add semantic detection or large feature maps
unless an identified module needs them. Efficiency is a design constraint, not a
reason to hide an approximation.

## Research And Reuse Decision

Checked official documentation on 2026-11-26:

- [ACES input transforms](https://docs.acescentral.com/system-components/input-transforms/):
  supports the distinction between camera preparation/relative exposure and a
  downstream look. It does not validate our camera calibration or film sensitivity.
- [OCIO configuration authoring](https://opencolorio.readthedocs.io/en/latest/guides/authoring/authoring.html):
  distinguishes scene/display spaces, looks and display/view configuration. Reuse
  the existing pinned reference processor, not an additional rendering stack.

These are architectural references, not adoption of an ACES app working space.
Keep linear ProPhoto/D50 at the technical boundary for continuity with audited
code; ACES remains the separate viewing reference.

The earlier [boundary review](../research/camera-to-film-boundary-review-20261126.md)
contains candidate research leads. No candidate library, LUT, spectral solver or
new license/dependency is selected by this contract. Further material research is
deliberately the next segment after contract review, not an unbounded parallel task.

## Reproducible Inspection

2026-11-27 approved v3 implemented: [Portra v3 results](portra800-profile-v3.md).
Native pack matches the proposal; fixed-Y invariants and five-RAW hue/chroma
ablations run. 76/77 authored target checks pass; violet gain 1.451632 narrowly
exceeds 1.45 and remains explicitly failed. Retain the exact authored candidate
for appearance review, preserve v2, hold app promotion. No scene-specific tuning,
tone/view change, new solver or spatial/glow correction. Exposure follow-up and
retention evidence are recorded in the results document. Next: actual-output user
review and broader skin/mixed-light/pink coverage, not another infrastructure loop.

2026-11-27 parameter design: [Portra v3 proposal](portra800-parameter-design-v3.md)
translates the character guide into a full numeric pack and effective response
windows. V2 audit shows violet spillover and limited stronger-warm-color expansion.
Proposed changes target those while keeping tone/depth/casts/view fixed. JSON
structure/bounds/order checked; no native/photo validation, new renders or runtime
promotion. Next gate is review, then one v2/v3 hue/chroma-ablation batch, not a
new solver or scene-specific correction.

2026-11-27 Portra profiling and documentation: the detailed
[color character guide](portra800-color-character-guide.md) separates product/lab
evidence from authored per-color interpretation. The implemented
[v2 candidate](portra800-profile-v2.md) uses the existing hue/chroma/lightness/tone
engine under fixed placed inputs and ACES. Five RAWs and 1,940 atlas points were
reviewed; 223 Python tests and 11 native targets passed. Retain v2 for user review,
not app promotion. Next: bounded photographic refinement and broader skin/pink/
lighting coverage. No general solver, new decoder or hidden exposure policy needed.

2026-11-27 exposure ownership closed for the scoped offline character path:
[Implementation 15](implementation-15.md) separates declared input placement,
creative film EV and output brightness. Five-RAW identity early/late pairs matched
exactly; nonlinear controls differed. Use explicit input placement and readout zero
as the next profile-authoring starting condition, with pinned ACES, not automatic
brightness correction. Next is bounded Portra authoring, not another general
exposure solver. No historical readout-ledger migration or app promotion.

2026-11-27 fundamentals-first delivery: [Implementation 14](implementation-14.md)
adds shared monotone scene-tone and chroma responses, hue-selective lightness and
exact native sample tracing. Five supported RAWs plus 555 synthetic samples were
evaluated; 211 Python tests and all 11 native targets passed. Generic controls
demonstrate deeper/richer color but oversaturate skin and do not resolve dark
nominal placement. No stock tuning. Next: settle explicit placement/view ownership
with stage evidence before Portra v2; spatial/capture-confidence/sRAW remain open.

2026-11-27 user appearance rejection: the muted candidate is not accepted Portra.
[Color engine gap review 02](color-engine-gap-review-02.md) audits delivered versus
missing controls and proposes stage-by-stage color tracing, nominal placement/view
ownership, conventional color-depth controls and own-space Portra v2 profiling.
Numerical passes do not overrule the photographic rejection. Shared controls are
now delivered in Implementation 14; the Portra candidate remains unchanged.

2026-11-27 photographic expansion: [flower/pink portrait review](photographic-expansion-01.md).
Flower rendered with unchanged Portra parameters; sky/foliage remain muted and
palette review stays open. Pink portrait RAW is present but Canon sRAW, rejected
by the fresh CFA-only adapter. Pending implementation support, not a missing-file
request; no silent TIFF/legacy substitution. Review a LibRaw-based non-CFA adapter
before implementing it rather than removing the existing safety check.

2026-11-27: the user approved the placement policy and Portra batch.
[Implementation 13](implementation-13.md) provides explicit/replayable readout
placement, optional selected-area metering and a distinct native authored Portra
candidate. Review its final photographic findings and next gate; do not treat the
candidate as calibrated film chemistry or silently promote it to app defaults.

2026-11-27 placement review: whole-image median normalization would suggest +4.014
EV for the night photograph. [Exposure placement review 01](exposure-placement-review-01.md)
recommends explicit readout EV and optional user-selected area metering, not hidden
normalization or the legacy Lightroom-fitted exposure table. The concrete offline
placement/Portra batch is proposed for review; no rendering policy changed here.

2026-11-27: [Implementation 12](implementation-12.md) adds the approved offline
exposure/tone/readout comparison. Film exposure and downstream readout exposure
are explicitly separate; existing ACES remains the sole display renderer. No
automatic placement or shipping change. See that record for the findings, exact
startup command, retention and next placement/Portra authoring gate.

2026-11-26 mapping update: the pinned forward-mapping candidate passes the fixed
nominal and tail-stress benchmark gates using the original upstream Numba JIT.
One shared isolated venv resolves the NumPy/Numba conflict without modifying
global Python or dropping validation. See [Implementation 04A](implementation-04a.md)
for exact commands, numerical limitations and retention. The material/readout
experiment is complete in [Implementation 04B](implementation-04b.md): numerical
controls accepted; photographic output held after actual RAW review. Next is a
reviewed positive-readout and curve-support policy, not app integration or coupling.

Run from `D:\Codebases\DFEE` in PowerShell:

```powershell
git branch --show-current
git status --short
Get-Content docs/scene-to-film/README.md
Get-Content cpp_engine/include/dfee/dcp_developer.hpp
Get-Content cpp_engine/include/dfee/analyzer.hpp
Get-Content cpp_engine/include/dfee/film_density.hpp
rg -n 'develop_scene_linear|camera_to_working|baseline_exposure_applied' cpp_engine/src/dcp_developer.cpp
rg -n 'highlight_headroom|generate_zone_masks|analyze_color' cpp_engine/src/analyzer.cpp
python tools/research_storage.py status
```

No service/startup command or endpoint was added. Existing producer CLI contracts
remain unchanged; future experiments must use `research_storage.py run` and a new
child of `test-outputs`, with a declared artifact budget. No new image artifacts
or dependency downloads were needed for this audit.
