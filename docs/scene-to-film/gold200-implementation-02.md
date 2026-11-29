# Gold 200 Complete Offline Build

2026-11-29. Branch `scene-analysis-v2`. Approved scope: build the complete authored
offline appearance, test it and integrate the render command. Desktop migration,
absolute camera exposure calibration and measured film chemistry are not claimed.
Sources/character: [guide](gold200-color-character-guide.md).
Qualified cast mechanism: [G1](gold200-cast-foundation-01.md).

## Current Visual Gate: Scoped Offline Acceptance

Latest work (2026-11-30): protected-cast candidates v8-v10 implement the approved
color-interaction correction. V10 is preferred in paired reviews but scores
7.6/10 overall, below the declared 8/10 bar. **Hold promotion**: the standard
`gold200` command remains v7. This is a reviewed candidate delivery, not a claim
that broad Gold appearance has been finalized. Clean material previews and the
remaining issues are recorded in the protected-cast section below.

2026-11-30: v7 clears the declared overall visual bar at 8.2/10 with no mandatory
correction in the three reviewed scenes. This supersedes the v2 rejection below,
not its historical record. The offline command now selects v7; user acceptance,
night/extreme-highlight coverage and desktop promotion remain separate gates.

2026-11-29: the user rejects v2's cast/crossover as visually insufficient. This
supersedes the assistant's positive appearance assessment below; numerical passes
do not establish a convincing Gold look. The offline command still selects v2;
that selection is not visual acceptance or desktop promotion.

Use critique-driven iteration for Gold and subsequent stocks:

1. Give a fresh subagent the no-film reference and candidate, without tuning
   history, coefficients or the implementer's verdict. Label reference provenance;
   a technical RAW rendering is not an original camera JPEG or scene ground truth.
2. Request a candid overall score, confidence, observed strengths/deficits in
   color families, cast, density, contrast, roll-off and texture, and three ranked
   visual changes. A score is subjective feedback, not a calibration measurement.
3. Separate visible evidence from inferred stock character. One image cannot
   establish crossover; use a neutral exposure ramp and matched brackets when
   that behavior is at issue. Do not require a reviewer to invent split-toning.
4. Make one focused candidate addressing the critique, compare on the same photo
   and ramp, then request another independent critique without the previous verdict.
5. Expand to photographic holdouts and regression checks only after meaningful
   visual progress. Independent critique supplements, not replaces, user review.

No new bulk render or regression batch is required for this initial critique.

### Independent Critique: Camper, Round 1

Fresh subagent `01a2288b-f8b5-7ab3-a798-962a0f11884b` received only the image
locations, reference provenance and a neutral evaluation brief, without this
thread, profile parameters or earlier verdicts. Inputs: top-left no-film panel of
`test-outputs/gold-warm-camper-20261129/warm-camper-overview.png` and standalone
`user-exports/gold200-v2-camper/render.png`. Different display sizes and the
reference's unfinished surface limit fine texture/contrast attribution.

Verdict: **5/10, moderate confidence**, not convincingly stock-specific. Observed
blue dominance and petrol/navy painted shadows; chalky gray foreground sand;
rust-red weight but somewhat closed colored shadows. Warmth is concentrated in
already warm materials, with little integration into pale tones. Retained
strengths: recognizable paint colors and detail, controlled highlights, no blanket
yellow wash, fake faded blacks or conspicuous glow. Fine grain is visible but
slightly noise-like at this scale; do not retune finish from this comparison alone.

Ranked next visual targets:

1. Restrain middle/dark blue chroma and recover painted-panel differentiation.
2. Give pale sunlit tones a modest warm-gray/straw balance, not yellow-white.
3. Improve lower-mid/shadow separation without removing the black anchor.

The reviewer explicitly could not establish exposure-dependent crossover from
one image. These are authored look targets, not measured Kodak properties. Next
candidate should isolate cast from palette/density changes on this same scene,
with a neutral exposure ramp; no broad batch until independent critique shows
meaningful progress. No coefficients, contract selection or exports changed in
this review round.

### Critique-Driven Candidates: 2026-11-30

Working target declared before iteration: 8/10 with no major visual objections,
followed by a small photographic holdout check. Scores are subjective and reviewer
variance is not a measured improvement. Each candidate gets a fresh reviewer,
without prior scores, tuning history or an approval target. No repeated rating of
an unchanged candidate to obtain a favorable score.

| Candidate | Fresh reviewer | Score | Feedback and next action |
| --- | --- | --- | --- |
| v3 | `01a22897-eb96-7782-a7f6-8333b062c37c` | 6.5/10 | Blue families improved; pale tones subdued, orange-red heavy, recesses dark. Refine balance. |
| v4 | `01a2289a-3f6b-70f1-9ef0-5f4c1c13c054` | 6.5/10 | Pale tones brighter but yellow-gray, orange still dominant. Not sufficient progress. |
| v5 | `01a2289c-a9eb-7e12-b7b0-9e24cd304f00` | 7.5/10 | Convincing warm/cool relationship and creamy pale tones, no mandatory correction or obvious artifacts. Optional extra near-black separation; check holdouts before further tuning. |

Evidence: `test-outputs/gold200-visual-round{3,4,5}-20261130`. Each contains one
camper overview, two native crops, neutral ramp and compact provenance. New
candidate rows use the same 512-pixel geometry as the existing no-film reference;
finish is off throughout to isolate the local response. Panels: previous candidate,
cast-only, tone/palette-only, combined. Each baseline is the exact preceding
profile, not a moving recreation. Cast-only changes no tone or palette fields.

V3 reduced blue chroma reinforcement/selective darkening, opened colored shadows
and introduced stronger exposure-dependent warmth with a mildly cooler shadow
tail. V4 reduced red/orange gain and brightened pale tones. V5 rotated warm hues
slightly back from orange, softened warm-color darkening, moved the cast away
from olive toward amber, and eased the deep toe without adding a black floor.
All are authored hypotheses using existing native operators, not chemistry claims.
Kodak E-7022 was rechecked: saturation/sharpness/latitude are manufacturer claims;
these cast vectors, hue shifts and toe coefficients are not measured by Kodak.

