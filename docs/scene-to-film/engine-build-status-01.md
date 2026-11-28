# Engine Build Status And Completion Gates

Date: 2026-11-27. Scope: the **new scene-referred character engine**, not the
legacy shipping renderer and not the separate optical/material comparator.

## Product Goal

Latest K64 follow-up: [shoulder comparison 27](implementation-27.md) retains mild
as an offline comparison control after six-photo review, not a replacement default.
The brightness/color tradeoff and original target misses are explicit. Every
[color-family completion row](kodachrome64-family-coverage-01.md) remains partial;
family-specific palette qualification is next, not texture as a substitute.

Produce convincing, attractive, stock-distinctive film photographs. We model
observable effects with practical image transforms; we are not required to
simulate chemistry, recover spectra or implement a negative/paper laboratory.
Manufacturer information, reference photographs and authored judgments all have
a place, with honest labels. Missing physical calibration does not block an
authored look. It does block claims that the look is a measured film simulation.

The earlier omission of a strong, explicitly designed tonal foundation was a
planning error. Tone curves, toe, shoulder/roll-off, black behavior, color depth
and acutance are first-class completion criteria, not optional finishing touches.
Neither working hue shifts nor numerical safety alone constitutes a finished film
look. This checklist must be reviewed before claiming that the engine is complete.

## Where We Are

2026-11-29 [acutance implementation 32](implementation-32.md) delivers the approved
offline Gaussian/guided comparison, 96 synthetic checks and four reviewed RAWs
with native crops. Guided filtering is retained as a restrained offline candidate,
not calibrated K64 MTF or app/default behavior. The isolated contrib dependency
does not change shipping links. Authored halo tiles match; source-first versus
output-scale differences remain measurable. Full-RAW sampling/assembly, native
fabric/bokeh and app qualification remain open. No old sharpening is promoted.

2026-11-29 [bounded response 31](implementation-31.md) tests shadow/upper tone
changes with the v2 palette fixed, including four RAWs and matched exposure
brackets. Black/gray and exact v2 controls are retained. Bright-color/shadow
benefits are modest; the combined candidate is dimmer in upper tones and misses
an additional original target. Hold replacement, retain comparison. Acutance is
the next major feature proposal; this is not a completed K64 or app promotion.

2026-11-29 [unseen RAW review 30](implementation-30.md): five new photographs
render with frozen K64 v2, with no-film/same-tone old-palette comparisons and
450 passing research tests. A sixth Sony RX10 V file needs its installed
technical camera profile; no substitute or new camera conversion was introduced.
Holdout appearance supports retaining v2 for review, not completed stock fidelity
or app integration. Remaining skin/bright-color/family and acutance gates stand.

2026-11-29: [coordinated K64 palette 29](implementation-29.md) adds the v2
authored candidate on the existing body/mild tone. All six RAWs use identical
parameters with early film exposure brackets; 505 checks, 444 research tests and
fourteen native suites pass. Retain for review, not app/default promotion.
Final-view yellow/highlight richness and broader skin/family qualification remain
open. Tone target misses remain explicit, and acutance is still separate work.

Latest K64 contrast work: [28](implementation-28.md) measures seven tonal regions
and eleven family-coordinate trajectories, then compares four native tone controls
on six RAWs at useful overview scale. Central body contrast increases at identical
gray placement; original target misses remain explicit. Retain body/body-mild
as candidates, not final stock/app defaults. Actual family-specific palette
refinement, finalist exposure brackets and separate acutance remain open.

We have a functioning offline RAW-to-film-look prototype with corrected camera
color, bound image analysis, local color behavior and an authored tonal foundation.
It renders real photographs. We are in **composite look development and validation**,
not merely building an input decoder, but also not at a production-ready engine.
The local Portra-inspired look is now frozen after the user-accepted tone trial
and the [holdout/exposure pass](implementation-20.md): nine distinct successful
RAWs across the two sets, not universal stock or camera qualification.
The desktop still uses the old rendering path. Work in one path does not qualify
the other automatically.

