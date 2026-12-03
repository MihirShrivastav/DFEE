# Stock Character Space: Technical Axes V1

Status: **measurement contract and current parameter coordinates**. This is
not yet a measured behavioral map of 33 real film stocks. It defines the axes
needed to build one without confusing stock parameters, output appearance and
physical film measurements. The companion [stock inventory](stock-character-map.md)
is a research shortlist, not a substitute for these coordinates.

## 1. The Three Spaces

1. **Control space** `p`: authored FilmLab profile coefficients. These are known
   today, but coefficients interact and do not have the same perceptual effect
   on every image. Their distance is not a film-look distance.
2. **Behavior space** `B(p, condition)`: outputs of defined probes passed through
   FilmLab with fixed settings. These are measurable engine properties, not
   measurements of chemical film.
3. **Reference space** `R(stock, condition)`: observations of actual film or
   digitized measurements, tagged by process, illumination, generation, scan,
   uncertainty and provenance. `R` is presently sparse. It must not be filled
   with `B` or assumed equal to a manufacturer's film-density curve.

The goal is to choose `p` such that `B` produces the intended photographic
character under declared conditions and agrees with available `R`, subject to
the limitations of the input and the evidence. This does not require the
implementation to simulate chemistry. An established color space is used for
measurement; it is not a mandate to implement a novel color solver.

## 2. Fixed Conditions And Notation

An axis value is valid only alongside a **condition record**: stock/profile
hash and code version; input domain and transform; white balance; exposure
normalization; stock strength; development/readout; viewing transform and output
gamut; grain/light/detail settings; sampling resolution; and scene/patch origin.
Record whether values came from a synthetic probe, image crop, film measurement
or scan. Missing conditions mean the coordinate is not comparable.

Define relative input exposure `e = log2(Yin / Yref)` in stops, using a declared
linear input luminance `Yin` and `Yref = 0.18` in the probe input space. This is
a **reference probe coordinate**, not a statement that FilmLab's existing
developed RAW is scene-linear or represents actual lux-seconds. The real app's
adapter must explicitly convert or construct the declared probe input, and its
stock exposure control must be recorded separately. No automatic image median
placement. For currently display-referred V1 input, either define a distinct
developed-input probe protocol or mark this scene-input protocol unsupported;
never silently relabel encoded RGB as linear scene luminance.

