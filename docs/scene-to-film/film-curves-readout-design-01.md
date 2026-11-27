# Film Curves And Readout: Audit And Design 01

Date: 2026-11-27. Branch: `scene-analysis-v2`.
Status: researched design for review; no rendering implementation or default change.
Priority: foundational tonal response before further Portra palette tuning.

Approved CURVE-01 implementation and evidence: [Implementation 16](implementation-16.md).
The proposal below remains the design record; actual coefficients, tradeoffs and
one bounded toe revision are reported in the implementation, not silently rebaselined.

## Goal And Acceptance

The user rejects the washed-out v3 appearance. Retaining it as a reproducible
comparator is not photographic acceptance. Establish tonal strength, shadow and
highlight separation, color depth and a deliberate finished appearance before
another hue-only revision. Numerical safety and authored pointer checks alone
cannot qualify that appearance. Do not design a stronger curve for the flower
alone or define one stock only by its contrast relative to another stock.

Deliver a controlled authored film-look response, not an unsupported claim of
chemical simulation. Keep published sensitometry, authored look shaping and final
viewing transforms identifiable. Missing physical calibration does not prevent
authoring an attractive look; it prevents calling those coefficients measured.

## Audited Processing Paths

### Active Offline Character Candidate

```text
technical signed linear ProPhoto/D50
  -> explicit input placement + creative film EV
  -> fixed local features selected from that exposed input
  -> authored scene-Y EV curve
  -> exposure-dependent hue/chroma gain and chroma-response curve
  -> hue-selective Oklab lightness adjustment at held chroma
  -> small neutral-axis casts
  -> explicit readout EV; extra readout grade is identity
  -> pinned complete ACES 2.0 SDR output transform
  -> already-encoded display RGB
```

Source audit: `cpp_engine/src/film_character.cpp`,
`cpp_engine/include/dfee/monotone_response.hpp`,
`cpp_engine/include/dfee/research_character_profiles.hpp`,
`tools/character_exposure.py`, `tools/tone_readout_reference.py` and
`tools/portra_color_reference.py`.

Confirmed findings:

- The active curve is a conventional monotone PCHIP in scene Y-EV, not a film
  exposure-to-density curve. It has 2..16 strictly increasing knots, authored
  displacement bounds and forced unit endpoint derivatives/extrapolation.
- V3 inherits the mild v2 tone knots unchanged. Secants are .9375 for EV -4..0,
  .9300 for 0..2 and .9000 for 2..4. These are interval averages, not instantaneous
  PCHIP derivatives. The span -4..4 maps to -3.65..3.76: 7.41 output stops.
- Unit-slope tails preserve unbounded scene data but do not supply physical
  density saturation or a final display shoulder. Those meanings cannot be
  inferred from monotonicity or the names of the end knots.
- Tone scales all three Oklab coordinates equally; homogeneity makes this a
  scene RGB exposure scaling. It preserves C/L at that stage, not final displayed
  saturation. The subsequent held-C lightness adjustment changes C/L and can
  change Y; it is an authored depth control, not optical density.
- Exposure weights remain anchored to exposed input. Re-selecting them from
  output tone would change the color contract and must not happen silently.
- The character ledger currently rejects nonidentity readout grading. The OCIO
  `Readout` helper has contrast/shadow/highlight capabilities, but their existence
  does not mean this candidate consumes them or has a stock-specific readout.
- ACES owns the complete display rendering, including tone, chroma/gamut mapping
  and encoding. There is currently no evidence of two complete display transforms
  or double sRGB encoding in this path. A mild look curve preceding ACES is not,
  by itself, a double-tone-mapping bug.
- No spatial microcontrast, grain, bloom or halation is active in this comparison.
  The overview uses AREA reduction before local response. Native-proxy crops and
  sampling checks are required before interpreting overview softness as acutance.

### Other Curves Already In The Repository