The existing runner/native protocols gained explicit revision 3/4/5 controls;
v1/v2, prior stocks, CLI contract and finish remain unchanged. Three focused tests
pass (2.2 seconds): frozen preceding baselines, independent stage replay, signed/
HDR and exact-black controls, cast isolation, EV equivalence and protocol bounds.
No full regression batch. Source-linked float proxies are pruned after each run;
only compact reports, ramps, comparisons and compressed trace reports remain.

Reproduce one candidate (substitute 3/4/5 and a fresh output directory):

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
& $py tools/research_storage.py run --output test-outputs/gold200-review-new --limit-mib 32 -- $py tools/gold200_reference.py --output test-outputs/gold200-review-new --revision 5 --mode photos --cases camper
```

V5 has not reached the declared 8/10 bar. Two holdouts (portrait and flower) are
the next visual gate, not automatic contract promotion or another full test batch.

V5 holdout review (`01a2289e-2ebc-7be0-858c-d9d17a9606d3`), evidence
`test-outputs/gold200-visual-holdouts5-20261130`: portrait 7.5/10, flower 8/10,
moderate confidence. Portrait skin remained believable but orange-brown dominance
reduced skin/makeup/hair differentiation. Flower had no major objection; green
variety could be better preserved. No obvious halo, posterization or dirty
highlight cast at overview scale. This is real progress, but not a blanket pass.

V6 therefore retains v5's complete tone curve, reduces orange-family gain and
mid-exposure cast slightly, and reduces green-to-yellow hue displacement. The
change is a fixed hue/exposure response, not face detection or per-photo grading.
It is being rechecked on the same camper, portrait and flower, with clean candidate
images saved separately from the control panels. No grain or optics retuning.

V6 evidence: `test-outputs/gold200-visual-round6-20261130`. Independent camper
review (`01a228a1-0872-7262-b6b5-8fc14fe73347`) scored 7.5/10, no mandatory
correction; optional more outdoor midtone substance. Independent holdout review
(`01a228a1-c0d8-7800-9255-8f4481f381d3`) scored portrait 8/10, flower 7.5/10,
no mandatory corrections. Skin/makeup/hair differentiation was now convincing;
flower water/vegetation remained somewhat light. Confidence moderate, not a
precision measurement. Scores are retained even where a later scene score falls.

V7 retains v6 tone/cast and adds only .04 EV mid-zone selective depth at yellow/
ochre hue nodes and .10 EV at green-through-blue nodes, plus .04 mid-zone blue
gain. Periodic hue blending and source-exposure weights remain unchanged. This
targets photographic substance without a global saturation/contrast push. Cast
and baseline panels intentionally have identical pixels in this round. The
palette-only and combined panels also coincide: no new cast is being claimed.

Final v7 review (`01a228a4-dff2-77d1-a865-c2dfd19b7320`), fresh and blinded to
history/target: **8.2/10 overall**, camper **8.5**, portrait **7.8**, flower **8.3**,
moderate overall confidence. No mandatory changes. Warm pale materials, grounded
shadows, separated blues/reds/yellows and outdoor density were convincing; the
portrait's amber skin/hair/lip overlap remains an optional refinement, not hidden
as a numerical pass. Ramp smooth at overview scale, with no obvious banding,
cast jumps, halos or dirty highlight wash. These ratings are one reviewer's
judgment, not an objective accuracy score or proof of exact stock identity.

Evidence: `test-outputs/gold200-visual-round7-20261130`; clean images are
`camper-candidate.png`, `portrait-candidate.png`, `flower-candidate.png`. Prior
rounds, including flat scores and reservations, remain available. No unchanged
candidate was repeatedly sent to different reviewers to fish for a better score.

Decision: **accept v7 as the offline authored Gold candidate for user review**.
Contract recipe `gold200-combined07`, profile `authored:gold200-combined.v7`, hash
`7c4cc98e282fc3c9b2d358e84b0e68680bc81b09db19a056648d343436e6d047`.
No new solver, decoder, WB, exposure placement or finishing algorithm. No claim
of exhaustive lighting/skin coverage; do not tune away known input limitations.
Next gate: user comparison of clean renders, then a small night/extreme-light
holdout before any broader promotion. Do not start another broad batch by default.

Final delivery checks: 17 focused profile/command tests pass in 1.8 seconds,
including the exact selected native profile hash. Portra/K64 contracts and Gold
finish compare exactly equal to the previous committed contract. Full regression
and large photographic batches were deliberately not repeated.

Clean 1024-pixel, stock-finished export (opened and inspected):
`user-exports/gold200-reviewed-v7-camper/render.png`, with complete settings JSON.
The first export attempt failed before development with a truncated binary IPC
payload (742 / 136323072 floats); the unchanged command succeeded on retry.
Retain failed run `test-outputs/render-1549597643-gold200-20261129T185210Z-9e81cd`
and successful run `test-outputs/render-1549597643-gold200-20261129T185457Z-1de6c0`.
The intermittent transport cause is **not established or fixed**. No decoding,
transport or look changes were made to conceal it. Investigate streaming/large
pipe transfer reliability if it recurs, before calling transport robust. Python's
[subprocess guidance](https://docs.python.org/3/library/subprocess.html) was
checked; it does not establish the cause of this particular failure.

Final retained research: 69.41 MiB of the 1 GiB budget, 19.09 GiB free. Each
iteration pruned regenerable float proxies, preserving selected images and
compressed trace reports. No source photos, reference fixtures or active builds
were deleted or copied into new collections.

## Execution Plan

### Protected Cast Candidate: V8 (2026-11-30)

User approved the opt-in cast-protection correction after diagnosis, before
implementation. V7 remains the selected offline default until visual review.

**Confirmed stage interactions, not a new WB diagnosis:** archived boat samples
already have a cool blue input, but v7 cast weakens it and raises red relative to
green. At one sky sample, C/L falls .1159 to .0823 at the cast alone. View RGB
changes [129.5,146.1,177.1] to [137.4,145.3,166.5] (0..255 units). The source is
not a reference measurement of the real sky, but this additional loss is ours.

`test-outputs/gold200-v7-color-diagnosis-20261130` contains an explicit native
128-pixel bright-paint crop at oriented full-frame [2800,1400] and stage traces.
One sample starts at viewed [241.25,32.52,24.20], source EV .987. Tone alone
raises it to [255,97.94,78.13]; color mapping increases C/L .4192 to .4393, then
density/cast finish at C/L .4705 and viewed [255,82.83,56.18]. Thus neither a
claimed RAW clipping defect nor ACES alone explains the change: our aggressive
positive tone placement, color boost and unprotected cast interact. The existing
view's display red ceiling is not proof of sensor saturation. No whitening or
highlight reconstruction was added.

Reuse decision: saturation-dependent toning is established in
[RawTherapee's documentation](https://rawpedia.pixls.us/color_toning/).
Reuse our source Oklab C/L and local evaluator, not another decoder or a custom
solver. No GPL implementation code copied or new library linked. Keep the pinned
[ACES chroma/view transform](https://docs.acescentral.com/system-components/output-transforms/technical-details/chroma-compression/)
unchanged; film-color authoring and display-gamut mapping remain separate.

**Additive reference contract:** `cast_protection_relative_chroma` in
`CharacterProfile`, default 0 (exact legacy behavior). A positive authored knee k
scales the cast vector by `k*k / (k*k + source_relative_chroma^2)`, using source
analysis before tone/palette/density. It never selects objects, images or named
hues. Bounded [0,1], finite; 0 is off, k is the half-opacity C/L. Validation and
independent replay cover this; `hypot` avoids squaring a large input in native
evaluation. Constant work per pixel, no extra image buffers or neighborhood pass.

Only enabled profiles serialize the field and advertise `local-response.v3`.
Profiles with the default 0 retain their exact previous JSON/hash and evaluator
arithmetic; earlier recipes and shipping settings are not silently reauthored.
Archived v7 bright-paint outputs remain bit-exact under the rebuilt evaluator.
An independently implemented Python replay agrees with the new native path.

V8 ablations: baseline = exact v7; cast = protection only with k=.065; palette =
softer medium/high-chroma curves, red hue rotations returned toward input, and
stronger existing warm-family selective depth; combined = both. Tone curve,
neutral cast vectors, WB, camera characterization, viewing, grain and optics are
unchanged. These coefficients are an authored candidate, not measured chemistry.
Warm-family darkening is explicitly a risk for skin and must be reviewed, not
accepted merely because a sample loses its hot red appearance.

Two focused protected-cast tests pass in .33 seconds: isolated ownership and old
hash, decreasing cast influence, finite/bounded controls, signed/HDR/black,
independent replay and content/EV equivalence. No full regression batch yet.
Photographic gate: boat, reflective car and portrait under matched v7/v8 settings,
with a fresh independent critique. Evidence directory:
`test-outputs/gold200-protected-cast-v8-20261130` (48 MiB guarded session).

V8 paired critique (`01a228c7-2462-77c1-9d84-146c1500296c`): boat A 6.0 / B 6.5,
car A 6.5 / B 7.5, portrait A 7.0 / B 7.5. A is the exact same-size unfinished
v7 control, B is v8; separate no-film references were provided. Scores are not
directly comparable to other reviewers' earlier absolute ratings. Cleaner blue
separation, fuller scarlet paint, and better rosy skin/golden hair/red lip
differentiation are improvements. Portrait loses some honey warmth, but retains
enough to read as authored rather than simply neutralized. No mandatory artifacts
established. Main remaining concern: boat still lacks chromatic depth. Warm
neutral ramp remains smooth. No promotion based on these moderate scores alone.

V9 therefore retains v8's cast, warm-family response and tone; only mid/high
cyan-through-blue selective lightness gains .25 EV depth, using the existing
periodic hue response. No global saturation, exposure, WB, dehaze or semantic
selection. Same three scenes are rechecked. V8 remains a frozen control;
`cast` is intentionally a no-op in v9, isolating the color-depth change.

V9 paired review (`01a228cb-409f-7412-a30d-e74ce87d39d3`): boat A 7.0 / B 7.3,
car A 7.2 / B 7.4, portrait A 7.5 / B 7.5. Small outdoor improvement rather than
simply darkening; the muted reference skies and dense source shadows remain.
No mandatory artifact correction demonstrated. Evidence:
`test-outputs/gold200-protected-depth-v9-20261130`.

V10 retains v9 tone, cast and warm-family response. Mid/high cyan-blue gains add
.12; three cool hue nodes move a further 2..4 degrees away from violet. This is
fixed hue/exposure authoring, not sky detection or dehazing. A fresh paired review
(`01a228cf-fd5e-7131-8187-f2d59aad1af9`) rates boat 7.0 -> 7.5, car 7.3 -> 7.6,
portrait 7.5 -> 7.8; overall B 7.6, moderate confidence. B is richer/cohesive rather
than unnaturally blue or simply darker. Red paint, metal and dry ground remain
distinct; portrait retains blush/highlights/cooler shadows rather than uniform
orange. The sky approaches conspicuous grading but is not electric; more global
blue/warmth/shadow density is specifically discouraged. No mandatory artifacts
at overview scale; warm ramp remains smooth. Evidence:
`test-outputs/gold200-protected-color-v10-20261130`.

**Decision: retain v10 for user visual review, not default promotion.** The
8/10 photographic target is not met, and different reviewers' scores must not be
combined into a fabricated progression. The concrete cast/boost interactions are
improved, but inherited haze, dense source shadows and broader stock identity
are not thereby solved. Stop coefficient nudging for this delivery: next gate is
user review of these clean previews, followed by a small stock-finished/night
check if this direction is preferred. Do not force sunny weather, whitening or
extra glow to make the score rise.

Candidate: `authored:gold200-combined.v10`, hash
`10490752411bbf1fc84089bdee78fbf9596cb8028b70a20f2e20c25699c59624`.
The matched-double source Oklab pair now supplies protection C/L before any tone
change, avoiding a division by the analyzer's lower-precision lightness on
extreme signed/dark samples. Relative-chroma consumption and the protected-cast
module are explicitly reported. Old opt-out arithmetic and profile hashes stay
unchanged. Earlier masked previews retain their original binary provenance;
they were not silently regenerated after this precision tightening.

Final focused checks: 7 tests pass in 1.78 seconds. They cover the new control's
bounds, neutral/warm locality, isolated ablations, independent replay, frozen
candidate baselines, source C/L attenuation, very dark/bright/signed inputs,
exact black, EV/content locality, malformed protocols and the unchanged v7 pin.
No full regression batch or stock-finish retuning.

Clean exports (512-pixel long edge, **tone/color only; finish off**):

- `user-exports/gold200-v10-material-boat/render.png`
- `user-exports/gold200-v10-material-reflective/render.png`
- `user-exports/gold200-v10-material-portrait/render.png`

Each has a matching `settings.json` with explicit preview schema, full profile,
source identity, early exposure, geometry, worker provenance and PNG hash.
The guarded delivery copies verified existing candidates, not another RAW decode;
original review evidence is preserved. Reproduce with a fresh research directory:

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
& $py tools/research_storage.py run --output test-outputs/gold200-protected-new --limit-mib 48 -- $py tools/gold200_reference.py --output test-outputs/gold200-protected-new --revision 10 --mode photos --cases boat reflective portrait
```

