# Film Behavior Specification 01

2026-11-26. F1B design dossier. **Proposals, not implemented chemistry or an
approved custom solver.** Read with the [stock evidence atlas](stock-evidence-atlas-01.md)
and [evaluation protocol](film-behavior-evaluation-01.md).

## Purpose And Evidence Contract

Build a modular model in which color changes with the exposure received by a
material, its process and its readout. Do not layer a fixed look over a developed
Adobe-like photograph. Better photographs, consistent exposure behavior and
inspectable approximations are the goals, not novelty or spectral terminology.

Use the atlas labels per parameter: measured, manufacturer-described, derived,
authored and unknown. Each experiment must declare which effects are supported,
which are model hypotheses and which are intentionally creative. Accepting this
document authorizes recording ideas, not adopting their equations as a renderer.

The four anchor products span different questions: CineStill/5219 expose
illumination/process/transport ambiguity; Portra/E100 expose negative/reversal and
readout differences. Do not force all four into a common cinematic palette.

**Profile independence:** no material is defined by another named stock's contrast,
saturation or cast. Comparative review is commentary, not a rendering dependency.
The [material contract draft](material-contract-v1-draft.md) separates the response
operator from [fixed response-space descriptors](film-response-space-v1-draft.md).
These zones/pointers characterize behavior under declared conditions; they neither
uniquely recover chemistry nor substitute missing measurements with subjective tags.

## Quantities And Stage Ownership

| Quantity | Meaning / owner | Must not be confused with |
| --- | --- | --- |
| Scene RGB `x` | Immutable signed relative ProPhoto/D50 technical coordinates | Display RGB, nonnegative film-band energy or recovered spectra |
| Film normalization `a` | Declared bridge from decoder-relative scale to a reference exposure | Cross-camera calibration or image-median placement |
| Effective exposure `H_i` | Nonnegative exposure in modeled record i, from a qualified mapper | The same channel of working RGB, density or output lightness |
| Reference `H_ref,i` | Explicit stock/process/illumination reference per record | RAW clipping ceiling or automatic histogram anchor |
| Record exposure `e_i` | `log2(H_i / H_ref,i)` where H_i is positive | Output brightness or a median-relative shadow mask |
| Material state `m` | Typed effective density records or a qualified dye/layer basis | Encoded RGB; interchangeable Status A/M or CMY concentrations |
| Readout `R` | Explicit scan interpretation, optical printing or reversal transmission | A second development curve hidden in display encoding |
| Observation support | Provenance/estimate/invalid-domain evidence | Probability of correctness or recoverable source intensity |

```text
SceneInput + explicit film normalization / illumination assumptions
  -> qualified scene-to-effective-exposure mapping
  -> optical/return transport, if qualified in that representation
  -> local material response, with optional cross-record interaction
  -> typed negative OR reversal material state
  -> declared scan / print / transmission readout
  -> declared display mapping and encoding

Optional analysis -> diagnostics and explicit recommendations, not hidden stock edits
Creative material residual -> named, versioned material stage, disabled in controls
```

The physical ideal `H_i = integral(E(lambda) * s_i(lambda) d lambda)`, with E the
spectral radiant exposure and s the effective sensitivity, explains why overlapping
sensitivities matter. Its normalization/units must be declared; a photometric
lux-second axis is not automatically the same quantity. Our RGB observation does not determine
`E(lambda)` uniquely. An effective-band mapper is a declared approximation, with
its own domain; negative RGB cannot simply be relabeled as negative light.
Separate mapping error, material error, readout error and display limitation.

With a qualified spectral density, `T(lambda)=10^(-D(lambda))` relates density to
transmission. A dye-basis approximation could use
`D(lambda)=D_base(lambda)+sum_j(c_j*d_j(lambda))`; it requires an identified basis
and concentration interpretation, neither supplied by arbitrary RGB/status curves.
An optical print then filters a declared illuminant through this transmission
before exposing another material. A scanner has its own illumination/sensitivity
and interpretation. Reversal viewing uses transmission under declared light.
These distinctions explain why final saturation/compression cannot be assigned
to the camera film alone. A three-record diagnostic readout remains authored
until its relationship to such measurements is qualified.

