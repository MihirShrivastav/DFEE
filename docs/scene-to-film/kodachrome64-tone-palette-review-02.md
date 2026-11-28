# K64 Tone And Palette Refinement: Review 02

Date: 2026-11-28. Branch: `scene-analysis-v2`.
Status: researched roadmap for user review, not approved new coefficients.
Follow-up: the user approved this roadmap. [28](implementation-28.md) delivers
whole-response metrology and the four-arm tonal-body comparison. Family-specific
palette authoring and finalist brackets remain subsequent gates; original targets
and stock/app defaults are unchanged.
Companions: [character guide](kodachrome64-color-character-guide.md),
[family coverage](kodachrome64-family-coverage-01.md),
[upper-tone experiment](implementation-27.md).

## Objective

Capture a distinctive, convincing K64-inspired combination of tonal structure,
color depth and palette separation. Not a generic saturation increase or a
darker rendition labeled film contrast. The observable appearance is the goal;
we need not reproduce K-14 chemistry. All authored choices remain distinguishable
from manufacturer evidence and actual output measurements.

## Research And Current-System Audit

Rechecked Kodak-authored E-88 and E-55 and official ACES tone documentation
online for this review. These are the reuse/evidence decisions:

- [Kodak E-88](https://125px.com/docs/film/kodak/e88-2009_06.pdf) and
  [E-55](https://125px.com/docs/film/kodak/e55-2009_06.pdf) identify KR/PKR as
  daylight/flash K-14 transparency materials. They describe natural subtle color,
  fine grain and high sharpness. Their representative characteristic curves are
  evidence of response under declared test conditions, not our digital RGB curve.
  The shared K64 chart identifiers are not independent measurements.
- Kodak describes transparency exposure errors as thin/bright when overexposed
  and dense/dark when underexposed. This supports positive-appearance ownership,
  not a particular authored digital contrast coefficient. No new density-chart
  digitization, spectral estimate or matched-exposure calibration is claimed.
- [ACES tone documentation](https://docs.acescentral.com/system-components/output-transforms/technical-details/tone-mapping/)
  describes its own toe/shoulder and tone/chroma/gamut stages. Consequently our
  final contrast is a composition of character response and viewing, not the
  slope of the K64 scene curve alone. Keep the pinned view for attribution;
  replacing it would require a separate readout review.

Inspected `research_kodachrome64.hpp`, `film_character.cpp`, the original tone
target JSON, the character guide and recorded Implementation 27 results.

**What exists:** a monotone scene-EV curve, exact black, absolute neutral targets,
a composite gray log-Y slope, selective color lightness, hue/chroma controls and
independent native replay. Original/mild/firm upper-response controls are offline.

**What is incomplete:** the target sheet constrains eleven neutral brightness
anchors and one gray-region slope, not the complete contrast distribution.
Implementation 27 changes only +2/+3/+5 EV knots. It does not redesign shadow
body, lower-middle separation or the whole tonal progression. Its tiny overviews
cannot qualify detailed palette or photographic contrast. The broad shared hue
kernel and shared radial chroma curves also limit independently shaped family
behavior; their adequacy must be tested, not assumed.

**What is absent:** a separately qualified acutance/local-detail stage. A local
point response cannot create a spatial detail transfer function. Global contrast,
grain and color depth do not deliver that missing feature.

## Contrast Contract To Add

Use placed scene EV `e = log2(Y_scene / 0.18)`. Define the composite neutral
response as `F(e) = log2(Y_display_linear(e))`, after the fixed viewing transform.
Exclude exact black from logarithms and test it separately. Use finite central
differences and interval differences, not derivatives of encoded PNG values.

```text
fixed placed input -> K64 tone -> fixed local palette/depth -> fixed ACES view
                         |               |                       |
                   scene-EV curve   colored step pairs     final neutral/colored
                                                           contrast and separation
```

| Region / pointer | Desired authored behavior | Measurement / rejection |
| --- | --- | --- |
| Exact black | Zero remains zero, no lifted vintage pedestal | Exact pixel check; reject added tint or floor |
| Deep/shadow body, -8..-3 EV | Dense endpoint with an orderly emergence of detail | Record interval slopes and small step separation; reject whole ranges collapsing to one black patch |
| Lower-middle, -3..-1 EV | Strong material planes without muddy dark color | Record F increments and colored C/L, C and L independently; reject darkness mistaken for contrast |
| Central body, -1..+1 EV | Firm, readable tonal separation at stable gray placement | Preserve declared gray target; measure slope over the interval and around gray, not only one number |
| Bright material, +1..+3 EV | Convincing brightness with substantial diffuse color | Measure contrast and chroma changes together; reject a pale wash, abrupt white transition or globally dull replacement |
| Upper response, +3..+8 EV | Continuous approach to white with useful preceding separation | Dense ramp, slope progression and step-pair review; no hard clamp, detached shoulder or arbitrary highlight whitening |
| Colored contrast | Depth and separation appropriate to each family | Neighboring hue/chroma/exposure pairs before and after view; prevent increased C/L from hiding unchanged C or collapsed lightness |
| Fine spatial detail | Cloth, hair and foliage structure without hard halos | Separate later scale/noise/skin-qualified acutance review; do not claim the global curve supplies it |

These scene-EV intervals are declared test coordinates, not measured K64 latitude
or image-percentile masks. Start by reporting actual responses and proposing
explicit numerical target bands for review. Do not silently assign a larger
gamma or arbitrary steeper curve as a manufacturer-derived result.

Add slope profiles at fine EV spacing and quarter-stop/one-stop contrast pairs
through all regions. Keep source reliability warnings visible. Dense synthetic
steps can establish continuity and separation, not recovered photographic detail.
Keep gray placement and explicit input/readout exposure fixed when judging
contrast; brighter or darker overall is not a successful contrast match.

## Concrete Implementation Batch Proposed

1. **Extend metrology, not the renderer first.** Report the complete composite
   response and regional contrast for original/mild/firm, plus colored exposure
   pairs for all eleven family-ledger rows. Reuse existing native traces, PCHIP
   and independent metrology. Freeze v1 and the original test windows; explicitly
   identify any proposed replacement windows.
2. **Compare tonal body separately from upper response.** After target review,
   author one bounded body alternative in the existing curve representation.
   Evaluate a four-arm matrix: original; original body + mild upper response;
   revised body + original upper response; revised body + mild upper response.
   It isolates two intended design axes, but PCHIP changes can propagate into
   adjoining intervals: measure those effects rather than promise exact isolation.
   Preserve gray placement, signed/HDR handling and unchanged local feature binding.
3. **Refine family color under explicit tone controls.** Inspect moderate-color
   richness, high-chroma compression, hue trajectory and selective depth. Include
   low-lightness warm colors; orange material versus low-chroma warm skin;
   red/orange/magenta and blue/cyan/violet boundaries; yellows versus reflections;
   foliage versus dry vegetation; and neutral/near-neutral controls. Use the
   family ledger as the checklist, not a few favorable photographs.
4. **Review the composite photographs at useful scale.** Six existing supported
   cases with fixed placements, followed by -1/0/+1 creative-exposure checks on
   finalists. Aim for 384-pixel overview long edge and native-scale 128-pixel
   selected crops. Use appropriate material/skin and lamp-boundary ROIs, not
   nearly uniform core or sky crops as proof of broad material coverage. More
   diverse skin/purple/wood evidence remains a gap where sources are absent.
5. **Deliver a decision, not automatic promotion.** Record accept/revise/hold for
   tone and each family separately. Only then choose the next offline candidate.
   If existing controls cannot meet a documented behavior, research established
   alternatives and submit a scoped engine change for review; no custom solver
   or silently narrowed kernel.

## Options And Tradeoffs

| Option | Benefit | Limitation / decision |
| --- | --- | --- |
| Existing PCHIP + palette controls | Small change, traceable, supports isolated experiments | Preferred first approach; expressiveness is bounded and final view must be measured |
| One global contrast/saturation boost | Cheap and visibly stronger | Reject: couples skin, shadows and highlights without meeting family-specific goals |
| Digitized Status-A density fit | Could constrain part of a declared historical response | Not a drop-in RGB look; needs transmission/readout assumptions and uncertainty work. Defer rather than claim calibration |
| Replace or invert the ACES view | Can change final brightness/chroma behavior substantially | Much larger readout scope; not the first fix or a hidden stock-specific compensation |
| Spatial sharpening/local contrast now | Could increase apparent detail | Separate task with noise, halo and scale risks; cannot substitute for the tonal/color contract |

## Budget, Gates And Boundaries

The latest storage status is 1022.71 MiB / 1024 MiB with 18.37 GiB free on D:.
A useful-scale photo batch does not fit the remaining aggregate headroom. Review
the existing cleanup dry-run and reclaim only owned regenerable evidence, or
losslessly compact reviewed reports with hashes, before reserving a new batch.
Do not repeat 128-pixel overviews merely to claim adequate photographic review.
Do not raise the aggregate cap, duplicate RAWs/builds/environments or spill to C:.

Proposed retention ceiling after reviewed cleanup: 16 MiB per sequential photo
session, compact numerical reports, active build and shared dependencies only.
Guard every producer; hash/prune float proxies after validation. Stage bracket
and finalist runs separately rather than retaining every experiment at once.

Regression gates: original recipes unchanged; exact black and finite signed/HDR;
independent curve/color replay; monotonicity and continuous hue wrap; source and
view immutability; neutral stability; paired-color separation; native tests and
research suite. Visual failures stay failures even when all invariants pass.

No renderer, profile coefficients, numerical acceptance windows, saved edits,
default, installer, source image or visual reference changed in this review.
No new render, environment or bulk artifact was produced. Existing reproduction
commands remain in [27](implementation-27.md); this proposal adds no CLI/endpoint.
Await review before implementing the body/palette refinement batch.