Final research storage 91.07 MiB / 1 GiB, 19.05 GiB free. Generated float proxies
pruned after each run; compact reports, compressed traces and selected images
retained. Desktop, saved edits, other stocks, source photos and standard CLI
selection remain unchanged. No new dependencies or duplicate environments.

### Additional V7 Scene Check: 2026-11-30

User requested other photos after the initial three-scene review. Rendered the
unchanged selected profile with stock grain/bloom/halation, 1024-pixel long edge,
film/readout EV zero. Existing placements: boat +2, night +1, reflective car +2.
These are additional scenes for v7, not previously unused RAWs for the project.
All three exports completed on the first attempt; settings verify the exact v7
hash and 1024x683 geometry. No rebuild, profile tuning or regression batch.

| Scene / source | Clean export directory under `user-exports` | Independent score |
| --- | --- | --- |
| Boat / `8860123883.nef` | `gold200-v7-boat` | 6.5/10 |
| Night / `4592278954.raf` | `gold200-v7-night` | 7.5/10 |
| Reflective car / `0905196799.nef` | `gold200-v7-reflective-car` | 7/10 |

Each directory contains `render.png` and full `settings.json`. Fresh reviewer
`01a228b9-3ad5-78f3-8a08-19804edddf04` received only technical no-film reference
panels and clean candidates, without previous scores, parameters or verdicts.
Reference: top-left panels in `test-outputs/gold200-photos-v2-20261129` for the
matching scene. References are unfinished ~512-pixel technical renders, not camera
JPEGs/scene truth; texture attribution is limited by finish and resolution.