| Implementation | Coordinates and output | Reuse decision |
| --- | --- | --- |
| `MonotoneResponse` | Generic monotone scalar mapping with explicit tails | Reuse for bounded authored scene-look experiments; no new solver |
| `independent_material.cpp` | Qualified log10 effective exposure to nonnegative density, with support/evidence constraints | Keep as separate material evidence/control; do not inject density into scene RGB |
| Legacy `characteristic_curve.cpp` | Scene stops to bounded perceptual [0,1], with gamma/latitude, exponential ends and output limits | Reference only; not a drop-in scene-linear curve before ACES |
| OCIO `Readout` helper | Established linear-space grading before the pinned view | Alternative diagnostic arm after explicit ledger extension, not hidden extra grading |

The legacy curve's `d_min`/`d_max` are perceptual output bounds, not measured film
density despite their names. Its exponential joins match middle slope only when
the corresponding hardness is one; changing hardness changes the end-side join
derivative. No copying its controls without auditing their actual semantics.
Shipping implementation and profiles remain untouched.

### Retained Neutral Evidence

Read from `test-outputs/portra800-color-v3-20261127/color-atlas.json`; no new
renders. Independent D65 Y metrology; display Y is linear-light relative to
display white, not encoded sRGB or the ACES internal appearance coordinate.

| Input Y-EV | Input Y | V3 after tone Y | Identity display Y | V3 display Y |
| ---: | ---: | ---: | ---: | ---: |
| -4 | .011250 | .014339 | .000915 | .001520 |
| -2 | .045000 | .053440 | .013424 | .017929 |
| 0 | .180001 | .192920 | .100000 | .108472 |
| +2 | .720004 | .700316 | .369933 | .362697 |
| +4 | 2.880017 | 2.438641 | .723303 | .686703 |

This confirms lower-value lifting and upper-value compression by the authored
curve. It does not prove that the view alone causes the photographic rejection,
that every shadow is lifted, or that saturation is universally reduced. Color
responses and sampling must be isolated separately. No histogram exposure fit.

## Research And Formulation Choice

Sources checked 2026-11-27; reuse decisions below refer to documented techniques,
not copying implementation code or adding dependencies.