For constant incident spectrum within the modeled reciprocity regime, changing
film exposure by delta EV multiplies every H_i by `2^delta`. Development is
nonlinear and need not preserve superposition. Upstream light transport should.
At H_i = 0 use a declared curve limit, not an unreported epsilon exposure. Sensor
clipping/estimated highlights remain uncertain, however plausible the final color.

## B1: Continuous Exposure-Dependent Hue Trajectories

**Observable:** a colored patch moves through hue, chroma and brightness as
exposure rises. Different colors need not follow the same path or compress at
the same exposure. Hue is unavailable near neutral/black, not an arbitrary angle.

**Stage/evidence:** effective-band mapping, nonlinear development and readout all
contribute. Published characteristic/sensitivity data constrain parts of this
chain, but do not identify its complete off-neutral response. See atlas P4/E1.

**Inputs/proposal:** hold a record-ratio vector `r` fixed and evaluate
`H(t) = 2^t * H_ref * r`, then `m(t) = F(H(t), process)`, then `y(t) = R(m(t))`.
This is an exposure trajectory, not an assertion about a particular curve shape.
Start with independent monotonic effective-record functions; use separate
increasing-negative and decreasing-reversal controls with their own conventions.

**Cost:** a fixed number of curve/table evaluations per pixel; offline small-grid
trajectory inspection. No image-sized spectral buffers or per-pixel inverse fit.

**Failures/tests:** three-zone seams, hue wrap discontinuities, unexpected hue
reversals, destroyed skin separation, hidden clipping and extrapolated tails.
Inspect continuity and neighboring trajectories at material and readout stages.
Hue reversals are review flags, not universally forbidden film behavior.

## B2: Color Compression And Remaining Response

**Observable:** neighboring input colors may become less distinguishable as
exposure changes. Distinguish four operations: less chroma at fixed appearance,
pairwise color convergence, hue migration, and display-gamut compression. They
are not interchangeable and may occur at different stages.

**Stage/evidence:** nonlinear record responses and the subsequent readout provide
a mechanism worth testing. A universal rule that all film highlights desaturate
is not established. Negative density and reversal transmission require separate
interpretation; display compression is not proof of material compression.

**Inputs/proposal:** diagnose finite differences of F and of `R o F`. For nearby
exposures `H` and `H + dH`, inspect `F(H+dH)-F(H)` before interpreting final color
distance. A local response Jacobian `J_ij = d m_i / d e_j` describes sensitivity
and cross-record influence; it is a diagnostic, not a new solver.

Test whether slopes and distance to *qualified* curve limits explain convergence
before adding a compression control. Do not infer chemical exhaustion from the
last point of a truncated chart. If response capacity is authored, label it so.

**Cost:** offline finite differences on compact grids. Runtime independent curves
or bounded coupled evaluations; no need to calculate a Jacobian for every pixel.

**Failures/tests:** flat color plateaus, neon clipping, false hue inversions,
over-compressed skin and invalid division by tiny neutral/black distances. Report
absolute separations alongside normalized ratios. Compare material, pre-gamut and
display output; do not hide a failed material model with a stronger gamut map.

## B3: Cast, Crossover And Illumination

**Observable:** a neutral ramp may drift in color, and an off-neutral patch may
shift differently. Separate neutral-axis drift, hue-dependent displacement,
illumination mismatch, development changes and readout balance.

**Stage/evidence:** differing responses plus readout can generate exposure-dependent
imbalance. The atlas does not establish universal warm highlights/cool shadows.
A scan's apparent cast is not automatically a coating characteristic.

**Inputs/proposal:** establish reference neutral exposure `H_n(t)=2^t*H_ref` and
its material locus `m_n(t)=F(H_n(t))`. Compare off-neutral trajectories against
that locus. The locus need not have equal numeric density channels, and preserving
it does not mean forcing its final readout to RGB white at every exposure.

