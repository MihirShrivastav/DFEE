# Gold 200: Character And Exposure-Dependent Color

Date: 2026-11-29. Branch: `scene-analysis-v2`.
Status: **Gold v1 is implemented offline; cast/palette appearance revision is proposed**.
The [build and review record](gold200-implementation-02.md) distinguishes numerical
qualification from the subsequent photographic rejection of barely visible
warmth. [G1](gold200-cast-foundation-01.md) qualifies the underlying cast mechanism,
not a guarantee of convincing stock character.

## Purpose And Scope

Build a complete Gold 200 appearance in the new scene-referred engine: tonal body,
toe, shoulder, palette, color depth/compression, exposure-dependent casts and
texture. Gold is not a yellow overlay, a faded preset, or another stock with
its warmth increased. Describe its own behavior in exposure/hue/chroma space,
not solely through comparisons with Portra or Kodachrome.

Our objective is a convincing photographic appearance, not a literal chemical
simulation. An authored approximation is legitimate when its ownership, limits
and visible consequences are explicit. Manufacturer density curves, a scanned
negative and a digital rendering are different objects; none substitutes for
reviewing the final photographs.

Target current, unexpired Gold 200 in normal C-41 processing with a declared
daylight/WB-normalized interpretation. Start with a 135-style presentation;
format-dependent texture remains separate. Do not silently mix historical Gold
generations, ColorPlus, Ultramax, expired film or unusual processing. K1 documents
different 135/120 film bases; that does not establish identical optical transport
or a measured grain conversion between formats.

Portra, K64, shipping Gold, saved edits, decoder behavior and the existing view
remain unchanged during this documentation milestone.

## Evidence Labels

| Label | Meaning |
| --- | --- |
| Manufacturer | Stated product/process information, not our coefficients |
| Observed scan | Images actually opened; includes exposure, processing and scan interpretation |
| Reported observation | A source's account; not an independent measurement or necessarily frame-reviewed here |
| Derived | A conclusion from declared mathematics or audited code |
| Authored target | A chosen appearance to evaluate, not a measured stock property |
| Unknown | Evidence insufficient to assign a value or universal behavior |

### Source Register