2026-11-28: [Kodachrome tone 24](implementation-24.md) adds a fresh, independent
authored reversal-appearance tonal candidate. Neutral targets and three-photo
tone-only checks pass; color/texture and final stock acceptance are not delivered
by this step. All 398 research tests and fourteen native suites pass. Next is its
own color profiling, not copying Portra or claiming measured K-14 sensitometry.
The [K64 character guide](kodachrome64-color-character-guide.md) and
[color design](kodachrome64-color-design-v1.md) specify that work in detail.
[Implementation 25](implementation-25.md) subsequently delivers the local color
candidate: independent palette/depth/compression with unchanged tone, 506 response
checks and six-photo/exposure review. All 409 research tests and fourteen native
suites pass. Retain for appearance review; final K64 texture/acutance, bright-color
roll-off acceptance, film balance, parity and app delivery remain open.
The subsequent [highlight audit 26](implementation-26.md) confirms a contributing
composite upper-tone/view mechanism, not a camera-color failure or universal
desaturation bug. No coefficient changes yet; bounded shoulder alternatives need
explicit brightness/color and authored-target review. All 416 research tests and
fourteen native suites pass after the additional tracing/diagnostic coverage.

Definitions: implemented means callable code; qualified means scoped numerical
and data-boundary tests; visually accepted means reviewed photographs; integrated
means actually used by the new end-to-end path. These are separate states.

| Visible responsibility | Current new-path state | Completion gap |
| --- | --- | --- |
| RAW decode, WB and camera color | Full Bayer/X-Trans research path; explicit inverse matrix/Bradford selected and seven-camera checked | More cameras/lighting; Canon sRAW/rendered input unqualified; OM-5 Mark II lacks an installed technical DCP |
| Input quality and clipped whites | Explicit plateau/opposed treatment, signed/HDR retention, capture warnings | Valid near-white colors and clipped boundary behavior remain risks; no aligned per-channel reliability map |
| Image analysis | Immutable, source/geometry/revision-bound tonal/color/spatial bundle | Spatial descriptors are proxy-dependent; not a guarantee of capture fidelity or semantic understanding |
| Actual feature consumption | Local exposure, fixed zones, hue/reliability, chroma and lightness feed color response | Global occupancy/tonal summaries and spatial estimates are not secretly consumed; optional assistance needs a specific demonstrated use |
| Midtone contrast and tonal body | Monotone PCHIP scene-EV response; standard v2 retained; finished-tone candidate qualified and five-RAW reviewed as next offline foundation | Final stock-specific composite appearance and wider exposure/color review remain open |
| Toe and black behavior | Explicit low-exposure knots, continuous derivatives, exact black, tested tails | Finished stock black character and shadow separation need photographic targets; no dedicated authored black-floor control |
| Shoulder and highlight roll-off | Upper scene-look knots plus the sole ACES view's display shoulder | Composite roll-off and highlight chroma must be authored/reviewed as a whole; ACES alone is not a stock-specific film shoulder |
| Saturation, hue and palette | Exposure-zone blending, periodic hue shifts/selective gains and near-neutral reliability; current authored look frozen after holdout/exposure review | Broader skin/mixed-light and stock accuracy remain open; other stocks lack equivalent practical profiles |
| Color compression and depth | Shaped relative-chroma curves/compression plus hue-selective held-chroma lightness | Need acceptance of deep-color separation, compression and tonal interaction; avoiding both flatness and oversaturation |
| Casts/crossover | Small separately owned exposure-dependent neutral-axis casts | Broader mixed-light/neutral/off-neutral appearance review; no universal teal/orange rule |
| Film illumination character | Camera WB context exists | Explicit daylight/tungsten film-balance behavior and user WB interaction not implemented as a distinct character model; metadata cannot recover an illuminant spectrum |
| Finished readout | Explicit late EV, identity creative grade, pinned ACES 2.0 SDR viewing | Accepted output brightness/contrast/color-depth treatment; alternate print/scan-style creative readout only if needed |
| Acutance/microcontrast/softness | No dedicated spatial character stage in these renders | Essential visible-look gap: stock-dependent detail response with skin/noise/halo and scale tests; not necessarily a global clarity slider |
| Grain | Existing generator reused by an isolated authored post-view readout adapter; off/crop/determinism/domain tests and flower/skin/night review completed | Not emulsion-exposure grain; source-noise handling, arbitrary zoom and full-resolution nonlinear preview/export equivalence remain open; no app migration |
| Halation and bloom | Isolated pre-character native stage, EV once/fresh analysis; four subjects/native lamp boundary and scoped combined grain review completed | Authored Y-only return lacks spectral selectivity; strong/stock-specific settings and aperture boundaries remain open; no app promotion or red-object selection |
| Negative/reversal/monochrome stock families | Portra practical prototype; independent K64 tone/color candidate with scoped atlas/photo checks; separate older E100/material experiments | Final K64 composite/texture acceptance and monochrome interpretation remain open; no measured reversal calibration |
| Exposure/control behavior | Input placement, film EV and late readout EV separated | Practical exposure workflow and camera consistency; broader exposure sweeps, WB/control composition and no hidden brightness matching |
| Preview, export and performance | Geometry/provenance and some sampling differences measured | Native-resolution/crop/zoom/export parity, tile/spatial boundaries, caching/cancellation, memory/time budgets and acceleration after appearance stabilizes |
| App, persistence and delivery | Not migrated | Versioned new-path dispatch, controls/preset schema, old-edit compatibility, error fallback, installer/round-trip and interactive testing |