Keep technical WB already applied to SceneInput separate from user correction,
assumed film illumination and readout balancing. A tungsten/daylight hypothesis
needs explicit normalization and declared approximation; do not reverse camera WB
and claim that the original incident spectrum has been recovered. Mixed lighting
cannot generally be represented by one color temperature.

**Cost:** per-record curves plus fixed readout; neutral-locus tables offline.
Optional user correction is explicit, not a scene-dependent optimization.

**Failures/tests:** double WB, blanket teal-orange rendering, balancing away a real
cast, or pushing a valid colored highlight toward white. Sweep neutral and colored
controls under fixed lighting assumptions; vary readout balance independently.

## B4: Cross-Record Development Interaction

**Observable:** changing exposure in one effective record changes the developed
response of another, beyond input sensitivity overlap. This is distinct from
spatial color bleeding and from a fixed RGB output mixing matrix.

**Stage/evidence:** manufacturer-described modifier chemistry motivates study;
the pinned SC implementation is an established approximation precedent. Neither
source identifies our off-neutral coefficients. Do not rebrand old crosstalk knobs
as physical coupling or treat effective status records as isolated physical layers.

**Inputs/proposal:** compare independent `m_i=f_i(e_i)` against an explicitly
bounded, local coupled response. Preserve the supplied reference neutral curves:
the complete coupled operator must agree with those curves along H_n(t), either
through documented neutral compensation or another reviewed construction. Adding
coupling on top of already-developed neutral curves without this check can count
the same contrast behavior twice.

A useful *hypothesis*, not a chemistry derivation, is an off-neutral correction
`m = m_base + g_theta(e)` constrained to vanish on the reference neutral locus.
It demonstrates the desired boundary, not a selected functional form. Distinguish
this effective-record residual from an actual layer-inhibition simulation; the
latter needs a qualified state representation and additional evidence.

**Cost:** fixed small-vector operations or a compact local table. Unknown
coefficients are disabled, not fitted to one RAW. No coupled inverse solver.

**Failures/tests:** altered neutral curves, nonphysical record bounds, unstable
slopes, double counting, and treating reversal as a sign-flipped negative. Use
mixed-record controls, response derivatives, zero-coupling equivalence and held-out
colors. Limit parameter count before attempting fit/identifiability analysis.

## B5: Spatial Interaction And Secondary Exposure

**Observable:** neighboring exposures may interact through optical scattering or
development-related adjacency. These need different stage ownership and support.
There is no justification for making an object glow because its output is orange.

**Stage/evidence:** keep the exposure-first halation reference separate from local
material behavior. Possible development adjacency remains an evidence-dependent
extension, not an automatic feature of cross-record coupling. Grain and lens bloom
also remain separate. Historical remjet and current undercoat are distinct cases.

**Inputs/proposal:** future optical transport uses qualified exposure bands,
physical-frame geometry, nonnegative normalized kernels and bounded return energy.
Develop direct and returned exposure together. A local development-neighborhood
model would instead need a suitable development state and its own evidence; do
not reuse an optical blur kernel merely because it is available.

**Cost:** spatial passes and buffers can dominate local color evaluation. Start
disabled; require chunk/halo and resolution tests before integration.

**Failures/tests:** sign-wide glow, dark rims, detached outlines, purple wash,
uncertain-core whitening and preview-dependent spread. Test impulse, edge, uniform
field, source-area scaling and physical spread across resolutions. Uniform density
change may be legitimate; an artificial boundary halo is not. Record support from
observed and estimated sources separately, not invented confidence probabilities.

## B6: Exposure, Development, Readout And Time

**Observable:** more exposure, altered development and scan compensation can all
change brightness while producing different color and contrast behavior.

**Stage/evidence:** manufacturer process/exposure guidance supports distinguishing
these operations (atlas C8/K19/E1). It does not supply every push/pull, reciprocity
or aging response. Shutter metadata is not measured exposure at the film plane.