| Approach/source | Strength and limitation | Decision |
| --- | --- | --- |
| [PCHIP / SciPy reference](https://docs.scipy.org/doc/scipy/reference/generated/scipy.interpolate.PchipInterpolator.html) | Shape-preserving C1 interpolation; no automatic meaningful film curve; second derivative can jump | Reuse existing native evaluator, independently check derivatives/knots against the established formulation |
| [OCIO 2.6 grading](https://opencolorio.readthedocs.io/en/v2.6.0/api/grading_transforms.html) | Maintained contrast/pivot and tonal grading; RGB grading can affect color and is not sensitometry | Use existing pinned dependency as a comparison if curve-only diagnosis needs it; report all controls |
| [darktable filmic](https://docs.darktable.org/usermanual/development/en/module-reference/processing-modules/filmic-rgb/) | Explicit straight-line region, contrast and toe/shoulder transitions; a complete display renderer | Learn control separation; do not stack or port wholesale before ACES |
| [darktable sigmoid](https://docs.darktable.org/usermanual/5.6/en/module-reference/processing-modules/sigmoid/) | Established generalized log-logistic display mapping; per-channel and ratio modes have different color behavior | Alternative complete rendering experiment only, not an extra film layer |
| [ACES tone mapping](https://docs.acescentral.com/system-components/output-transforms/technical-details/tone-mapping/) and [chroma rendering](https://docs.acescentral.com/system-components/output-transforms/technical-details/chroma-compression/) | Maintained display-peak-dependent rendering, with its own tone/chroma response | Keep pinned as sole display renderer in first batch; measure its contribution, do not invert it to force a result |
| [Kodak Portra 800 E-4040, January 2025](https://www.kodakprofessional.com/sites/default/files/2025-07/e4040.pdf) | Product/process, characteristic-curve and sharpness evidence; not a unique finished scan | Use to constrain interpretation; do not turn density curves directly into display LUTs or invent off-neutral calibration |

No custom analytic curve solver, fitted inverse view, histogram-derived stock
contrast or spectral extension is proposed. Do not copy GPL application code into
the native renderer. If another formulation becomes necessary, research its
integration, license and actual gap first and obtain review before implementation.

## Proposed Curve Contract

Three different response domains must remain separately named:

1. **Material evidence:** `D_i(log10 H_i; process)` in effective records, with
   density units, zero/base-fog limits, direction, support and source evidence.
   Negative development increases density; reversal behaves differently. A
   scanner/print/transmission readout is necessary to obtain a positive image.
2. **Authored look response:** `e_out = F(e_in)`, with
   `e_in = log2(Y_in / .18)`. Output remains scene-linear; this represents intended
   developed/readout appearance compactly, not claimed physical negative density.
3. **Display rendering:** `RGB_display = V(RGB_look)`, the pinned complete ACES
   processor for the first batch. No second complete shoulder or encoding.

For a positive-Y tone-only control:

```text
delta = F(e_in) - e_in
RGB_tone = RGB_in * 2^delta
```

Exact black bypasses the logarithm. Signed channels are retained; nonpositive Y
uses the existing explicitly reported unsupported-color bypass, not a new floor.
No finite scene sample is silently clipped or used to infer missing highlight
brightness. Input placement, creative exposure and output EV stay separate.

### Own-Space Descriptors

| Descriptor | Meaning and required audit |
| --- | --- |
| Pivot exposure/output | Explicit input/output EV pair; brightness is not smuggled into contrast |
| Midtone slope | `dF/de` at pivot and measured over a declared middle interval; not physical density gamma |
| Straight-line extent | Exposure range where the intended middle slope is maintained within a declared tolerance |
| Shadow anchor | Output EV for a fixed lower input exposure; distinct from a nonzero black floor |
| Toe onset/width | Where the lower transition begins and over what exposure interval slope changes |
| Toe separation | Derivative and adjacent-step visibility through that transition, not merely a hardness label |
| Shoulder onset/width | Where upper tonal compression starts and its transition extent |
| Highlight separation | Derivative through bright exposures and viewed step separation, not automatic whitening |
| Tail policy/support | Declared valid shaping range and exact extrapolation outside it |
| Color-depth policy | Explicit chroma/lightness behavior accompanying tone, with neutral and hue controls |
| Evidence | Manufacturer-described, derived, authored or unknown; preserve source/process/readout assumptions |

For the first scene-look experiment, compile explicit authored knots into the
existing PCHIP; expose measured effective slopes/transition ranges rather than
claiming arbitrary knots guarantee independently adjustable slope and width.
All candidate controls must obey current native limits and analytic monotonicity
checks. Reject incompatible controls visibly rather than silently moving joins.

Keep current unit-slope tails for this bounded scene-look comparison. A finite
toe/shoulder-shaped look interval is not an asymptotic film-density response;
report the return to unit slope outside it. Physical material limits belong in
the material contract, and final display limits belong to the view. A different
tail policy requires a separately versioned implementation and tests.

No proposed slope, knot or black anchor is a Portra default yet. Start with
authored gentle/standard/firm contrast controls, named by their own response
descriptors. Select a stock interpretation only after composite appearance review.
Do not require all negatives and reversal stocks to share those selected values.

## Contrast, Chroma And Color Depth

The tone-only control scales RGB uniformly and therefore preserves chromaticity
and homogeneous Oklab C/L before later stages. It can nevertheless change final
viewed chroma because the view is nonlinear. Per-channel curves, held-C lightness
and chroma gains are distinct experiments, not equivalent saturation knobs.

First hold v3 hue/chroma/cast/lightness settings fixed and replace its old tone
curve, rather than layering another look curve over it. Also test tone alone on
neutral and colored ramps. Then audit whether selective lightness double-darkens
colors once the neutral contrast has body. Measure L, C, C/L, hue, Y and neighboring
color separation at input, tone, palette, depth, readout and display stages.

Color compression must retain useful differences rather than simply desaturating
everything. Do not derive a universal saturation multiplier from `F'`, automatically
bleach shoulder colors or enforce equal RGB on uncertain highlights. Any new
exposure-dependent chroma response needs its own declared controls and ablations.
No semantic skin exception: identical local coordinates receive identical response.

Print/scan-like creative readout and display rendering are separate responsibilities.
For the first test, readout grade remains identity. If OCIO grading is compared
next, extend the source/view-bound ledger explicitly with its processor identity
and controls; the current identity-only ledger must reject it until then. Do not
put already display-bounded RGB back through ACES. A replacement display renderer
is a separate review gate, not the default response to disappointing colors.

## Implementation Roadmap For Review

### CURVE-01: Diagnostics And Controlled Tone Candidates

Reuse native PCHIP and the guarded runner. Add curve value/first-derivative
reporting (including one-sided joins/tails), support/parameter provenance and
neutral/composite slope diagnostics. Independently verify analytic derivatives
with numerical differences and the established PCHIP reference, including the
intentional unit-tail endpoint policy. No new fit or curve family needed.

One six-variant batch: identity, unchanged v3, v3 with tone disabled, and v3 with
gentle/standard/firm replacement tone curves. Keep palette, placement, readout EV
and pinned ACES fixed. Use the same five RAWs and native-proxy crops. Quantify
exposure/pivot differences instead of silently brightness-matching candidates.
The actual candidate knots and resulting slopes must be recorded before rendering.

### CURVE-02: Composite Readout And Color Depth

Select or reject the tone formulation from ramps AND photographs. Audit held-C
lightness/chroma interactions using the selected neutral response. If the view or
readout is still implicated, compare existing OCIO grading as a separate bounded
arm with an explicit ledger revision, not another simultaneous stock retune.
No new color-depth formula or view replacement is approved by this design.

### CURVE-03: Spatial Response Only After Tonal Foundation

Reassess apparent detail after global tone improves. If needed, compare established
multiscale acutance/local-contrast techniques, with halo, skin, noise and sampling
tests before adoption. No large-radius clarity, dehaze or unsharp mask added to
conceal weak tonal design. Grain, bloom and halation stay separate.

### Gates And Stopping Rules

- Curves: monotonicity, first-derivative continuity, pivot accuracy, specified
  support/tails, exact disabled identity/black, finite signed/HDR handling and
  deterministic controls. A slope of zero must not be silently introduced.
- Composition: neutral ramp through every stage; local response independent of
  unrelated image content; source immutability; exact native trace/image parity.
- Color: hue wrap, neighboring-color separation, restrained neutral drift,
  uncertain-highlight controls, saturated red/yellow/blue/purple and warm low-chroma
  sweeps over exposure. Report clipping and gamut/view effects separately.
- Photographs: skin harshness, black crush, muddy foliage, gray skies, dull petals,
  chrome/lamps, banding and highlight color failures. Do not turn a deliberately
  dark night into daylight or claim recovery of an out-of-focus background.
- Preview: same physical crop/footprint at two proxy resolutions; record
  downsample-before/after nonlinear differences, not assumed commutation.
- Retain a curve only if it improves finished appearance across cases without
  introducing serious regressions. After one bounded revision, document unresolved
  conflicts and decide the next stage; do not repeatedly retune the flower alone.

Run native/reference/storage regressions for implementation, then actual-image
review. This documentation milestone introduces no executable change and claims
no new regression pass, new render or visual acceptance.

## Storage, Delivery And Open Decisions

First implementation batch: active build/shared research Python, sequential cases,
128 MiB session cap through `tools/research_storage.py run --output ... --limit-mib
128 -- COMMAND`, existing 1 GiB aggregate/5 GiB reserve. Keep compact curve/slope
reports and selected comparisons; prune regenerable PFM files after verification.
No new RAW copies, build tree, environment or C: artifact collection.

For this audit, only existing source/reports and online documentation were read;
no research producer was run and no test-output files were added. Documentation
links and neutral/secant arithmetic were checked. No service/startup change.

Decision requested: approve CURVE-01 using existing PCHIP and fixed ACES before
new palette, readout or spatial implementation. Open: authored curve response
targets, broader skin/mixed-light coverage, whether a creative readout is needed,
and how much depth adjustment remains appropriate after proper neutral contrast.
Physical exposure/density calibration and Canon sRAW input remain separate gaps.
