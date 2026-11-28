# K64 Color-Family Coverage And Completion Gate

Date: 2026-11-28. Branch: `scene-analysis-v2`.
Status: implementation audit and refinement roadmap, not stock acceptance.

The [character guide](kodachrome64-color-character-guide.md#color-families) is
the appearance specification. Its family descriptions are authored targets,
not measured historical responses. Every family must be accounted for; a nice
red car or a passing atlas does not qualify the whole stock. The same coverage
discipline applies when authoring other stocks, using their own specifications.

## Audit Basis

Checked the actual native builder in
`cpp_engine/include/dfee/research_kodachrome64.hpp`, the effective-operator checks
in `tools/kodachrome64_color_reference.py`, the first-pass design and recorded
photographic findings in [25](implementation-25.md) and [26](implementation-26.md).
No new rendering, historical measurements or regression execution in this audit.

The implementation has twelve smoothly blended hue nodes, three fixed exposure
groups, selective lightness and one shared radial chroma curve per group. That
is useful control coverage, not evidence of independent compression behavior
for each family. Raw node amplitudes are not effective full-operator responses.
Tone and the final view can weaken an otherwise richer material response.

## Family Ledger

[Response review 31](implementation-31.md) isolates tone/view interaction with
all v2 color controls fixed. Four matched photographic exposure brackets show
modest changes; material hue/C-L isolation passes, but upper brightness tradeoffs
and an extra old target miss prevent automatic promotion. Near-white source
detail/color is not reconstructed. All rows below remain partial; acutance work
cannot substitute for missing family qualification.

[Unseen RAW review 30](implementation-30.md) adds five successful fixed-profile
holdouts: green sports kit/white uniforms, blue/rust paint, sunlit fair skin/red
shirt, red/yellow architecture/sky, and blue van/foliage. Strong painted yellow
is visibly retained; this does not close bright/near-neutral yellow. Automatic
128-pixel review crops are reduced from larger regions, not native-scale or
semantic qualification. Missing diverse skin, purple/pink and dedicated earth/
wood coverage remains. Sony RX10 V was not rendered due to absent technical DCP.

2026-11-29 follow-up: [29](implementation-29.md) implements coordinated v2
hue/chroma/depth controls and records effective family trajectories plus six-photo
-1/0/+1 EV review. Red/cool-color body improves at nominal exposure; weak warm
restraint is explicit. The sampled yellow gains material chroma but not displayed
chroma. Skin warmth and missing purple/pink/earth/diverse-skin coverage remain
open. This evidence advances control coverage; it does not close any row below.

All rows remain **partial / not appearance-qualified**. Existing numerical checks
establish bounded authored behavior; the remaining evidence below is required
before claiming that the corresponding guide description is captured.

| Family | Present control / evidence | Missing qualification and required review |
| --- | --- | --- |
| Reds | Moderate-color gain, selective depth, bounded hue change; red car and flower reviewed | Scarlet/crimson/brick/lipstick separation across exposure; dark folds versus burgundy mud; bright reds without salmon wash or channel plateaus |
| Oranges | Restrained low-chroma warm targets and richer moderate-color targets | Peach/copper/terracotta separation; orange clothing remains rich alongside restrained skin; no broad protection notch or red-to-orange collapse |
| Yellows / gold | Yellow target windows and petal evidence; stage audit identifies upper-tone lift | Clean yellow versus cream/gold/dry grass through exposure; distinguish nearly neutral reflections from lost material color; reject brown shadows and beige neutrals |
| Yellow-greens / greens | Bounded hue organization, depth and shared chroma curve; foliage seen | Fresh leaves, dark foliage, dry vegetation and green paint remain distinct; retain sunlit variation without olive blanket, teal trees or crushed texture |
| Cyans | Moderate-color expansion and depth; boat/water and chrome robustness checks | Pale cyan/turquoise/blue separation at increasing chroma and exposure; inspect colored reflection versus neutral chrome, not universal teal conversion |
| Blues | Restrained cyan-side hue direction and selective depth; sky/water reviewed | Pale atmospheric sky through deep blue cloth; retain blue/cyan and blue/violet spacing without gray, cobalt or near-black collapse |
| Violets / purples | Circular continuity and bounded hue/gain targets | Dedicated valid blue-violet/purple/red-purple material coverage; ensure broad blue rotation does not damage violet; capture-error purple remains separately owned |
| Magentas / pinks | Bounded gain/hue targets and wrap checks | Pale rose, saturated fabric and deep magenta through exposure; preserve red/magenta distinctions and fabric gradation. The unsupported pink Canon sRAW does not qualify this row |
| Browns / earth / wood | Warm hue/depth controls operate at lower lightness | Dedicated low-lightness warm sweeps and wood/earth/leather examples; demonstrate separation without sepia neutrals, warm-shadow crushing or loss of darker skin |
| Skin | Low-chroma warm restraint; one supported portrait and actual skin stage tracing | Diverse fair/tan/darker skin, undertones, lips, diffuse versus specular planes; resolve bleached bright skin without suppressing other warm materials |
| Whites / grays / blacks / chrome | Zero added cast, exact-black and incremental-neutral checks; lamp/chrome evidence | Photographic near-neutral colored reflections, cloud/cloth separation and deep neutral texture; no whitening of valid color, tinted dark rims or neutral-axis drift across the full exposure range |

Brown and skin are overlapping photographic descriptions, not extra hue bins.
Identical qualified local coordinates must receive identical treatment, whatever
the object. No semantic immunity, red-object promotion or object-specific fix.

## What Counts As Captured

Each ledger row needs an explicit result for:

1. **Hue trajectory:** effective hue movement and neighboring-color separation
   across exposure and chroma, including wrap and family boundaries.
2. **Richness and compression:** actual C, L and C/L separately; low-chroma
   restraint, moderate-color body, and positive but reduced extreme-color growth.
   Check both within-family and cross-family pairs. Compression must not mean
   indiscriminate desaturation or identical neighboring colors.
3. **Depth and tonal continuity:** dark material detail, middle body and bright
   material retention, distinguished from legitimate near-white reflections.
4. **Composite appearance:** inspect the material output and the fixed display
   output separately, with fixed placement and -1/0/+1 creative film EV.
5. **Evidence and decision:** link the numerical result and inspected photograph
   or reference, record failures and an accept/revise/hold judgment. Where real
   material coverage is absent, retain that gap instead of inventing a pass.

The original first-pass numerical windows remain unchanged. They are safety and
authoring checks, not a substitute for these appearance decisions or a calibrated
K64 measurement. No historical hue direction becomes established fact merely
because it is written in our guide.

## Next Work In Order

Progress: [28](implementation-28.md) adds whole-response contrast and four-arm
body controls, plus scene/display Y/L/C/C-L and exposure/neighbor diagnostics for
all eleven family rows. The palette is still frozen; coordinate coverage is not
photographic stock acceptance. Family-specific coefficient refinement is next.

Progress: [27](implementation-27.md) delivers the original/mild/firm upper-tone
comparison on six RAWs. Mild remains a comparison control, not an accepted new
foundation; original upper-target misses are explicit. The improvement is modest.
No family row is closed by this experiment; the remaining family-specific work
below is still required.

1. Review the bounded upper-tone alternatives proposed in [26](implementation-26.md)
   with palette/view fixed. Resolve the bright-color balance across the corpus,
   not by saturation compensation or a flower-specific correction. Any changed
   upper-neutral targets require explicit review, not silent rebaselining.
2. Evaluate all ledger families using existing swatch machinery: exposure/chroma
   sweeps, adjacent pairs and low-lightness warm controls. Keep photographic
   family names separate from measured Oklab coordinates. Record where the
   current broad hue kernel/shared compression curve cannot meet distinct goals.
3. Refine stock parameters against those results and provenance-qualified visual
   references. Prefer the existing controls; an engine limitation requires its
   own researched options and review, not an unapproved custom solver.
4. Expand photographic coverage of missing materials and skin where supported
   sources are available. Do not request the already-present sRAW as though it
   were missing or silently substitute another input pipeline.
5. Review this ledger explicitly before calling local K64 color complete. Keep
   acutance, illumination response and texture gaps separately visible: grain,
   halation or sharpening cannot close a failed color-family row.

This is a review roadmap, not approval of new algorithms, numerical targets,
stock coefficients or app promotion. No runtime, saved-edit or default changes;
no new dependencies or research artifacts. Existing startup commands remain in
[25](implementation-25.md) and [26](implementation-26.md). Check storage headroom
before any future guarded producer.
