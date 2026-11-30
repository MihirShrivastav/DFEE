# Astia and Superia: independent stock checks

## Purpose

Evaluate the existing Astia 100F reversal profile and Superia X-TRA 400
color-negative profile independently, using the same renderer and analysis
handoff. **Do not transfer a look, settings, or visual target between stocks.**
The shared contract describes image information consistently; each profile owns
its own response. Existing desktop v2 analysis is only partially connected to the
richer research feature set. These renders are not a completed v2 migration.

## Astia findings

The research runner made temporary copies of the Astia profile and disabled
different groups without editing the shipping profile. A copied-profile control
reproduced the existing flower render byte for byte. Tests use the existing v2
analysis mode, the same RAW and defaults, with grain and halation requested off.

On the portrait and flower, disabling the early color-compression group had a
large visible effect on pink/red colors. This group changes multiple controls
at once, including setting saturation boost to neutral, and therefore does not
identify a single responsible coefficient. Disabling the later density stage
also noticeably lightened the images. Disabling both the shoulder and hue
crosstalk of the later compression stage had a smaller effect. Suppressing
highlight/shadow coupling had a small effect in these two images. The operations
interact, so these are not additive measurements or evidence for a fixed look.

As a first candidate, five early compression coefficients were halved while the
existing saturation boost, density, coupling and other values were retained.
The portrait and flower retain more color than the current profile but less than
the fully disabled group. This is a subjective observation, not a validated
Astia reproduction. Skin, white balance, difficult shadows and additional scenes
still need review; no shipping profile was changed.

Two independent visual reviewers compared the retained v2 images. The portrait
reviewer preferred current: the candidate adds warmth to skin and makes the
raspberry background more dominant; the current face can look pale. The flower
reviewer also narrowly preferred current: the candidate's red-orange flower is
more assertive, while olive foliage and dense shadows remain unresolved in both.
These are subjective assessments, not matched-film authentication. Decision:
do not promote the half-strength candidate. Investigate shadow/foliage and
skin/color separation separately rather than applying a blanket color change.

- Current portrait: `test-outputs/astia-isolate-portrait-20261130/v2/40_final.jpg`
- Half-strength portrait: `test-outputs/astia-half-portrait-1130/stages/v2/40_final.jpg`
- Current flower: `test-outputs/astia-isolate-flower-20261130/v2/40_final.jpg`
- Half-strength flower: `test-outputs/astia-half-flower-1130/stages/v2/40_final.jpg`

## Superia X-TRA 400 baseline