For output color diagnostics, decode the specified display RGB to linear,
convert through XYZ D65 to [Oklab](https://bottosson.github.io/posts/oklab/),
then define `C = sqrt(a² + b²)` and `h = atan2(b, a)` in degrees modulo 360.
These are perceptual diagnostic coordinates, not physical dye density. Oklab
is approximate, especially at extremes. Evaluate pre-view or extended-range
values only when the transform and its domain are explicitly specified. Do not
clip or gamut-map silently; report out-of-gamut and clipping separately.
Near-neutral hue is undefined: report `h`/hue displacement only when both
input and output chroma exceed the declared epsilon, initially `C >= 0.01`.

Where output linear luminance `Yout` is used, define `q = log2(max(Yout, eps))`
with `eps = 1e-6` and report floor-clamped samples separately. Avoid taking a
logarithm of signed or nonfinite input: retain counts and exclude those samples
from axes that require positive luminance, not from a separate robustness test.

## 3. Tone And Exposure Axes

Probe neutral patches at `e = -6 ... +6 EV` in 0.25 EV steps, with spatial
effects off and a fixed readout. Sample output luminance and neutral Oklab at
each point. A probe's unclipped input gamut and the output ceiling are recorded.

| Axis | Definition / unit | Interpretation and validity |
| --- | --- | --- |
| `T.mid` | `dq/de` at `e=0`, output log2 luminance per input EV | Midtone contrast around a declared reference; compute with a centered finite difference. |
| `T.slope(e)` | `dq/de` as a curve, unitless | Contrast distribution across exposure, including negative/non-monotonic regions. Do not summarize by gamma alone. |
| `T.toe50` | Lowest-exposure point where `T.slope(e)` rises through 50% of `T.mid`, in EV | Search below 0; undefined if no crossing, no reliable `T.mid`, non-monotonic or sampled range insufficient. |
| `T.shoulder50` | First point above 0 where `T.slope(e)` falls through 50% of `T.mid`, in EV | May be censored by clipping or input/output range; it is not measured film latitude. |
| `T.black`, `T.white` | Observed output linear `Y` at the two probe endpoints | Endpoint values, not necessarily true asymptotes or physical film D-min/D-max. |
| `T.dynamic` | Consecutive EV range with positive slope >= 10% of `T.mid` | Describes this bounded rendered probe only; report excluded floors/ceilings and any non-monotonic sections. |
| `T.highlight-color` | Neutral-axis `a(e), b(e)` and RGB channel-clipping fraction at upper EVs | Separates highlight color behavior from brightness roll-off; no inference about original clipped sensor light. |

Compute slopes using a documented finite-difference step and interpolation;
report repeated-sample tolerance and all censored coordinates. Physical film
sensitometry uses density against log exposure; Kodak's
[glossary](https://www.kodak.com/en/motion/page/glossary-of-motion-picture-terms/)
defines that measurement. A displayed `Yout` curve is **not** a densitometer
reading. Material density charts, if available, get separate physical axes with
their own process and units.

## 4. Color And Compression Axes

Use Oklab input patches with nominal hue centers `0, 30, ... 330` degrees and
chroma levels `0.02, 0.05, 0.08` at `Yref`, then scale the corresponding linear
RGB by `2^e` for `e = -4, -2, 0, +2, +4`. Inverse-Oklab conversion and
reference-white adaptation are part of the protocol. Keep only physically valid,
nonnegative input RGB samples; report out-of-domain points rather than clipping
them into the grid. Stronger `C` levels are optional but must identify their
input gamut and validity. These numeric samples are proposed test coordinates,
not known perceptual equivalences or actual scene colors.

Use the same patch's **zero-stock/identity output under the same readout** as
the comparator, not raw input coordinates mixed with display output. Let
`(L0,C0,h0)` denote that comparator and `(Ls,Cs,hs)` the stock output. If the
identity mode cannot isolate the stock stage, record that limitation; do not
claim these differences uniquely isolate film from the shared readout.

| Axis | Definition / unit | What it answers |
| --- | --- | --- |
| `H(e,h,C)` | `wrap180(hs - h0)`, degrees | Hue displacement relative to identical identity/viewing path. Undefined near neutral. |
| `C.ratio(e,h,C)` | `Cs/C0`, unitless, only for `C0 >= 0.01` | Colorfulness gain or reduction, not by itself evidence of compression. |
| `L.delta(e,h,C)` | `Ls - L0`, Oklab lightness units | How the same color becomes lighter or darker in the declared readout; not physical dye density. |
| `C.slope(e,h,C)` | Local `dCs/dC0` from neighboring input-chroma samples | Strong-color restraint when slope decreases at high chroma; include raw `Cs` and valid interval. |
| `H.jac(e,h,C)` | Local `dhs/dh0`, circular derivative | Neighboring hue convergence below 1, expansion above 1; report hue wrapping and validity. |
| `P.pair(e)` | Oklab Euclidean separation of two output hues divided by their identity separation | Actual neighbor distinction including lightness/chroma, not merely hue angle. Undefined when denominator is too small. |
| `C.cross(e,h,C)` | Change in `H`, `C.ratio` and `L.delta` across exposure | Distinguishes exposure-dependent behavior from a constant hue tweak. |
| `Gamut` | Fraction of probe samples out of target gamut and each channel at output limits | Separates stock response from display gamut compression and clipping. |

Use angular differences with wraparound; do not average +179 and -179 as zero.
ACES documents [display-gamut compression](https://docs.acescentral.com/system-components/output-transforms/technical-details/gamut-compression/)
and [chroma compression](https://docs.acescentral.com/system-components/output-transforms/technical-details/chroma-compression/)
as distinct operations. Neither a clipped RGB value nor a lower global saturation
alone proves film-like palette cohesion.

## 5. Crossover, Grain, And Spatial Axes

| Axis | Probe / units | Qualification |
| --- | --- | --- |
| `X.a(e)`, `X.b(e)` | Oklab `a,b` of neutral output minus identity at each EV | Neutral-axis cast as a vector. Use signed values, not labels such as warm/cool alone. |
| `X.slope(e)` | Derivatives `dX.a/de`, `dX.b/de` | Crossover rate and direction, not a semantic skin or object mask. |
| `X.family(e,h,C)` | The color response surfaces in section 4 versus EV | Off-neutral response is not implied by a neutral cast. |
| `G.rms(e)` | RMS linear-light luminance residual of grain-on minus matched grain-off, over repeated seeds | Fix output resolution, sampling and crop. Report image-noise and JPEG effects separately. |
| `G.psd(e,f)` | Azimuthally averaged 2D residual power spectral density against spatial frequency | Declare units in cycles/pixel or cycles/mm only if a physical frame mapping is defined. Include anisotropy separately. |
| `G.rgb(e)` | Cross-channel residual correlation matrix | Record luminance/chroma character; report seeds, masks and sampling. Not a film-layer measurement. |
| `G.scale` | Resolution, frame format, pixel pitch or frame-relative scale, preview/export pathway | A fit preview cannot establish native grain. Compare matched sampling and same seed where supported. |
| `S.return(r)` | Grain-off point/edge output difference with and without halation against distance `r` | Specify geometry, source intensity, colors and area; separate halation from bloom. Do not assume every bright object is a source. |
| `S.bloom(r)` | Corresponding bloom-only profile | Report separately from halation, never merge as a single glow coordinate. |
| `M.color-to-tone(h,e)` | Monochrome output `Y` or `L` for matched-color patches, minus neutral comparator | Declare input luminance, filter, developer/print and readout; report color axes as not applicable. |

Kodak's [granularity explanation](https://www.kodak.com/content/products-brochures/motion-picture/KODAK-TRI-X-7266-technical-information.pdf)
uses a 48-micrometer densitometer aperture and film density. `G.rms` above is
an image-domain diagnostic and must not be equated with Kodak RMS granularity.

## 6. Current Measured-From-Profile Coordinates

The following are **actual authored YAML values**, read from the current V2
stock files. They establish a reproducible control-space starting point only.
They are not the `B` axes defined above, not equivalent physical units, and
not an objective measure that one stock is more or less authentic. Changes in
solver, strength, input, or stage ordering can change their visible effects.

| Control path | Superia 400 | Kodachrome 64 | Unit / caution |
| --- | ---: | ---: | --- |
| `characteristic_curve.gamma` | 1.22 | 1.38 | Authored curve control; not measured midtone slope `T.mid`. |
| `characteristic_curve.latitude_stops` | 9.3 | 7.4 | Authored renderer parameter; not measured film dynamic range. |
| `characteristic_curve.toe_onset` | 3.4 | 2.15 | Authored control; not `T.toe50`. |
| `characteristic_curve.shoulder_onset` | 4.4 | 1.8 | Authored control; not `T.shoulder50`. |
| `density.strength` | 0.42 | 0.70 | Renderer coefficient; not optical density. |
| `compression.strength` | 0.65 | 0.74 | Renderer coefficient; not `C.slope`. |
| `compression.crosstalk` | 0.12 | 0.18 | Renderer coefficient; not measured film coupling. |
| `hue_chroma_gain.red` | 0.02 | 0.14 | Authored red-family gain; not `C.ratio` or degrees. |
| `crossover.shadow_cast_a` / `b` | -0.12 / -0.08 | -0.01 / -0.04 | Internal controls; not Oklab `X.a` / `X.b`. |
| `crossover.highlight_cast_a` / `b` | 0.04 / 0.07 | 0.05 / 0.08 | Internal controls; not output cast measurements. |
| `grain.strength` / `size` | 0.28 / 0.38 | 0.20 / 0.25 | Authored default controls; not measured grain RMS or grain size. |
| `halation.strength` | 0.05 | 0.015 | Authored coefficient; not measured return-energy fraction. |

Source: [Superia profile](../../profiles/stocks/superia_400.yaml) and
[K64 profile](../../profiles/stocks/kodachrome_64.yaml). Record file hashes
and resolved controls when producing an actual map, as user edits and automatic
resolution can change what the renderer applies. Neither the correlated-grain
option nor K64 grain has been fully qualified as a stock default.

## 7. Similarity And Anchor Choice

Store the response as a vector/tensor of axis samples plus their conditions,
uncertainty and validity mask. For a *specific task*, choose axis groups and
weights before comparing stocks. Standardize each axis by a declared meaningful
scale (not by the current population's arbitrary range), compare circular hue
with angular distance, and calculate distance only on mutually valid samples.
For an axis group `g`, a candidate diagnostic is
`D_g² = sum(w_i * (delta_i / scale_i)²) / sum(w_i)` over jointly valid `i`;
this is an authored ranking, not a perceptual or physical law. Report per-group
distances, sample coverage, conditions and missing axes alongside the result.
Require an explicit minimum coverage set before calling anything a neighbor.
Avoid a global score that hides a major disagreement in reds, highlights or
grain. Never treat missing values as zero or infer them from a product name.

Pick references per axis: a near match in `T.slope(e)` does not justify copying
`H(e,h,C)`, `X(e)`, grain or halation. Cross-process comparisons may be useful
as **output-look** comparisons only when the full readout is declared; they do
not mean a reversal curve is a negative's physical curve. Each new stock gets
an independent target and may deviate freely from every anchor.

## 8. Work Needed To Populate The Map

1. **Qualify the current input path.** Identify an injection point that can
   represent the test domain without a hidden Adobe/develop or view transform;
   if unsupported, define and label a separate developed-input protocol. Do not
   claim a scene-referred test while using encoded TIFFs.
2. **Extend the developed-input probe runner** in `tools/stock_character_probe.py`.
   The first implementation uses the shared preview path and a tested Oklab
   conversion. Its 8-bit JPEG samples, five exposure levels and remaining gaps
   are documented in [measurements 01](stock-character-measurements-01.md).
3. **Measure Superia and K64** at identical settings: neutral ramp, exposure
   by hue/chroma grid, neighbor pairs, grain-on/off and halation/bloom isolation.
   Review charts and actual photographs for disagreement; validate preview and
   export. Publish measured values with their full conditions.
4. **Research real-film targets** independently from manufacturer sheets and
   attributed scans. Record source confidence and distinguish measured
   sensitometry from subjective photographic observations.
5. Add other stocks only after sufficient independent evidence, with confidence
   and gaps. Select further anchors based on the measured unexplored dimensions,
   not a manufacturer's product-family hierarchy.

Section 6 records authored profile values. The first measured response samples
are in [measurements 01](stock-character-measurements-01.md). This document
changes no stock, output or engine behavior.
