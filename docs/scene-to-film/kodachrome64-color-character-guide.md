# Kodachrome 64: Color Character And Emulation Guide

Date: 2026-11-28. Branch: `scene-analysis-v2`.
Companions: [source/profile audit](kodachrome64-review-01.md),
[implemented tone foundation](implementation-24.md),
[color-authoring design](kodachrome64-color-design-v1.md).
Status: photographic interpretation and authored appearance specification;
not a measured stock calibration or an implemented color profile.

Implementation follow-up: [25](implementation-25.md) now implements the bounded
local color candidate and records actual numerical/photo results. This guide
remains the appearance specification, not proof of historical stock calibration.

[Coordinated palette follow-up 29](implementation-29.md) now evaluates v2 on six
RAWs with fixed tone and exposure brackets. Moderate-color richness improves;
displayed yellow/highlights and wider skin qualification remain open. Neither
this guide nor that authored candidate establishes measured K64 fidelity.

## The Intended Character

Our target is a fresh, normally processed, late-generation K-14 Kodachrome 64
daylight transparency interpreted through a declared digital readout. The useful
shorthand is **dense, lucid color, firm tonal structure, convincing warm materials,
and distinct cool colors with fine visible detail**. Not faded travel nostalgia,
uniform orange warmth, a cyan shadow overlay, or maximum saturation everywhere.

An important distinction: dense color need not be dark overall. A bright face,
rich red cloth and deep blue background can coexist. Strong tonal separation
must not turn skin into leather, and colorful subject matter must not make pale
stone, clouds or gray cloth acquire the same saturation. This guide specifies
the appearance we intend to author; it does not claim every K64 slide has it.

The contract lives in its own exposure/hue/chroma/lightness space. We do not
define it as Portra with extra contrast, Velvia with less saturation, or a
negative preset with a reversal switch. Other films can be review controls,
not the definition of any parameter.

## Evidence And Limits

| Label | Meaning |
| --- | --- |
| Manufacturer-described | Product/process or measurement conditions stated by Kodak |
| Measured here | Our implementation/output measurements, not historical film measurements |
| Derived | Consequence of a declared model or coordinate system |
| Observed reference | What was actually visible in a specific reproduction |
| Authored | A desired photographic behavior we choose and must evaluate |
| Unknown | No qualified evidence or measurement currently available |