**Inputs/proposal:** keep independent controls for exposure scale, process identity
and readout settings. Define `F(H; process)` separately from `R(m; settings)`.
Changing EI is a metering/exposure decision; push processing is not an EV multiply.
Initially support only each audited reference process. Outside a source's stated
time regime, mark reciprocity behavior unsupported rather than inventing a cast.
Fog/aging/temperature require separate evidence or a named creative approximation.

**Cost:** reference-process tables are cheap; additional processes increase data
and qualification costs. Do not implement a chemistry simulator to fill that gap.

**Failures/tests:** confusing EI with measured ISO, universal push gamma, hidden
readout exposure matching, and fabricated age/long-exposure colors. Compare the
three operations separately and record unsupported process/time combinations.

## B7: Creative Response Surface And Bounded Residual

**Observable:** deliberately authored exposure-dependent hue migration or color
separation, beyond what the measured control currently explains.

**Stage/evidence:** this is our creative proposal, not a measured stock feature.
Name/version it separately from the reproduction control. A creative material can
be valuable without claiming exact CineStill, VISION3 or laboratory chemistry.

**Inputs/proposal:** describe a smooth response in exposure and two independent
record-ratio coordinates. If presenting it as exposure/hue/chroma, explicitly
define those coordinates, periodic hue and the undefined-hue neutral region. Do
not assume display HSV is a physical film coordinate system.

Candidate residual form `m_theta = m_base + b(e,r) * g_theta(e,r)` needs a bounded
envelope, reference-neutral preservation, valid material range and reviewed tail
policy. Default residual strength is zero. No coefficient values, spline family,
fit routine or training target are selected here; those require model review.
The envelope must not be presented as measured response capacity.

**Cost:** low-dimensional table or fixed analytic evaluation is the intended
runtime class. Cache by material/process/mapping/illumination identity, not by
scene histogram. Keep material and readout caches distinct; no opaque whole-look
LUT containing exposure, spatial effects, print and display transforms together.

**Failures/tests:** attractive but unfaithful stock labeling, neutral singularities,
seams, tail explosions, color-order collapse and nonzero changes at zero strength.
Require atlas/photographic evidence that it adds something beyond simpler curves
and coupling. No fit on the same controls used as the acceptance set.

## Feature Contract And Boundaries

The [stock atlas](stock-evidence-atlas-01.md#feature-availability-and-missing-evidence)
maps availability. The future material boundary minimally needs immutable samples,
mapping/normalization identities, process/product generation, typed material output,
explicit readout and domain/support diagnostics. These are conceptual requirements,
not additions to the implemented native API or a new wire schema.

The 16-exposure/13-hue/8-chroma occupancy and existing color/spatial summaries are
potential diagnostics, not a prerequisite for evaluating a fixed material. Qualify
working space, signed/zero-lightness validity, exposure reference, tails, geometry
and pixel revision before using them. A histogram does not supply local spectra,
absolute exposure, physical layers, source identity or dye concentrations.

The same valid local input must receive the same local material result when an
unrelated region is replaced. Explicit readout automation or spatial interactions
must be separately enabled and reported if they intentionally break this property.

## Decisions, Open Issues And Rejected Shortcuts

1. Document independent response, coupling and residual as separate candidates.
   Start with Portra/E100 controls; include tungsten-stock hypotheses without
   claiming their calibration. The evaluation protocol defines the next gate.
2. Resolve mapping/signed-domain behavior and film normalization before claiming a
   complete photographic renderer. Do not reopen the rejected matrix or parked
   spectral solver under new names.
3. Off-neutral data, readout calibration, generation-specific transport and
   parameter identifiability remain open. Missing measurements must stay visible.
4. No generic all-stock highlight desaturation, forced teal-orange crossover,
   scene-histogram stock retuning, red-object promotion or late screen-blend glow.
5. No app/default/preset/installer changes, new dependency, endpoint or public API
   in this documentation milestone. Implementation and novel-model approval remain
   separate. Source-grounded ideas are not automatic implementation mandates.