Observed weaknesses: boat sky lavender-gray and broad daylight palette somewhat
veiled; night sky texture assertive and pedestrian-light orange strong; car's
bright red paint electric/coral with less comfortable tonal separation. Reviewer
did not establish hard clipping or a mandatory correction from these views.
Source darkness, existing lamp halo/core and mixed chrome reflections must not
be misclassified as new effects. No obvious halos, banding or tint boundaries.
Confidence moderate; these scores remain recorded without retesting for approval.

Decision: keep v7 unchanged for user comparison, but **do not generalize the prior
8.2/10 scoped acceptance to all scenes**. More work remains for broad look
consistency. Next focused investigation: trace bright red chroma/density versus
the technical reference and material/view stages; separately establish whether
the boat's lavender-gray sky is inherited or introduced. Do not solve either
with global yellowing/desaturation or a photo-specific preset. Night grain is an
optional refinement, not a reason to retune all finishing during this color check.

Post-session storage: 69.58 MiB research retained, 19.07 GiB free. Float proxies
were pruned by the existing command; reports and compressed traces remain. No
source photos, prior exports or visual references modified.

- [x] G2a: independent Gold tone, toe/shoulder and color/depth/chroma parameters;
  identity, tone-only, palette-only, cast-off and full controls.
- [x] G2b: numerical stage replay, neutral targets, color/exposure continuity,
  neutral-centered casts, signed/HDR, exact off and old-stock isolation.
- [x] G3: six RAWs, fixed-placement and compensated film-exposure brackets;
  inspect actual images and relevant crops, refine only on demonstrated failures.
- [x] G4a: separate restrained grain/bloom/halation finish; review off/on and native
  crops. Preserve existing algorithms and prior stock finish coefficients.
- [x] G4b: `gold200` command, full-profile hash, explicit placement/film/readout EV,
  clean user exports, regression tests and final accept/revise/hold decision.

## Authored Targets Declared Before Rendering

These are digital appearance goals, not Kodak measurements. Composite neutral
windows are measured after the pinned ACES view, in display-linear Y:

| Input EV | Allowed Y |
| --- | --- |
| -3 | .002 .. .015 |
| -1 | .04 .. .10 |
| 0 | .13 .. .18 |
| +1 | .27 .. .42 |
| +2 | .48 .. .66 |
| +3 | .66 .. .84 |
| +5 | .86 .. .98 |

Gray-region composite log-Y slope: 1.15..1.70. Exact black; no raised black floor.
Strictly increasing neutral brightness over -8..+5 EV, continuous bounded tone
and cast response, and no new hue-wrap discontinuities or material hue folds.
Protect low-chroma warm coordinates from excessive saturation (nominal C/L gain
at .03/.08 no more than 1.35). Cast increment norm no more than .0035 and rate
no more than .0035 per EV for this first restrained appearance, not a generic
engine limitation. Extreme source chroma must remain compressed rather than
being pushed to one flat saturation plateau.

The intended nominal appearance has full reds/yellows, clear blue/cyan color,
dense differentiated foliage, believable gently warm skin and smooth bright-color
roll-off. Tone must stand on its own; warmth cannot excuse a washed-out result.
Near-neutrals may follow the small declared locus without automatic whitening.

G3 uses fixed input placement: flower/car/lighthouse/boat +2 EV and studio
portrait/night +1 EV, matching existing review choices. These are not automatic
or radiometrically calibrated. Creative film EV and readout EV are recorded
separately. No image histogram fitting or per-image profile coefficients.

## Boundaries