**Manufacturer-described:** Kodak E-88 identifies KR as daylight/flash K-14
reversal film, intended for transparency viewing; it emphasizes fine grain,
sharpness and natural subtle color. It also discusses scanning adjustments.
Its K64 charts specify exposure/process/densitometry conditions, not an RGB look.
[K88](https://125px.com/docs/film/kodak/e88-2009_06.pdf)

**Manufacturer-described:** E-55 separately identifies professional PKR. Its
representative K64 chart IDs match E-88; the two publications are not independent
color measurements. Their data do not specify every roll or a digital saturation
setting. [K55](https://125px.com/docs/film/kodak/e55-2009_06.pdf)

**Unknown:** a qualified per-hue/per-exposure color map, matched scene/slide pairs,
scanner spectral characterization, calibrated camera-to-film exposure scale,
and product-generation-specific scattering kernels. The published dye curves
are not a ready-made display LUT. No historical density plot was numerically
digitized in the delivered tone trial.

The per-color sections below are **authored photographic targets**, not implied
manufacturer claims. They are deliberately detailed so a pleasing but wrong
implementation can be rejected. We do not claim personal shooting experience.

### Reference Photo Actually Inspected

The user-provided `0005_A.aDil_The-Kodachrome-Project.jpg` was opened again for
this guide without altering it. Observed: strong red cloth retains dark folds;
skin is warm and textured; cyan-blue embroidery and metal reflections remain
distinct; beard and background contain very deep values. The reproduction also
has pronounced texture and contrast. These observations explain an appearance
direction, not the film's isolated response.

Its filename is not verified film/process/exposure/scanner provenance. We have
no matched scene reference, and should not reproduce its face color, noise,
sharpening or cyan rail across unrelated scenes. It covers neither foliage nor
sky nor diverse skin/lighting sufficiently to qualify those targets.

The historical first-party McCurry gallery URL and The Kodachrome Project home
page were sought but were not accessible through the research tool on this date.
They are leads, not inspected evidence. Search snippets, third-party presets and
AI-generated film examples were not substituted for measured or reviewed photos.
Broader first-party photographic coverage remains an evidence gap, not a reason
to postpone explicitly labeled creative authoring.

## Appearance And Processing Ownership

```text
Historical photograph:
illumination / scene / lens / filters / exposure
  -> K64 and K-14 processing
  -> positive transparency
  -> projector / light box OR scan / balance / print
  -> reproduction and viewing

Our practical approximation:
technical camera decode / reliability handling / WB / characterization
  -> signed scene-linear input and source-bound analysis
  -> explicit input placement and creative film exposure
  -> authored tonal foundation
  -> hue / chroma / color-depth response using pre-tone local features
  -> explicit readout brightness
  -> sole pinned ACES display view
```

Optional pre-character halation/bloom and post-view grain have separate ownership.
They are off during local color profiling. A grainy, blurred or glowing preview
must not disguise weak palette or tone. Camera characterization is not film
character, and the ACES output rendering is not K-14 chemistry.

Our initial reproduction assumes the already white-balanced technical input.
It does not simulate unfiltered daylight film under tungsten. Adding guessed
warmth to every K64 render would combine two different contracts silently.

## Tone, Contrast And Reversal Behavior

The [whole-response refinement roadmap](kodachrome64-tone-palette-review-02.md)
requires regional composite contrast and colored-step separation, not only a
gray slope or an upper-knot adjustment. The original first-pass tone targets
remain intact; revised tonal-body parameters await review of that batch.

### Black And Shadow Body

**Authored goal:** a convincing dark endpoint with gradation above it. Black
fabric, dark blue paint and shadowed skin should not become the same black patch.
Do not add a gray pedestal to imitate old scans, and do not crush the low end to
manufacture richness. Exact zero remains zero in the experimental local response.

Very weak colored samples should not be amplified into confident blue, red or
green speckles. Hue reliability should restrain selective controls; it does not
prove that captured shadow color is correct. A dark object in a well-exposed
scene is not automatically an underexposed photograph.

### Middle Body And Color Depth

**Authored goal:** clear tonal planes and substantial colored materials. Neutral
tone contrast, chromatic contrast and selective color lightness are different
controls. Deepening red cloth while keeping its chroma can make it richer without
making a neutral face darker. Too much selective depth can nevertheless muddy
the cloth and exaggerate its apparent saturation; the full operator must be checked.

The existing tone candidate has explicit absolute neutral targets and a composite
middle log-Y slope of 1.3432 in its tested view. That is a **measured engine result
against authored goals**, not measured Kodachrome gamma. Freeze it for the first
color ablation; revisit only if combined output exposes a specific problem.

### Bright Tones And Roll-Off

**Authored goal:** a positive-transparency-like sense of brightness with a firm
upper response, not a negative-style pastel wash. Lit colored surfaces should
retain useful color while reflections and very bright values approach white
continuously. No blanket rule that all high-exposure colors must desaturate.

The tone-only flower trial already identifies a risk: bright yellow petals become
creamier. The next pass must inspect chroma before viewing and the final image
separately. More saturation cannot restore information discarded elsewhere; a
viewing failure must not be compensated by an extreme stock coefficient.

Historical positive density, scene-linear RGB and display-encoded values are
different quantities. The defensive unit-slope tails of our scene-EV curve are
not a claim about physical reversal-film saturation or latitude.

### Fine Detail And Microcontrast

**Authored goal:** convincing fine structure in cloth, hair, foliage and edges,
without hard digital outlines or increased noise mistaken for sharpness.
Global contrast does not implement microcontrast; grain does not implement
acutance; selective color depth is not an edge model.

The current local character engine has no separately qualified K64 acutance
stage. It remains a genuine visible-look gap. Do not claim Kodak's sharpness
description is delivered by our curve or borrow an untested sharpening amount
from a scan. Research/approve that stage separately with scale and skin/noise tests.

## Saturation, Compression And Palette Organization

**Authored goal:** expand useful moderate color selectively, retain dark color
body, and slow the growth of extremes. A contained palette is not a dull palette.
Rich red and blue can coexist with quiet warm skin and credible whites.

Keep four meanings separate:

| Behavior | Intended control | Failure |
| --- | --- | --- |
| Chroma strength | Hue-aware gain and monotone relative-chroma response | Orange skin, dead yellow or neon vegetation |
| Color depth | Selective lightness with opponent chroma held | Muddy dark colors or inflated C/L mistaken for new color |
| Hue organization | Smooth circular hue displacement | Folded hues or every blue becoming the same cyan |
| Extreme compression | Reduced high-chroma growth, not a hard clamp | Neighboring patches merge, color banding or global bleaching |

Display-gamut compression is another stage, not evidence that film color has
been calibrated. Signed and above-one scene coordinates remain available before
the view. C/L is a declared diagnostic ratio, not a universal saturation measure.

No source here establishes a compulsory fixed color cast. Begin with zero
authored neutral-axis cast; let changes to colored materials supply the palette.
Any later cast must have its own target and survive neutral-ramp inspection.

## Color Families

Completion is tracked in the [family coverage ledger](kodachrome64-family-coverage-01.md).
Every family below requires explicit material-stage and final-view review;
passing the first-pass numerical windows alone does not qualify this specification.

All directions in this section are authored. The named families are photographic
descriptions; implementation uses actual measured coordinates and smooth weights,
not object identity, hard RGB bins or semantic masks.

### Reds: Dense Cloth, Paint And Petals

Aim for substantial scarlet/crimson with dark folds and bright weave still
separated. Red should not be uniformly salmon, orange or fluorescent. Darker
parts may gain apparent depth without every red sample being driven darker.
Preserve distinctions between brick, red fabric, lipstick and a red emitter.

At modest exposure, maintain body and neighboring-red separation. At brighter
exposure, avoid a hard red plateau or a sudden jump to gray. Strong chroma may
compress without eliminating material variation. Red hue is never a glow trigger.

**Reject:** red-channel clipping disguised as richness, identical adjacent reds,
red cheeks, orange flowers, dark burgundy mud and red outlines.

### Oranges: Rich Material With Quiet Warm Skin

Copper, terracotta, saffron and orange paint should have presence. Skin occupying
similar hues needs restrained low/moderate-chroma handling, not semantic immunity.
Do not make warm materials dead merely to protect one portrait, or saturate a
whole hue family because the reference face looks warm.

Preserve peach/copper/red-brown distinctions through exposure. A diffuse warm
surface and an illuminant-colored sheen should not become one yellow highlight.
Two pixels with identical qualified local coordinates receive identical treatment,
whether they belong to a face, wall or cloth.

**Reject:** orange forehead, copper shadows on every face, yellow teeth, red-to-
orange collapse, and a broad protection notch that erases orange clothing.

### Yellows And Gold: Clean Color, Not Ochre Or Cream Everywhere

Maintain clear yellow petals, yellow paint and golden light as distinct readings.
Pale cream and strong yellow require different chroma behavior. Yellow material
can feel substantial without turning brown; neutral highlights must not inherit
its warmth. Dry grass should remain distinguishable from bright yellow fabric.

Bright yellow is a critical combined tone/color/view test. Preserve a continuous
path from saturated petal to paler lit material and reflection, rather than
boosting saturation everywhere to conceal a washed-out upper response.

**Reject:** mustard foliage, beige clouds, fluorescent yellows, brown yellow
shadows, or yellow petals rendered white without stage evidence explaining why.

### Yellow-Greens And Greens: Depth With Living Variation

Preserve fresh yellow-green leaves, darker green foliage and dry vegetation as
separate families. A restrained earthy bias can be authored, but universal olive
or cyan-green conversion is not our stock definition. Green paint need not look
like a leaf; the local operator nevertheless cannot identify those objects.

Use moderate selective depth and controlled chroma, leaving sunlit leaves room
to brighten. Avoid injecting confident color into very weak shadow samples or
crushing green texture into a black mass. Neighboring green differences matter.

**Reject:** military-green blanket, lime highlights, neon grass, teal trees,
or green suppression used to make reds seem stronger by comparison.

### Cyans: Distinct Cool Materials And Reflections

Cyan can be clear and substantial in water, cloth and metal reflections, as in
the inspected reference. It must not become the color of all cool or dark pixels.
Keep pale cyan, darker turquoise and neutral chrome distinguishable.

Limit convergence with blue: a cyan accent and blue background should not become
the same hue. Bright cyan reflections need smooth gamut handling, not hard edges.
Do not infer that the reference's cyan metal is proof of a universal film cast.

**Reject:** cyan skin shadows, turquoise concrete, neon edge color and universal
teal water/sky. Neutral reflective highlights are a separate check.

### Blues: Clear Sky, Dense Blue, No Mandatory Aqua Conversion

Aim for recognizable blue with a useful path from pale sky to deep blue cloth
and water. A cyan-side bias may be appropriate within part of the response, but
is not compulsory for every blue and must taper before violet. Do not import
Portra's authored blue rotation or its effective target windows.

Use depth and chroma separately. Lowering lightness can strengthen a blue without
increasing its chroma; too much depth removes atmosphere and makes blue look black.
At bright exposure retain smooth sky gradients and avoid gray or purple snaps.

**Reject:** steel-gray blue from excessive compression, electric cobalt,
identical blue/cyan patches, violet damaged by a broad rotation and sky banding.

### Violets And Purples: Legitimate Color, Not Highlight Errors

Preserve distinctions between blue-violet, purple and red-purple in flowers,
fabric and reflected light. They need their own continuity checks even if the
reference photograph contains little useful evidence for them.

Purple at an uncertain clipped lamp core and valid purple material are not the
same problem. Capture reliability remains separately owned. No purple-removal
rule belongs in the K64 palette, and warmer reds must not turn violet into mud.

**Reject:** global whitening, purple made blue everywhere, fluorescent purple
patches, magenta shadows or a hue fold near the blue/purple boundary.

### Magentas And Pinks: Preserve Different Strengths

Maintain pale rose, saturated fabric and deep magenta as distinct colors.
Red richness must not make all pink orange or give every face magenta blush.
Low-chroma pink needs restraint while stronger colored material can retain body.

Check hue wrap explicitly. Bright pink fabric must keep gradation as chroma
growth slows; a clipped two-channel pink patch is not a successful rich color.

**Reject:** chalky pink, red/magenta merging, lost fabric detail, or a neutral
skin cast introduced to rescue one magenta swatch.

### Browns, Earth And Wood: Material Body Without Sepia

Brown often describes darker warm color rather than an independent hue. Keep
wood, earth, leather and shaded red material differentiated. They should not
define the whole frame's white balance. Color depth must preserve chroma and
separation instead of adding a brown wash or crushing warm shadows.

**Reject:** unrelated materials becoming one brown, green vegetation made brown,
sepia neutrals and dark skin flattened into the same color as its background.

### Skin: Warmth, Undertones And Tonal Planes

The authored priority is convincing skin alongside stronger surrounding color.
Preserve undertones, lip/cheek differences, diffuse tone and specular sheen.
Warm does not mean orange, and contrast does not mean oversharpened wrinkles.
Fair, tan and darker skin require different examples; one portrait cannot qualify
all of them. Lighting, cosmetics and reproduction further widen the range.

The inspected reference's textured warm face is one reference, not a universal
skin calibration. Do not use a semantic skin mask or weaken every orange object
to force this result. Our bounded hue/chroma controls have real overlap limits.

**Reject:** red/orange faces, gray dark skin, bleached forehead, lost undertones,
yellow sheen and a profile that only works on the current fair-skinned anchor.

### Whites, Grays, Blacks And Chrome: Stable References

Keep a deliberate neutral baseline. White cloth, clouds and pale skin should not
all turn cream. Blacks should not automatically turn blue-green. Chrome may
reflect real colored surroundings; do not whiten every metallic-looking pixel.

Zero authored cast does not promise all historical scans were neutral or every
output pixel with a real reflected tint should become gray. It simply makes
stock palette testing separable from a creative crossover preference.

**Reject:** yellow clouds, cyan grays, magenta lamp cores, colored dark rims and
neutrality achieved by erasing legitimate near-white color.

## Exposure, Development, Lighting And Age

**Authored exposure trajectory:** less early exposure should move the scene
continuously toward denser/darker output, without an automatic shadow-color
boost; more early exposure should brighten it continuously without a universal
pastel treatment. Brighten-after-development is a separate operation and should
not reproduce the same local color/tone response exactly.

For the historical transparency, more exposure produces a thinner/brighter
positive, not a denser negative. That conceptual distinction does not establish
our numerical latitude. Kodak discourages pushing K64; its discussion of pushed
200-speed film must not become a K64 magenta-red default. [K88, K55]

Daylight balance, tungsten filtration, fluorescent spectra and camera WB are
different matters. Kodak's correction tables illustrate conditional lighting
needs; they are not a license for a universal digital temperature offset. [K88]
As-shot WB does not recover the original spectrum. The night RAW is therefore
an artificial-light robustness test, not a calibrated demonstration of how
unfiltered K64 would have recorded that street.

Long-exposure reciprocity and altered processing remain evidence-dependent
extensions, not automatic functions of the shutter metadata. Fading, expired
film, uneven processing, projector warmth, scanner balancing, magazine printing
and JPEG grading are also separate appearance choices. None is mandatory merely
because Kodachrome is old. Do not conflate KR/PKR or earlier Kodachrome generations.

## Engine Translation And Validation

| Desired behavior | Available input/control | Boundaries |
| --- | --- | --- |
| Tone/exposure progression | Placed local Y-EV and independent monotone tone curve | Not image-relative percentile zones or ISO64 gain |
| Hue organization | Circular hue, reliability, twelve smooth periodic nodes | Node values are not the effective full-operator shifts |
| Moderate color richness | Hue gain plus monotone C/L curves in fixed exposure groups | Low-chroma restraint must be measured, not assumed |
| Dense color | Hue-selective Oklab-L EV at held opponent chroma | Not measured dye density; can increase C/L by lowering L |
| Controlled extremes | Existing shaped chroma response | Preserve neighboring-color separation; no double compression |
| Neutral behavior | Explicit cast control, initially zero | No universal teal/orange law or whitening |
| Fine detail | Separate future acutance responsibility | Not delivered by existing color/tone/grain |
| Capture uncertainty | Qualified warnings; incomplete aligned reliability | No invented spectra, brightness or recovered detail |
| Illumination response | Existing WB context only | Distinct film-balance model remains missing |

Bind local features once from the exposed input, as implemented. Histograms and
global occupancy may diagnose output or support explicit metering, but do not
silently change the stock when unrelated image content is added.

The first color pass must inspect hue/chroma/depth stages separately from the
final view. Use neutral ramps, full circular hue sweeps, colored exposure sweeps,
fixed-hue chroma ramps, neighboring-color pairs and signed/HDR inputs. Inspect
material output and display output; passing numerical tests is not appearance
acceptance. Sampled continuity is not proof of global invertibility.

Photographs must include skin, red/yellow material, foliage, sky, chrome and
artificial light, plus an unseen supported input. Keep explicit placements and
fixed -1/0/+1 creative exposure brackets. Reuse the accepted tone candidate,
camera route and view for attribution; no automatic exposure matching.

## Implementation State And Next Batch

- Delivered: independent K64 tone-only candidate, eleven authored neutral targets,
  source audit and three-photo tone review. This is not a finished K64 profile.
- This guide: detailed appearance goals, evidence limits and failure criteria;
  no new rendering coefficients or app behavior.
- Color follow-up: [K64-C design](kodachrome64-color-design-v1.md) is implemented
  in [25](implementation-25.md), with a separately versioned candidate and actual
  atlas/photo review. Final stock acceptance remains held.
- Reversal stage (2026-12): K64 now renders through per-layer Status A density
  curves digitised from Kodak E-55, so clear film projects white and slide
  exposure behaves like a slide. The authored colour was refitted once against
  100 measured Commons scans; see
  [reversal review 01](../film-look-development/kodachrome64-reversal-review-01.md).
  The corpus is web scans, so its deltas are indicative, not a target.
- Later: independent K64 texture controls, acutance research, explicit film-balance
  behavior, broader capture support, preview/export parity and versioned app delivery.

The practical objective is convincing film character, not reconstructing film
chemistry. Missing measurements require honest labels and broad review, not a
custom spectral solver or abandoning a useful authored look.

## Source Register

- K88: [Kodak E-88, June 2009](https://125px.com/docs/film/kodak/e88-2009_06.pdf).
  Rechecked online 2026-11-28; one hash-verified local PDF and page-4 inspection
  were retained in Implementation 24. Technical evidence, not a per-hue LUT.
- K55: [Kodak E-55, June 2009](https://125px.com/docs/film/kodak/e55-2009_06.pdf).
  Rechecked online 2026-11-28. KR/PKR distinction and representative conditions;
  do not count shared chart identifiers as independent measurements.
- U1: user-provided `0005_A.aDil_The-Kodachrome-Project.jpg`, reopened locally
  2026-11-28, unmodified. Qualitative reproduction; provenance unverified.
- Unavailable leads, not evidence inspected in this milestone:
  `https://www.stevemccurry.com/galleries/last-roll-kodachrome` and
  `https://www.thekodachromeproject.com/`. No claims about their unseen photographs.

No new renders, dependency installs, retained downloads or bulk artifacts were
needed for this documentation pass. Existing images, references and stock defaults
were not modified. Startup commands for the delivered tone runner remain in
[Implementation 24](implementation-24.md); there is no new color CLI yet.