| ID | Source and access | What it supports / does not support |
| --- | --- | --- |
| K1 | [Kodak E-7022, March 2022](https://kodakprofessional.com/sites/default/files/wysiwyg/E7022-1.pdf), accessed 2026-11-29 | Daylight/flash C-41 negative, saturated color, fine grain, sharpness, exposure guidance and reference curves. Not a digital LUT or calibrated cast trajectory. |
| K2 | [Kodak Gold product page](https://www.kodak.com/en/still-film/product/consumer/gold-200-film/), accessed 2026-11-29 | Current product identity, available formats and broad latitude. Not an exact emulsion-generation equivalence claim. |
| R1 | [Peter Davison / Ikigai Camera exposure test, 2018-06-27](https://ikigaifilmlab.com.au/bloghome/2018/6/27/kodak-gold-200-the-latitude-of-consumer-colour-negative-film), accessed 2026-11-29 | Same-scene exposure series; -2, 0, +2 and +4 EV JPEGs opened for this guide. Scanning/balancing controls and actual neutral reflectances are not qualified. |
| R2 | [ON FILM LAB exposure comparison, July 2024](https://onfilmlab.de/news/2024/07/belichtung/) | Previously available source text in this project's research describes contrast/color/grain changes. Page refetch timed out on 2026-11-29; its image series is **not newly visually reviewed** and supplies no numeric target here. |
| C1 | `cpp_engine/include/dfee/film_character.hpp`, `cpp_engine/src/film_character.cpp`, `cpp_engine/src/analyzer.cpp` | Current local tone/color/cast implementation and feature selection; code, not film evidence. |
| C2 | `tools/character_exposure.py`, `tools/render_raw.py` | Existing exposure ownership and the simplified user-facing renderer; different control surfaces, not camera radiometric calibration. |
| L1 | `profiles/stocks/gold_200.yaml` | Legacy authored settings only; preserve them, do not promote their numbers as measurements. |

K1 describes usable latitude extending approximately two stops below and three
above nominal exposure. That is not a promise of unchanged color, recoverable
detail or an exact digital shoulder boundary. It prescribes filtered tungsten
use; a WB-normalized RAW is not an unfiltered daylight film exposure. [K1, K2]

### What Was Actually Seen

R1's nominal scan combines yellow-brown dry plants, dark green foliage, gray
paving and vehicles with clear color distinctions. At -2 EV, shadow rendition
and visible texture change. Nominal and +2 remain fairly close in overall
balance; +4 looks paler and less substantial. These are qualitative observations
at the supplied preview scale, not gray-card colorimetry. No strong universal
orange-to-teal law follows from them.

R1 reports useful results over a broad bracket and more severe problems at the
extremes. Its photographic evidence does not isolate film from scan correction.
Different lab results must remain separate observations, not be averaged into
invented chemistry. We need additional lighting/skin/blue/red references before
claiming broad photographic qualification.

Four unmodified downloaded review JPEGs, source URLs, exposure labels and hashes:
`test-outputs/gold200-documentation-20261129/report.json`. CDN previews were
requested, not guaranteed native-resolution scans. Copyright remains with the
source; these are private review evidence, not new licensed shipping fixtures.

## The Intended Whole Look

**Authored direction:** colorful everyday photography with warm, inviting middle
tones, substantial colored surfaces, readable shadows and a smooth bright end.
Warmth should coexist with clean blues, differentiated greens and believable
skin. A blue shirt must not turn gray to make the face feel golden.

This shorthand is a proposed interpretation, not a claim that every Gold scan
is warm, that its shadows are always cyan, or that all lighting becomes sunset.
Normal exposure must stand on its own before we author extreme-exposure looks.

### Tone, Contrast And Roll-Off

| Region | Authored appearance target | Failure to reject |
| --- | --- | --- |
| Black / lowest exposures | Exact zero stays zero; gradual loss of low-exposure separation, without an added gray floor | Faded blacks everywhere, colored pedestal, invented recovered shadow detail |
| Lower middle | Visible body in hair, cloth, wood and foliage; distinguish nearby dark colors | Muddy monochromatic shadows or indiscriminate crushing |
| Central middle | Definite form and color depth, including softly lit scenes | A flat/log-like base excused by adding warmth or grain |
| Bright middle | Clear separation of light skin, yellow fabric, pale walls and reflective paint | Premature shoulder making all light objects chalky or pastel |
| Highlights | Continuous approach to bright output with graceful chroma change | Hard color shelves, gray blanket, forced whitening or tinted rims |

Author the composite stock-plus-view response. The existing ACES view already
has tone and chroma behavior; adding an upstream shoulder is not automatically
an improvement. Inspect source, tone-only, color-only and final viewed output.
Do not force a strong characteristic curve into a scene whose valid source
range already lies mostly in the compressed upper region.

No curve knots, gamma, black-floor value or highlight-desaturation percentage is
approved here. First establish absolute neutral and colored targets, then test
the existing monotone scene-EV response against them. A published negative
density curve cannot be pasted in as positive display brightness.

## Color Families

The following are **authored starting targets**, not measured hue shifts. Exposure
references cover only part of this table. A future parameter manifest must give
each family its own hue/chroma/exposure pointers and identify unreviewed cells.

| Family | Nominal target | Exposure-dependent question / protection |
| --- | --- | --- |
| Reds | Full-bodied warm red with distinctions between red paint, flowers and lips | How much density/chroma is retained before a bright red turns pale? No universal red-to-orange rotation or clipped fluorescent plateau. |
| Orange | Luminous warm objects without merging red, orange and brown | Keep increased orange chroma separate from a warm neutral cast; avoid applying both twice. |
| Yellow | Golden/yellow color can be strong and bright without bleaching | Maintain yellow-versus-cream separation through the shoulder; do not yellow every white surface. |
| Yellow-green | Sunlit grass may feel warm while retaining individual greens | Separate hue-family displacement from yellow illumination; reject uniform lime or brown vegetation. |
| Green | Dense leaves and distinct dark, neutral and yellow-green foliage | Shadow density must not erase hue separation. Any crossover tint must not become a foliage detector. |
| Cyan | Clear water and painted cyan stay colorful, not gray | Do not manufacture a cyan cast solely because an object is bright or because the frame is overexposed. |
| Blue | Clean blue through cyan-blue with useful depth and distinct sky/cloud boundaries | Keep blue depth independent of neutral warmth. Do not assume Gold requires every blue to become navy, turquoise or desaturated steel. |
| Violet / magenta | Distinguishable fabrics and flowers; temper extreme chroma without destroying their identity | Watch hue turns and valid saturated pink near the gamut boundary; these families need more photographic evidence. |
| Brown / earth | Warm wood, brick and soil remain substantial rather than orange | Exposure compensation must not make all dark browns gray or all light browns yellow. |
| Skin | Gentle warmth, differentiated pink/yellow/brown undertones and believable form | Include pale and deep skin, direct sun and shade. No fixed skin-color replacement, orange faces, green shadows or chalky highlights. |
| Near-neutrals | A controlled, exposure-dependent neutral locus, not compulsory perfect gray at every stop | Gray, white cloth, cloud and chrome need separate material/lighting interpretation; a warm reflection is not necessarily a stock cast. |

### Saturation, Compression And Depth

Saturation is not color depth. Raising chroma can make a bright blue more vivid
without making it substantial. Hue-selective lightness, chroma response and tone
must be reviewed together. Compression should smoothly reduce the separation
growth of intense colors, not collapse neighboring colors to one hue.

Use neutral/low-chroma reliability to keep selective hue controls well behaved.
Do not use that same gate to disable a deliberate cast on gray: gray's lack of a
reliable hue is precisely why neutral-axis drift needs its own control.

Bright-color compression, scene palette shaping and final display-gamut mapping
have separate ownership. Do not stack several controls with the same visible
purpose and then compensate with a saturation boost.

## Exposure-Dependent Cast Contract

### Four Different Quantities

1. **Local effective exposure:** relative light represented by each qualified
   scene sample after declared pre-character exposure. This selects its response.
2. **Creative film exposure:** a deliberate whole-frame EV shift before the stock
   response. It moves every sample along that response, not an additional tint flag.
3. **Readout exposure:** an explicit brightness adjustment after stock response;
   it does not undo the color/contrast changes caused by exposing the stock.
4. **Illumination and balance:** actual light, technical camera WB and any declared
   readout color balance. These are not inferred spectra or interchangeable EVs.

For positive working luminance, define the proposed bookkeeping as:

```text
e_raw   = log2(Y_technical / 0.18)
e_local = e_raw + input_placement_EV + creative_film_EV
material = Gold(exposed_scene, features_of_exposed_scene)
display  = View(material * 2^readout_EV)
```

`0.18` is the engine reference, not measured camera exposure in lux-seconds or
an ISO-200 sensor calibration. Freeze placement across each creative bracket.
A frame's median does not identify whether the photographer underexposed it.

A shadow in a nominal exposure and an underexposed frame can share some local
coordinates, but the whole-frame distributions differ. If two samples have
identical effective coordinates and processing conditions, their local response
must match, regardless of which EV controls produced those coordinates. Do not
add a second global "underexposed frame" color wash that breaks this invariance.

### Neutral Drift Versus Hue-Family Response

The neutral cast describes a locus `N(e)` through exposure, not one global WB
offset. Colored samples follow their own exposure/hue/chroma trajectories around
that locus. A cast may affect both neutral and colored samples, but its visible
effect is not equivalent to rotating every material's hue by the same amount.

Conceptual existing approximation, in signed scene-derived Oklab coordinates:

```text
input exposure e -> tone and hue/chroma/depth response -> (L, a, b)
cast(e) = (k_a(e), k_b(e))
output  = (L, a + L*k_a(e), b + L*k_b(e))
```

This is an authored perceptual color operation, not a dye-layer equation or
chromatic adaptation transform. `e` comes from the exposed input, not from the
post-curve lightness. Scaling the offsets by `L` avoids a constant colored
pedestal at black. Signed coordinates are retained; samples outside the existing
positive-Y/positive-L evaluation domain retain its bypass.
Final luminance and gamut behavior still need measurement after conversion.

The first implementation gate is whether the existing three-zone blend can
represent an acceptable Gold neutral trajectory. If it cannot, document the
specific missing shape before proposing explicit signed cast-versus-EV curves.
Use established bounded interpolation; do not force a nonmonotonic cast into a
monotonic tone-curve API or build a novel solver by default.

### Proposed Exposure Regions, Not Fixed Cast Colors

| Range | What to evaluate | What is not established |
| --- | --- | --- |
| Low local exposure | Shadow color stability, progressive weak separation and retained dark colors | A universal cyan, green, red or blue shadow color |
| Nominal middle | Modest warm appearance with believable near-neutrals and skin | One global amber coefficient valid for every scan/lighting condition |
| Higher exposure | Whether the neutral locus drifts while colored objects retain distinct trajectories | Monotonic warming, a mandatory green shift at +2 EV, or equal drift for every color |
| Extreme exposure | Color convergence, pale output and reduced separation under explicit readout | Exact reproduction of a lab's clipping, or recovery of lost source brightness |

Do not encode the table as abrupt masks. A stock may show subtle balance changes
over normal exposure and larger departures at extremes; the inspected R1 series
does not justify dramatic cast animation over each one-stop adjustment.

### Readout And Lighting Boundaries

Show fixed-readout brackets first. Then show explicitly compensated brackets.
Simple `readout_EV = -creative_film_EV` is an exposure control, not a guarantee
of equal final gray brightness through a nonlinear stock/view response. If a
matched-gray comparison is needed, derive one compensation table from the
synthetic neutral reference, publish it and reuse it for every photograph.
No per-image histogram matching or automatic per-exposure neutralization.

The technical RAW is already white-balanced. Do not reverse its WB and claim to
recover original illumination. Start with a declared WB-normalized daylight
interpretation. Tungsten/mixed-light character is an explicit later hypothesis,
not a nighttime detector or a universal orange cast applied to lamps and skin.

Do not infer the final cast directly from the different heights of Status M
density curves: base/mask density, record response and readout matter. Do not
digitize JPEG RGB values from an unknown neutral object as chemical coefficients.

## Texture And Spatial Finish

**Manufacturer:** fine grain and high sharpness support a detailed, textured
presentation, not blur as a prerequisite for a film look. [K1, K2]

**Authored scope:** use the existing grain engine only after tone/palette/cast
acceptance. Examine skin, skies and shadows at stable source scale, with exposure
and readout separately recorded. Do not add source noise and generated grain
without checking their combined appearance. Scanner sharpening is not emulsion
microcontrast, and observed scan noise is not automatically film grain.

Keep grain, bloom and halation independent. No CineStill-style red-halo default,
red/orange object promotion or stronger glow to conceal pale color. Reuse the
qualified spatial path and physical frame geometry only after appropriate review.
Authored optical coefficients remain authored; grain generator parameters are
not direct Kodak granularity measurements.

## Current Engine Audit

| Requirement | Existing capability | Gap / decision |
| --- | --- | --- |
| Tone, toe, shoulder | Monotone scene-EV curve plus fixed view | New independent Gold composite targets required; do not inherit another stock's curve. |
| Hue/chroma/depth | Periodic hue controls, relative-chroma curves, selective lightness and exposure blending | Gold color-family parameters and photographic qualification missing. |
| Cast | Three `cast_per_lightness` vectors; seven fixed exposure weights collapsed into shadow/mid/high groups | Continuous but coarse; unqualified for Gold. Establish its neutral locus and test sufficiency first. |
| Cast ownership | Local source exposure selects zones; cast applied after hue/chroma/depth | Add independent cast-stage diagnostics/tests if required; no duplicate tint in readout. |
| Exposure accounting | `character_exposure.py` separates placement, film EV and readout EV | Simple `render_raw.py` command currently exposes one early exposure control, not the complete experimental bracket interface. |
| RAW quality | Signed/HDR scene coordinates, WB/profile provenance and clipping warnings | No aligned per-channel reliability map or absolute film exposure calibration; uncertain samples remain labeled. |
| Global/spatial analysis | Bound analysis bundle, occupancy summaries and optional spatial diagnostics | Diagnostics only unless a specific approved use is demonstrated; no silent scene-dependent stock retuning. |
| Output | Pinned ACES view, output encoding and compact guarded runners | Review the composite; viewing is not Gold's chemistry or a scanner measurement. |
| Finish | Existing native grain and isolated spatial adapters | Independent Gold settings and scale/appearance review still required. |

### Legacy Gold Is Not A Calibration

L1 contains warm middle/high biases, cooler shadow biases, crossover controls,
channel tone adjustments, blue suppression and grain settings. These describe
the old authored renderer, not a measured Gold contract. Their effects may
overlap. Preserve shipping behavior and compare it only as a separately labeled
legacy appearance; do not sum its cast knobs into the new evaluator.

## Evaluation Protocol

### Synthetic Controls

- Neutral and colored exposure sweeps over -8..+6 EV, plus signed/HDR and extreme
  tails. Test five-degree hue steps, wraparound and several relative-chroma levels.
- Evaluate the neutral locus and off-neutral responses before viewing and after
  the fixed view. Record color coordinates, hue/chroma, luminance and local slope.
- Cast-off, constant-cast and exposure-dependent-cast controls with identical
  tone/palette/readout. Then compare full appearance, not tint in isolation.
- Verify exact zero-cast replay, exact black, unchanged disabled behavior, finite
  signed/HDR results, nonfinite-control rejection and safe unsupported input.
- Check cast continuity and bounded changes across zone boundaries, with dense
  quarter/eighth-stop samples. A smooth function can still have excessive slopes.
- Verify input-placement/film-EV sum equivalence, scene-buffer immutability,
  readout independence and identical local response when unrelated content changes.
- Include true neutrals, slightly colored near-whites and clipped/uncertain
  highlights. Do not fix purple or preserve neutrality by whitening valid colors.

Record authored acceptance bounds before tuning. No coefficients are specified
by this guide; thresholds must not be relaxed silently to make a candidate pass.

### Photographic Controls

Use the qualified flower, portrait, reflective-car, lighthouse, boat and night
inputs with unchanged explicit placement, plus available holdouts. Additional
deep-skin, fabric, neutral-surface and mixed-light coverage is genuinely missing;
do not claim that six existing RAWs cover every requirement.

Bracket creative film exposure at -2, -1, 0, +1, +2, +3 EV; +4 is a stress case,
not a promised useful range. Keep development fixed. Start with one decoder pass
per case where the existing runner supports it, process cases sequentially and
retain only useful overview/crop comparisons and compact stage measurements.

Inspect face/neck/skin undertones; foliage differences; blue/cyan depth; red and
yellow separation; warm and neutral grays; cloth, chrome and clipped lamps; deep
shadow color and visible grain. Reject overall washout, orange skin, dirty green
neutrals, banding, color collapse, hue reversals and spatial halos. Native crops
must actually cover the named material; an ear crop is not a full-face check.

Passing numerics is necessary but does not establish the intended appearance.
Compare real Gold references throughout authoring, not only at the final gate.

## Work Sequence And Decisions

| Step | Deliverable | Gate |
| --- | --- | --- |
| G0: evidence and contract | This guide, source register and engine audit | Documentation delivered. |
| G1: cast foundation | [Qualified existing blend and diagnostic atlas/photos](gold200-cast-foundation-01.md) | Scoped mechanism accepted; no extension or Gold stock default. |
| G2: complete Gold authoring | Independent tone/roll-off plus color-family/depth/compression and cast parameters, with evidence labels | Nominal exposure must look convincing; do not use cast to hide flat tone. |
| G3: exposure and holdouts | Fixed and explicitly compensated brackets, diverse photographic checks and compact findings | Coherent Gold identity across photos/exposure; unresolved families recorded honestly. |
| G4: finish and user command | Reviewed grain/bloom/halation, versioned profile/hash and `gold200` selection | Finished export inspected; regressions and prior stocks unchanged. App promotion remains separate. |

G2-G4 are delivered in the [complete offline build record](gold200-implementation-02.md):
independent tone/palette/depth/cast authoring, exposure review, finish and command
integration. No new interpolation/solver was needed. The open evidence questions
below remain limitations of appearance fidelity, not silently solved calibration.

### Open Questions

- What neutral drift is repeatable across independent Gold scans once balance
  and exposure compensation are declared? R1 alone cannot establish it.
- Can three exposure groups express the desired subtle normal-range response
  and extreme behavior without color shelves or an exaggerated crossover?
- What absolute nominal/composite tone and color-depth targets best reproduce
  the chosen appearance without repeating the earlier washed-out results?
- Which skin tones, magenta materials and mixed lighting remain unreviewed?
- Which observed grain and casts come from the negative, readout or capture?
- How should a future user-facing film-EV/readout interface expose the existing
  separation without changing old command meanings or saved edits?

### Storage And Reproduction

The G0 documentation milestone created no RAW renders, proxies, new environment
or build tree. Subsequent diagnostic RAW work is recorded separately in G1.
Reference acquisition used the shared research Python and
`tools/research_storage.py run --output test-outputs/gold200-documentation-20261129 --limit-mib 2 -- COMMAND`.
The exact acquisition command is retained in that directory's guard manifest;
`report.json` records URLs, hashes and review status. Four JPEGs total about
0.54 MiB. Run `python tools/research_storage.py status` before future producers;
the 1 GiB aggregate and 5 GiB free-space reserve still apply.

No rendering tests are claimed for documentation. Validate links, source dates,
code assertions and scope; add native/research tests with the later implementation.