Fresh `CharacterProfile`, not a Portra/K64 subclass or legacy Gold YAML import.
Existing evaluator and native decode are reused. Published Gold exposure examples
inform qualitative decisions but are not scanned colorimetric targets. All new
profile/finish coefficients are authored. Any refinement keeps its failed result
and explains the change; acceptance windows are not silently relaxed.

Use the active build/shared research interpreter, sequential RAW cases, guarded
new `test-outputs` children, compact reports/crops and immediate float cleanup.
User exports remain separate. Exact commands and final findings follow below.

## G2: Local Response Delivered

`cpp_engine/include/dfee/research_gold200.hpp` defines one independent profile,
with identity/tone/palette/cast-off/full controls. Neither prior stock nor shipping
Gold YAML is imported. The existing monotone response, periodic hue interpolation,
relative-chroma compression, selective density and three-zone cast are reused.
No new solver or dependency. Coefficients are authored, not Kodak curve fits.

`tools/gold200_reference.py` consolidates numerical, photographic, bracket and
finish review modes. `dfee_character_cast_reference --gold-samples` adds a versioned
diagnostic without changing the original cast CLI. RAW recipes are separately
versioned; full profile objects are compared across synthetic/native RAW output.

Numerical record: `test-outputs/gold200-numerical-v3-20261129/numerical.json`.
1,800 authored hue/chroma/exposure coordinates per control, plus 417 dense neutral
samples. Independent PCHIP/matrix/color/cast replay maximum relative error below
1e-6. Composite gray slope 1.3833; neutral display-linear Y at -3/-1/0/+1/+2/+3/+5
EV: .00328/.05132/.14768/.34317/.56495/.75837/.91436. All predeclared windows pass.
Low-chroma warm maximum relative-chroma gain 1.264; hue-neighbor steps range
4.637..5.708 degrees for 5-degree input increments, including the hue wrap.
Cast increment norm .001783 and maximum change .000975/EV meet their bounds.
Exact identity/black, signed bypass, HDR transport, EV equivalence and unrelated-
content locality pass. Additional compression sweeps remain strictly ordered.

Two initial harness failures are retained, not hidden: v1 passed a flattened
array to the existing HxWx3 sRGB decoder; v2 incorrectly demanded a compressed
blue HDR swatch remain above one. The corrected HDR check verifies above-one
transport using a bright red sample and signed transport separately. It does
not forbid legitimate color compression. No profile coefficients or appearance
targets were changed to make these tests pass. The first photographic attempt
also exposed the generic verifier's legacy identity recipe-name assumption;
the runner now explicitly verifies the new identity control's exact bypass.