Sources of current implementation truth: `cpp_engine/src/film_character.cpp`,
`include/dfee/film_character.hpp`, `scene_analysis.hpp`, `research_character_profiles.hpp`,
`tools/character_exposure.py` and the native runner. In particular the character
report lists global/spatial/reliability summaries under `unconsumed_capabilities`.
That is intentional scope, not proof that every feature in the analysis cloud
already improves the image.

## What Was Underweighted

1. **The composite tone/color/view response.** Authoring a hue palette cannot fix
   incorrect camera color, weak tonal body or color lost in viewing. These need
   stage measurements and photographic ablations, not more blanket saturation.
2. **Finished tonal identity.** A safe generic curve is an engine capability;
   stock-specific toe, midtone slope, shadow depth and highlight fall-off are
   still look-development work. Unit-slope scene tails are not film saturation.
3. **Spatial character.** Acutance and natural texture are important to the film
   impression. They were deferred, not delivered by color transforms or by grain.
4. **Illumination and different film families.** A single Portra candidate is not
   a generic solution for tungsten CineStill, reversal film or monochrome.
5. **End-to-end delivery.** A pleasing reduced offline PNG is not evidence of
   interactive preview/export equivalence or saved-edit compatibility.

These are concrete open items, not a request to restart the entire engine. Current
local controls can express useful looks; we should first establish which visible
effects actually require new capabilities instead of adding modules speculatively.

## Next Decision Sequence

1. **Completed:** bounded depth/readout comparison, explicit finished-tone targets,
   native candidate and holdout/exposure review. Retain these decisions and the
   frozen local look; do not restart the flower/color-tuning loop.
2. **In progress:** spatial assembly. Grain has its isolated readout adapter in
   [implementation 21](implementation-21.md). Halation/bloom are implemented and
   separately reviewed in [22](implementation-22.md) and its
   [findings](spatial-findings-22.md). Scoped composition with grain is checked in
   [23](implementation-23.md); strong settings and final parity remain open.
   Do not transplant signed/HDR-unsafe legacy wrappers. Acutance/softness remains
   its own open stage; no chemical/spectral solver is a prerequisite.
3. User-selected next stock after grain/halation/bloom: **Kodachrome 64**, with its
   own reversal response. Broaden skin/mixed-light coverage and use that different
   stock family to expose shared-engine gaps before attempting all 33 profiles.
   Its [source/profile audit and roadmap](kodachrome64-review-01.md) are ready for
   review; no new Kodachrome candidate or shipping change has been implemented.
4. Validate full-resolution/preview/control behavior and cost; only then propose
   native app integration, persistence/versioning and packaging.

Physical spectral reconstruction, detailed dye chemistry and adjacency chemistry
are not completion gates for this product. Neither are automatic scene recognition
or use of every statistic. Observable quality, useful controls, stability and
stock distinction are the gates. Maintain a fixed-profile mode whose identical
local inputs receive identical treatment, with optional adaptive assistance only
when explicit, bounded and separately tested.

## Test And Evidence Record

The latest combined/results record is [23](implementation-23.md); isolated spatial
results are [22](implementation-22.md) and its
[findings](spatial-findings-22.md); the grain record is [21](implementation-21.md);
[implementation 20](implementation-20.md) records local-look holdouts;
[implementation 19](implementation-19.md) records the accepted tone trial;
[implementation 18](implementation-18.md) records broader delivery/test limitations.
Keep numerical passes distinct from photographic judgments and from interactive
desktop testing. Do not carry forward an older test count as a new run.