The existing `superia_400` profile names Superia 400 and its comments specify
X-TRA 400; this is the working interpretation, not a claim of a particular
emulsion generation. [Fujifilm's X-TRA 400 bulletin](https://asset.fujifilm.com/www/us/files/2025-06/8abba3dd9d004f44d1e9c7fdbdf5c520/films_superia-xtra400_datasheet_01.pdf)
describes a daylight ISO 400 color-negative film intended for print; an
[earlier bulletin](https://filmcolors.org/wp-content/uploads/2025/11/Fujicolor_Superia_X-tra400_AF3-144E_1.pdf)
describes a different construction. Do not assume generations have identical
responses. [Photographer sample images](https://carlosgrphoto.com/2018/07/07/fujifilm-fujicolor-superia-x-tra-400-review/)
are qualitative examples, influenced by light, exposure, processing and scans.

The existing v2-mode flower render has clear blues and warm petals; the portrait
has warm skin and deep clothing shadows. These are observations, not proof of
stock fidelity. The current profile has authored saturation boost 1.20, density
0.56, compression 0.52 and several color-dependent controls; none are measured
film data. Its characteristic curve and color behavior should be assessed on
their own merits, including skin, foliage, saturated colors, daylight and
difficult shadows. Grain and halation remain outside this analysis.

- Superia flower: `test-outputs/superia-baseline-flower-1130/v2/40_final.jpg`
- Superia portrait: `test-outputs/superia-baseline-portrait-1130/v2/40_final.jpg`

The temporary-profile control matched the flower baseline byte for byte. Turning
off density or the early color group independently changes its image, but the
tests do not justify copying any Astia value or making a Superia correction.
The next Superia gate is an independent photographic evaluation and a concrete
observed shortcoming, followed by a narrowly targeted candidate if needed.

### Superia-specific red test

The [manufacturer bulletin](https://asset.fujifilm.com/www/us/files/2025-06/8abba3dd9d004f44d1e9c7fdbdf5c520/films_superia-xtra400_datasheet_01.pdf)
describes balanced grays and skin; the linked photographer's scans show vivid
reds and report possible ruddy skin. Those images are not matched references.
As a diagnostic hypothesis, the temporary `superia_red_test` profile changes
only red/orange midtone compression from 0.30 to 0.18. This is a Superia-only
experiment, not transferred from Astia, not a shipped profile and not a new v2
feature. Using the current partial v2 integration, mean absolute JPEG difference
from the current Superia output is 3.947/255 on the portrait and 0.321/255 on
the flower. This is not a quality score. The greater portrait change highlights
the risk that a broad hue adjustment affects skin; verify under different light
and skin tones before considering a profile change. Color, tone and future
feature use still need stock-specific design and photographic review.

An independent portrait reviewer preferred the baseline: the test intensifies
the backdrop and pink fabric, with some added redness around cheeks and hands.
The reviewer saw no major change in tone or detail. This single-photo opinion
does not establish authentic Superia behavior. Decision: do not promote this
broad red adjustment; identify a more selective feature-backed response and
evaluate it on different skin tones, red objects and exposure levels first.

- Candidate portrait: `test-outputs/superia-redtest-portrait-1130/stages/v2/40_final.jpg`
- Candidate flower: `test-outputs/superia-redtest-flower-1130/stages/v2/40_final.jpg`

## Reproduction

Use the active build and guarded storage runner; `<output>` must be a new child
of `test-outputs`:

```powershell
& cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe tools/research_storage.py run --output <output> --limit-mib 20 -- cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_grain_structure_assay.exe --profile-isolate . <RAW> <output> <stock-id> <variant>
```

Variants: `control`, `density_off`, `compression_off` (shoulder and crosstalk),
`color_compression_off`, `color_compression_half`, and `coupling_off`. The
temporary YAML and stage JPEGs are research artifacts, not app profiles. The
half variant requires the five corresponding existing profile parameters.
`superia_red_test` is restricted to `superia_400`.

## Broader photographic check

Added three scenes to the original studio portrait and coastal flower: night
lamp/signs (`4592278954.raf`), sunlit reflective red car (`0905196799.nef`),
and a second portrait in hard light (`3183888274.arw`). Each stock was checked
against its own candidate at the same settings; no stock's look or coefficients
were transferred. Both use the current partial v2 integration. Outputs are
`test-outputs/breadth-<scene>-<stock>-<variant>-1130/stages/v2/40_final.jpg`,
where scene is `night`, `car`, or `portrait2`; stock and variant are `astia_100`
with `control` or `color_compression_half`, and `superia_400` with `control` or
`superia_red_test`. Grain and halation were requested off. The lamp core is
clipped/uncertain and cannot validate recovered highlight color or halation.

- Astia independent review: the candidate makes car paint and signals more
  vivid, risking overstatement; the second portrait has warmer skin and a more
  saturated shirt. Neither version clearly improves deep shadows. Together with
  the earlier studio portrait and flower review, hold this candidate.
- Superia independent review: the red test intensifies the car and shirt; bright
  red paint becomes less nuanced in places. In the second portrait skin change
  looks small; the earlier studio portrait showed some additional redness. Night
  signal change is subtle and the lamp core remains featureless. This is a
  scene-dependent tradeoff, not a validated improvement; hold the candidate.

These subjective JPEG reviews are not matched-film calibration, full-resolution
export qualification, exposure sweeps or proof of correctness. The set lacks
diverse darker skin tones, overcast/mixed illumination, an expanded natural-green
scene and controlled exposure brackets. Future changes must be checked across a
varied set including those gaps; no one photo or score is enough to approve a
profile. Render artifacts are regenerable under the research storage budget.

### User-selected additional RAWs

Rendered `P1011077.RW2` (person and flower garden), `P1031566.RW2` (illuminated
night ride), `1959333264.arw` (brick building and blue trim) and
`9344998941.rw2` (waterfront, bright building and deep foreground shadows).
Each has a v2-mode baseline and its own stock's candidate. Paths follow
`test-outputs/requested-<lowercase-stem>-<stock>-<variant>-1130/stages/v2/40_final.jpg`;
variants are the same as above. Grain and halation were requested off.

Independent Astia review preferred baseline for garden and ride: the candidate
intensified warm hair and foliage, and made bright colored ride lights harsher.
The building and waterfront differences were smaller; deep shadows remained in
both. Independent Superia review found its red test subtly warms the garden
subject and flowers, intensifies ride lights and makes brick warmer; waterfront
was nearly unchanged. The reviewer preferred baseline for garden and brick, with
no strong preference elsewhere. These are subjective view-scale JPEG reviews,
not matched-film tests. Keep both candidates on hold. The new scenes improve
coverage but do not replace exposure sweeps, diverse skin tones and export tests.

## Superia chroma-dependent candidate

The previous broad red test also warmed skin and brick. A new shared, opt-in
renderer option weakens existing red/orange compression progressively for
higher-OKLCh-chroma pixels, using a smooth transition. It is active only in
the existing exposure-referenced analysis mode and defaults to zero for every
profile. It uses the renderer's post-tone color, not the separate scene-analysis
research object's local hue/chroma data; it is not the full v2 migration or
semantic skin detection. A high-chroma skin pixel can still be affected.

The Superia-only research candidate sets `red_orange_chroma_protection` to
0.75 in a temporary profile. Thresholds 0.10 and 0.22 OKLCh chroma are authored
experiment values, not measured Superia properties. No shipped profile changed.
The control flower output remains byte-identical to the prior control.

Independent portrait and garden review: saturated pink fabric and background
become stronger; arms and hair look slightly warmer. Skin appears broadly
natural in these two images, not proof for other skin tones or lighting.
Independent car, flower and night review: red paint and petals gain color, but
bright car paint and intense red-orange lights risk losing color nuance. The
reviewer did not measure clipping. This is a selective tool, not yet an approved
Superia look; evaluate exposure, additional skin tones and full-resolution exports,
and address the bright-color tradeoff before considering promotion.

Candidate previews: `test-outputs/superia-chroma-v2-<scene>-1130/stages/v2/40_final.jpg`,
where scene is `flower`, `portrait`, `garden`, `car` or `night`. The control
paths are listed in prior sections. Test variants are temporary and use the
existing profile, not a separate Superia v2 stock or a physical simulation.

## Superia Promotion Decision: Hold

The candidate is **not approved for the Superia default**, and the stock must
not be described as fully migrated to v2. Current v2-mode rendering uses the
existing exposure-zone behavior and post-tone chroma option, not the complete
scene-analysis research features. A zero-default field and a temporary candidate
do not constitute a finished stock migration.

Follow-up checked film exposure -1 and +1 EV on the pink portrait, garden and
red car, in addition to the previous zero-EV examples. Each was paired with the
unchanged Superia control. Independent portrait review saw warmer/oranger skin
at -1 and 0 EV. At +1, both control and candidate showed obvious skin-highlight
loss; the review cannot attribute that pre-existing problem to the candidate.
Another reviewer saw stronger red on the car at both exposures and less apparent
variation in the candidate's bright paint at +1. A fixed JPEG crop of that car
had 0.10% red values >=250 for the control and 0.11% for the candidate; this is
an encoded-proxy observation, not proof of sensor clipping or perceptual detail.
The garden gained color and some warmth, including hair and skin. The candidate
has no established matched-film accuracy and its global chroma threshold is not
a reliable skin or material classifier.

An additional full-CFA portrait (`DAO_5332.nef`) was checked with control and
candidate; it is another fair-skinned subject, so diverse skin-tone coverage is
still missing. Results are not a claim about darker complexions. Outputs are
`test-outputs/superia-evcheck-<portrait|garden|car>-<minus1|plus1>-<control|superia_chroma_test>-1130/stages/v2/40_final.jpg`
and `test-outputs/superia-newportrait-<control|candidate>-1130/stages/v2/40_final.jpg`.
These are 1024-long-edge previews with grain and halation requested off.

The full-resolution control export (`5184x3888` JPEG) completed, and its
area-reduced image differed from the 1024x768 preview by mean 2.314 and 95th
percentile 5 encoded channel levels. This includes decoding, sampling and JPEG
differences, not a strict parity guarantee. The candidate export was rejected by
the native memory safeguard: estimated 1.2 GB peak versus a 396 MB safe budget
while the system reported low memory. No safeguard was bypassed. Thus candidate
preview/export behavior and full-resolution color detail remain unverified.

Next gate: trace the +1 EV highlight loss in the unchanged control through the
input, placement, tone and output stages; do not blame or compensate with the
red option. Compare candidate/control exports when memory permits, and evaluate
different complexions and illuminants. Revise the red response only after stating
the specific failure and verifying its cause. No stock defaults or saved edits
were changed. Existing saved edits will change only when an approved migration
is released and its compatibility impact is documented.

## Source-aware V2 Feature Trial

On user request, the experimental shared renderer now consumes the same local
relative-chroma and hue-reliability definitions as research scene analysis,
adapted explicitly to the desktop's developed linear-sRGB input. This is not a
technical scene-linear ProPhoto input or recovered source spectrum. The color
stage still uses its existing post-tone hue, and fixed exposure zones remain the
exposure input. Two proxy maps are computed only for profiles that explicitly
request the new option; invalid/missing source input is rejected. Preview uses
its input proxy; export uses its working analysis proxy and includes extra proxy
memory in the export estimate. Unknown highlight reliability is not invented.

The common `red_source_chroma_protection` option is off by default. The temporary
Superia candidate sets it to 0.75, with authored relative-chroma thresholds 0.15
and 0.45. This is an experiment in controlling the existing stock response, not
measured Superia chemistry, semantic skin protection or the full v2 contract.
No shipping profile changed. The unchanged Superia flower control was byte
identical to its earlier baseline. Core, scene input, scene linear and analysis
tests passed, including neutral and missing-input checks.

Candidate previews for portrait, garden, flower, car and night are under
`test-outputs/superia-source-v2-<scene>-1130/stages/v2/40_final.jpg`. Portrait
and car also have `-minus1` and `-plus1` paths, paired with the earlier unchanged
Superia exposure controls. Independent reviewers found the new candidate close
to the previous one in portrait: reds remain strong and skin still slightly
warms. On car and night, red/orange colors are stronger but car paint can look
more uniform. The +1 portrait remains visibly blown in both control and candidate;
this trial does not fix or establish the cause of that existing problem.

The full-resolution candidate JPEG export (5184x3888) completed. Area-reduced
export versus 1024x768 preview differed by mean 2.312 and p95 5 encoded levels;
the earlier unchanged control was 2.314 and 5. These are sampling/JPEG-affected
comparisons, not proof of native pixel parity or visual equivalence. Diverse skin
tones, mixed light, more cameras and independently matched film examples remain
open. Decision: retain the common feature path as opt-in research, but do not
promote the candidate or call the whole Superia stock v2-complete. Richer input
features alone have not demonstrated a fix for the skin or paint tradeoff.