Reproduce from repository root with the shared research Python (`$py`):

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
& $py tools/research_storage.py status
& $py tools/research_storage.py run --output test-outputs/gold-numerical-new --limit-mib 16 -- $py tools/gold200_reference.py --output test-outputs/gold-numerical-new --mode numerical
& $py tools/research_storage.py run --output test-outputs/gold-photos-new --limit-mib 64 -- $py tools/gold200_reference.py --output test-outputs/gold-photos-new --mode photos
& $py -m unittest tests.test_gold200_reference tests.test_gold200_cast_reference -q
```

G2 numerical controls are accepted. Photographic/finish acceptance is a separate
gate below, not implied by these passes. No app/default or old-stock changes.

## G3: Photographic Review

`test-outputs/gold200-photos-v2-20261129`: six complete full-size technical
decodes (lighthouse, night, reflective car, portrait, flower, boat), four local
controls each at 512-pixel edge, selected 128-pixel crops. Columns/rows are
identity, tone / cast-off, full. The profile object matches the synthetic
contract exactly, including metadata and coefficients; no per-photo retuning.

Assistant opened all six overviews and selected sky, architectural neutral,
chrome/paint, portrait and lamp crops. Sky/water have deeper blue/cyan separation;
flower reds/yellows are full, foliage is denser and varied, skin retains a warm
appearance, and chrome remains distinct from red paint. The small neutral cast
is intentionally much less visible than palette/tone. No broad purple wash,
new dark outlines or sign-wide glow were visible. These are subjective scoped
findings, not proof of a uniquely correct Gold appearance. Saturated reds are
deliberately strong; broader red fabrics/skin still need user review.

The initial portrait crop covered hair, not a cheek. Finish/final bracket review
uses `[1750,2400,128,128]` for actual cheek texture. The initial lamp crop mostly
covered its core; final review adds `[3550,350,128,128]` for the light boundary.
The complete face is inspected in the overview, not claimed as a native full-face
qualification. No source/reference photos were altered to improve the result.

`test-outputs/gold200-brackets-20261129` retains the initial inverse-EV compensated
sweep. Its labels ev0..ev5 are variant indices: film EV -2/-1/0/+1/+2/+3, not
the actual EV labels. The final sweep is separately and explicitly labeled:
`test-outputs/gold200-brackets-final-20261129`. Portrait, flower and night each
include six exposures, inverse-EV compensated panels and `*-fixed.png` panels
at unchanged readout EV 0, plus native crops. This records both exposure and
readout effects rather than mistaking compensation for a change in chemistry.
Compensation is exactly minus creative film EV, not an image/median/skin fit and
not a promise of matched brightness through a nonlinear curve.

Within the compensated sweep, heavier exposure gently softens bright color and
tonal separation; there is no abrupt neutral cast jump. Fixed-readout exposure
changes are naturally much larger. Night is dark at the declared placement;
there is no automatic brightening or tungsten spectrum inference. Unreliable
highlights retain the existing explicit policy and its limitations.

One RAW decode per case/experiment; local controls follow the existing reduced
linear proxy route. Whole-image traces are checked against isolated native pixel
responses in the final bracket/finish runner. This qualifies source locality,
not full-resolution nonlinear sampling commutation.

## G4a: Finish Review

`test-outputs/gold200-finish-20261129`: portrait, flower and night, paired base/
finish overviews and native 128-pixel crops. Existing optics run before Gold
characterization; source exposure is applied once, and analysis is refreshed
after spatial processing. Existing deterministic grain runs after ACES, in
linearized display RGB, with a fixed source identity and native crop origin.
No additional acutance/sharpening and no new grain algorithm.

The full finish is `authored:gold200-finish.v1`: strength .22, size .28, roughness
.40, chroma .08; bloom .006 at .08 mm virtual-frame sigma; halation effective
gain .0003 at .035 mm with return vector [1,.15,.03]. These are authored positive
readout controls. `target_pgi:44` is an internal generator setting, not a Kodak
measurement or conversion. The 36 mm virtual long edge is an appearance geometry,
not a claim about the source camera's sensor or film-base dimensions.

Assistant opened cheek/flower/lamp-edge crops and finish overviews. Native grain
is visible and fine; reduced previews correctly attenuate it. Tone/palette remain
recognizable; no broad red glow or detached lamp boundary was seen. Finish is
accepted for the offline Gold preset. Exact zero-grain identity, repeatability,
source/crop coordinates and full exposure/analysis ownership are also checked.

Reproduce additional sessions (always use new directory names):

```powershell
& $py tools/research_storage.py run --output test-outputs/gold-brackets-new --limit-mib 64 -- $py tools/gold200_reference.py --output test-outputs/gold-brackets-new --mode brackets --cases flower portrait night
& $py tools/research_storage.py run --output test-outputs/gold-finish-new --limit-mib 64 -- $py tools/gold200_reference.py --output test-outputs/gold-finish-new --mode finish --cases portrait flower night
```

This evidence is compact and regenerable: float proxies were pruned after review
image creation and native JSON losslessly archived. Early sessions did not retain
individual proxy hashes; their retained native archives and commands remain.
The final runner additionally records the exact removed proxy names/hashes/sizes
and archive path. Earlier crops must not be mistaken for available float maps.

## G4b: Command, Regression And Decision

`render-raw.ps1` and `tools/render_raw.py` accept `gold200`, pinned to the full
native `authored:gold200-full.v1` profile hash
`1904b6efb44d340eb3f5e24e4ed360fb27d346c441ce021d5636028deb6348b6`.
The finish is stored in the same versioned stock contract. A test checks the
qualification preset/contract equality; a changed native profile fails visibly.
No dependence on ephemeral research reports to select a look.

`-Exposure` retains its old input-placement meaning. `-FilmExposure` is separately
recorded creative exposure: both sum to one early exposure operation. Their sum
must remain within native [-16,+16] EV. `-ReadoutExposure` operates after the
character response but before ACES, not on encoded pixels. All controls reject
nonfinite/out-of-range values before the guard/producer is launched. Defaults
remain zero; old zero-readout commands retain the exact prior pixel path.

Clean, hash-verified exports were opened by the assistant:

| Export | Controls / observation |
| --- | --- |
| `user-exports/gold200-flower/render.png` | 1024 edge, placement +2; complete finish. Full flower reds/yellows, clearer water/sky and denser foliage. |
| `user-exports/gold200-portrait/render.png` | 640 edge, placement +1, film +1, readout -1; complete finish. Checks the new nonzero readout path and a space-containing RAW filename through the actual PowerShell launcher. Warm skin/makeup, fine texture. |
| `user-exports/gold200-unseen/render.png` | Sony `001.ARW`, 640 edge, placement +2; held out from Gold authoring. Skin, purple cardigan and forest look coherent without profile changes. |

The Sony holdout's pale pink near-white background patches are also visible in
the earlier `user-exports/k64-finished-unseen/render.png`. They are not newly
introduced by the Gold profile. Their precise residual highlight origin was not
re-investigated here: do not claim them as correct neutral whites or silently
whiten them. Shared highlight reliability remains an explicit limitation and a
separate follow-up, not a reason to tune Gold around this single source.

From PowerShell (see [command guide](render-raw.md) for CMD syntax):

```powershell
.\render-raw.ps1 '9503186366.rw2' gold200 -Exposure 2
.\render-raw.ps1 '9503186366.rw2' gold200 -Exposure 2 -FilmExposure 1 -ReadoutExposure -1 -Finish off
```

Default exports go to new `user-exports` folders; no overwrites or labels in the
photo. Technical processing is guarded and all temporary PFMs removed. App,
installer, saved edits and shipping Gold YAML remain unchanged. Existing custom
Portra/K64 selections and finish settings are unchanged.

Final regressions: **506 research tests, zero failures/errors/skips**, 120.76 s
(`test-outputs/gold200-final-regressions-20261129/report.json`). All **15 native
CTest suites pass**, 29.84 s; JUnit record in
`test-outputs/gold200-native-final-20261129/ctest.xml`. Eight Gold checks cover
protocol/bounds, independent stage replay and ablations, locality/EV, compression
ordering, exact black/identity, pinning, deterministic grain and mode/output
validation. Existing exposure/storage/halation/baseline/grain suites are included.
App-specific endpoint/bridge regression groups are not claimed as part of this
offline milestone.

Fresh K64 640-pixel and Portra 1024-pixel flower exports are **PNG byte-exact**
with `k64-deeper-flower` and `portra800-flower`, respectively. Both prior stock
contract objects also compare exactly against commit `1cd9456`, not merely their
labels. Extra guarded test exports are in `user-exports/gold-regression-*`.

The final numerical rerun at `test-outputs/gold200-numerical-final-20261129`
passes unchanged targets. Completion/integrity/manual-review record:
`test-outputs/gold200-completion-20261129/report.json`. Producer reports retain
`visual_review: pending` because they do not automate human judgment; the dated
completion record and this document supply that separate assistant review.

Final retained research aggregate is about **23.41 MiB / 1024 MiB**, with **19.18
GiB free**. Peak nominal and final-bracket sessions were 19.45 / 15.48 MiB within
their explicit 64 MiB budgets. All completed image sessions have zero remaining
PFMs; native archives/compact reports/comparisons remain. No RAW copies, new
dependencies/build trees, bulk C: artifacts or reference rebaselines.

**Decision: ACCEPT authored Gold v1 for the offline renderer and user visual
review.** Tone, color, exposure behavior and finish are implemented and tested;
do not label this an exact measured Gold reproduction. No endless tuning or
custom solver is scheduled without a specific reproducible appearance failure.

Next gate: user review of the clean exports, then broader skin/mixed-light/high-
chroma photographic coverage. Exact camera exposure calibration, native full-
resolution export, residual uncertain-highlight handling and desktop integration
remain shared engine tasks. No hidden histogram retuning, semantic tints,
reconstructed spectra or extra acutance are claimed as completed stock features.

## Follow-Up: Visible Warm Cast Check

2026-11-29, user requested a photograph demonstrating visible Gold warmth.
Selected `1549597643.nef` (silver/painted camper and neutral-looking ground) from
embedded previews, then used the actual technical RAW path at fixed +2 EV.
No profile, WB, exposure-placement policy or finish coefficients changed.
`test-outputs/gold-warm-camper-20261129` retains identity/tone/cast-off/full
overviews and crops; assistant opened the overview. Clean stock-finish export:
`user-exports/gold200-warm-cast-test/render.png` (640 edge).

The current cast is **not visibly strong** here. On the 512-edge, finish-off
comparison, maximum cast-on/off channel difference is 2 encoded 8-bit levels.
67,547 low-RGB-spread pixels (channel spread <15 levels, mean intensity 70..235)
have mean RGB change [+0.143,-0.030,-0.235] levels and mean absolute channel
change 0.136 levels. This mask is a diagnostic proxy, not a measured neutral card.
Palette/contrast changes are much more obvious than the neutral cast itself.

The earlier acceptance of safe/continuous cast behavior must not be read as
acceptance of visibly distinctive Gold warmth. This trial establishes a concrete
appearance-authoring gap: review a stronger, bounded exposure-dependent neutral
trajectory on multiple photos/neutral ramps, keeping hue/palette and WB separate.
Do not manufacture a successful example by choosing already-warm lighting or
adding a photo-specific yellow grade. No retuning is implemented in this trial.

## Proposed Revision: Warmth And Color Relationships

2026-11-29: user rejects the camper's color relationships as well as its absent
visible cast. Treat v1 as a tested baseline, **not an accepted final Gold look**.
This supersedes the earlier appearance-acceptance language; safety/numerical
results remain valid for exactly the v1 parameters that were tested.

### Root Cause And Evidence

The cast is too small for the requested authored appearance. The palette also
combines hue gain, nonlinear relative-chroma mapping and selective density.
Checking only individual gain coefficients understated the combined result.
On authored nominal samples at EV 0 and input Oklab C/L .16, the final cast-off
C/L multipliers are 1.502 at hue 30, 1.465 at 60, 1.504 at 90, 1.799 at 195,
1.865 at 240 and 1.770 at 255 degrees. These are **engine sample measurements**,
not measurements of the camper or of Gold film. Selective density also changes
C/L, so these are not simply the profile's saturation-slider values.

The actual camper already demonstrates the outcome: conspicuous clean blue/cyan
reinforcement with little neutral warmth. A stronger yellow cast alone would
leave that imbalance intact and could make the sky dirty or skin orange.
Existing evaluator controls can express a revision; no new solver is justified.

### Appearance Targets For Review

These are proposed authored targets for a warm Gold-inspired print/scan look,
not universal emulsion behavior or a recovery of scene surface reflectances.

| Family / feature | Revision direction | Guardrail |
| --- | --- | --- |
| Blue painted camper / sky | Rich, substantial blue and blue-cyan with separated shades; reduce excessive combined chroma growth and unconditional cyan displacement | Not electric/poster-like, but not steel-gray or desaturated merely to contrast with warmth |
| Red paint | Warm, full-bodied red/red-orange; retain dark-red body and lighter red distinctions | No fluorescent plateau, blanket orange rotation or conversion of all reds to brown |
| Sand / earth | Preserve its source hue while letting pale earth and sunlit low-chroma tones feel warm cream/beige; retain darker earth detail | The material is identified by the user, not inferred from RGB; no sand segmentation or beige replacement of genuinely white surfaces |
| Yellow / orange | Golden yellows and warm orange with clear hue distinctions and bright-to-dense transitions | Avoid double-counting hue-family chroma and neutral warmth |
| Skin | Warm peach/brown/pink undertones with form; test light skin and the Sony holdout | No face-specific recoloring or orange mask |
| Neutral locus | Noticeable warm middle/upper-middle response, weaker toward deep black and extreme highlights | Not a uniform yellow overlay, fabricated teal shadows, hard exposure thresholds or recolored clipped cores |
| Tone / depth | Preserve v1 tonal body initially; separate chroma growth from colored-surface density | Do not repeat the washed-out/bleach-bypass failure or crush colors to make them appear deep |

### Refreshed Source Review

- [Kodak E-7022, March 2022](https://kodakprofessional.com/sites/default/files/wysiwyg/E7022-1.pdf),
  rechecked 2026-11-29: supports saturated colorful results, fine grain and
  sharpness; does not specify a universal amber cast or digital hue coefficients.
- [Parallax's own Gold test](https://parallaxphotographic.coop/kodak-gold-200-film-review/):
  reports warm red/yellow emphasis, primary-color distinctions and good contrast
  in its sunny Olympus mju II/C-41 example. This is photographic observation,
  not a controlled comparison with this RAW or a source of numeric coefficients.
- [Lee Webb's own Gold review](https://www.myfavouritelens.com/kodak-gold-200-35mm-film-review/):
  reports warmth, bright but not overpowering colors, natural skin and useful
  contrast. Scan balancing is not qualified; do not treat that interpretation as
  invariant chemistry or import another emulator's computed chart numbers.

The article texts were reopened. Direct acquisition of their selected image
files returned HTTP 403 in
`test-outputs/gold-palette-reference-review-20261129`; no new visual review of
those images is claimed. The already opened Ikigai scans remain available as
qualitative exposure examples, not matched-color targets.

### Concrete Implementation Roadmap (Pending User Review)

1. Freeze v1 and its clean exports as controls. Define new, explicit neutral-
   locus and effective hue/chroma/depth targets in feature coordinates. Do not
   silently enlarge v1's .0035 cast bound and call the same test unchanged.
2. Create separately versioned cast-only, palette-only and combined candidates
   using the existing evaluator. Rebalance blue/cyan gain, compression, depth
   and hue displacement together; author warm reds/yellows/earth independently.
   Start with tone, WB, input placement, readout and finish fixed.
3. Evaluate neutral/colored exposure ramps, neighboring hues, low-chroma warmth,
   cast magnitude/rate and combined output under the pinned ACES view. Inspect
   actual cast displacement rather than merely confirming that it is bounded.
4. Review matched camper, flower, studio portrait, Sony forest portrait, lighthouse
   and night comparisons at fixed EV, plus explicit exposure/readout brackets.
   Reject dirty blues, orange skin, fluorescent reds, yellow whites, banding and
   muddy shadows. No per-photo coefficients or scene-median fitting.
5. Promote only after the combined appearance meets the reviewed targets across
   photos; rerun native/research suites, verify other stock hashes/outputs, then
   update the offline Gold pin and retain concise evidence. No new environment,
   app change or grain/optics retune is part of this color revision.

This entry is a research/proposal milestone, not an implemented v2 or a new render.

## V2 Implementation Targets (Approved Revision)

User approved the roadmap. V1 coefficients, old protocol and RAW recipes remain
unchanged. Add baseline / cast-only / palette-only / combined v2 controls with
identical v1 tone, WB, placement, readout and finishing. All new coefficients are
authored appearance choices; the existing evaluator is reused without a solver.

Targets declared before rendering: nominal input EV 0, C/L .16 cast-free palette
gain for hue 240 (blue) in 1.15..1.60; hues 30/90 (red/yellow) in 1.20..1.65.
Low-chroma warm gain at C/L .03/.08 no more than 1.30. Ordered compression, hue
wrap continuity and source locality remain required. Relative neutral cast norm
at EV 0 must be .012.. .025; below .003 at EV -5 and below .010 at +5. Maximum
cast norm .025 and rate .015/EV. V2 replaces neither v1's bounds nor its results:
the stronger bounds are a new approved appearance experiment, not a retroactive
pass for old tests. Compare the actual viewed neutral drift; at middle gray the
blue-channel change must be visible (2..15 encoded 8-bit levels), not just nonzero.
Retain the original neutral brightness windows and gray-slope targets. Inspect
cream/yellow whites, dirty blue, orange skin, dark color collapse and spatial
artifacts photographically; numerical acceptance is not appearance acceptance.

V2 local response is implemented as a separate `authored_gold200_v2` factory.
Native `--gold2-samples` uses `dfee.gold200-samples.v2` /
`dfee.gold200-controls.v2`; v1 CLI/schema and coefficients are unchanged. The
existing research runner adds `--revision 2` and first-class camper/forest cases,
without another decoder, dependency environment or separate batch framework.

`test-outputs/gold200-v2-numerical-final-20261129/numerical.json` passes the new
targets: cast norm maximum .019823, rate .007033/EV; gray encoded RGB displacement
[+3.061,-.425,-5.618] levels. Palette nominal C/L gains are red 1.416, yellow
1.401, blue 1.381; low-chroma warm maximum 1.198. Composite gray log-Y slope
1.38186 and all original brightness windows pass. Independent per-stage replay
error is below 1e-6; compression ordering, hue wrap, exact black, signed/HDR,
EV equivalence and content locality pass. All four ablations have bit-exact
identical pre-color toned samples, not just equal stored curve coefficients.

Twelve focused Gold tests pass, including four new v2 protocol/ablation/oracle/
actual-view checks. An initial runner syntax error was corrected before any
numerical evaluation; its failed guard record is retained, not a profile failure.
The first camper comparison's v1 baseline pixels are exactly equal to the
previous reviewed v1 panel. New profile hashes and photographic findings follow
after the cross-photo gate; the user command still selects v1 at this stage.

### Cross-Photo Review And Offline V2 Selection

`test-outputs/gold200-v2-photos-20261129` contains six fixed-placement RAW
comparisons: camper, flower, studio portrait, Sony forest portrait, lighthouse,
night. Panels are v1 baseline / new cast on v1 palette, then new palette with
v1 cast / combined v2. All six overviews were opened by the assistant, alongside
camper paint/ground, cheek and lamp-boundary crops. Profile objects match the
synthetic evaluator, and nine sampled pixels per output are checked against
isolated native evaluation. No per-photo parameter changes or WB adjustments.

Observed direction: less electric blue/cyan reinforcement, warmer neutral-looking
ground and more coherent warm reds/earth; skin remains warm and detailed, purple
clothing remains purple. The combined candidate retains bright flower colors
without the earlier blue dominance. These are scoped subjective observations,
not proof of an exact Gold scan or an unqualified claim of perfect skin fidelity.
The Sony background's pre-existing uncertain pink highlights remain a separate
input/highlight limitation; no special whitening was added to hide them.

In the camper proxy, the new palette-only versus combined comparison isolates
the cast over the same palette. On 68,315 pixels selected by the same low-RGB-
spread diagnostic mask, mean RGB change is [+1.448,-.255,-2.750] encoded levels;
mean absolute channel change 1.484, versus .136 in the v1 trial. Full-frame max
channel change is 15. This measures visible additional warmth without claiming
the mask identifies sand or a calibrated gray card. Source hue remains relevant:
we did not replace the ground with a beige material color.

`test-outputs/gold200-v2-exposure-finish-20261129/brackets` contains camper,
portrait and night film EV -2..+3, with both fixed readout and explicit inverse-EV
compensation. Compensation is not a per-image brightness fit. Assistant opened
the compensated overviews: cast/color transitions are smooth; bright colors
become gentler at high exposure rather than abruptly changing hue. The `finish`
child contains paired base/finish portrait/night overviews and native crops.
Fine grain remains visible on cheek/lamp-edge crops without a new broad glow or
detached edge. Existing finish coefficients and algorithms are unchanged.

The offline `gold200` contract now selects `gold200-combined02`, full profile
`authored:gold200-combined.v2`, SHA-256
`78405689b44b8fbf940724eee556d79ada709b6327468fdf9296d32e066c625b`.
Tone curve, input characterization, clipping policy, placement/readout defaults,
grain/bloom/halation and prior stock contracts remain unchanged. V1 coefficients,
recipes, schema and exports remain frozen controls; only the offline Gold
selection advances. Desktop/shipping Gold YAML is not changed.

Decision: **retain combined v2 as the offline candidate for user visual review**.
This is a demonstrable cast/palette correction, not a declaration that the film
look is now universally perfect. Review the actual clean photos; further changes
need a concrete appearance failure rather than another generic saturation pass.
