# Positive Readout And Curve Support Review 01

2026-11-26. Research/recommendation following [Implementation 04B](implementation-04b.md).
**For user review before implementation. No rendering/default/profile changes.**

Execution update: the user approved this batch; [Implementation 05](implementation-05.md)
records implemented source/optical controls and stop-condition findings. It supersedes
the implementation status below, not the separation of stages or evidence labels.

## Recommendation

Keep the accepted numerical controls. Do not repair their appearance with a common
contrast exponent, an inverse neutral curve or automatic per-image balancing.
Separate two missing contracts: material-to-optical representation, and optical
readout-to-display. Start with an **E100 transmission reference**, then evaluate
a **negative-to-paper reference** using a complete, internally consistent existing
model. Neither may reinterpret our current status records as isolated dye amounts.

For curve coverage, audit all original plotted support first. Keep strict missing
data authoritative. If a practical preview extension is evaluated, version and
label it separately; do not make it measured chemistry or silently change support.

## What Was Checked

Inspected the existing material evaluator, two experimental profiles, current RAW
runner and parked `DensityReferenceOutput`. The parked implementation inverts
individual curves into equivalent exposure and a common response; bringing it
back would erase part of the behavior now being tested. Do not reactivate it.

Reviewed primary upstream source at the already selected spektrafilm commit
`3bb2c2d2801ff68b92019cf1dbcbb133d60832bc`; inspected profile JSON in memory only.
No new package checkout, profile adoption, environment or bulk artifacts.
Also reviewed darktable's maintained negative-inversion documentation/source,
SciPy's interpolation documentation and the two pinned Kodak datasheets.

## Established Approaches And Fit

| Approach | Actual inputs | Fit to our present state | Decision |
| --- | --- | --- | --- |
| Spectral transparency projection/viewing | Spectral density basis, base, compatible amounts, illuminant and observer | Status A records alone are insufficient; E100 supplies useful dye-shape evidence | Recommended first optical reference, after basis/data audit |
| Negative exposure of photographic paper | Qualified negative spectrum, enlarger/filters, paper sensitivity/development and readout | Negative Status M records are not the negative spectrum; paper is a separate material | Recommended second comparison using one complete existing reference |
| Profiled RGB negative inversion / virtual paper | Actual profiled scan RGB, substrate/density scale and chosen print parameters | Our effective records are not an observed scanner image | Useful established comparison, not a direct adapter |
| More contrast or inverse-neutral correction on current diagnostic | Authored record coordinates | Cheap, but does not resolve the missing optical basis | Reject as a physical fix |
| A new spectral inverse solver | Additional priors and calibration assumptions | Not needed to begin the audited reference experiment | Not proposed or approved |

### Optical Readout Reference

The pinned spektrafilm [scanner stage](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/src/spektrafilm/runtime/stages/scanning.py)
forms wavelength-dependent density from a profile basis/base, illuminates the
result and integrates with observer functions before output color conversion.
It also contains black/white correction, gamut handling and scanner effects;
those are separate policies, not inherent dye absorption. Reuse the optical
calculation as a reference only after identifying its inputs; initially disable
or separately report all discretionary normalization and optical/display effects.

Conceptual separation, not a prescription to fit new coefficients:

```text
compatible material amounts a_j
  -> D(lambda) = D_base(lambda) + sum_j a_j * d_j(lambda)
  -> L_out(lambda) = L_view(lambda) * 10^(-D(lambda))
  -> XYZ = k * integral L_out(lambda) * observer(lambda) d lambda
  -> declared output/view conversion
```

Our `effective_status_A/M` vectors are not automatically `a_j`. A densitometer
integrates transmitted light with its own spectral weighting and takes a logarithm;
the resulting three numbers are not the three dye coefficients. Do not put them
into the sum merely because both arrays have three channels. Any bridge must
reproduce its declared source densitometry, state its domain and retain uncertainty.

### Negative And Paper

The upstream [printing stage](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/src/spektrafilm/runtime/stages/printing.py)
illuminates spectral negative density through an enlarger, integrates against
paper sensitivities and develops the paper separately. Exposure compensation and
reference normalization are explicit operations there. Do not inherit them unseen
or assume its defaults constitute stock calibration.

For our contract, enlarger exposure/filtering changes paper exposure, not negative
development. Paper reflection readout must declare reflectance/density geometry;
it is not automatically the same physical transmission measurement as a slide.
Choose one declared paper/process reference first, not all possible film/paper pairs.

### RGB Inversion Alternative

Darktable [negadoctor](https://docs.darktable.org/usermanual/development/en/module-reference/processing-modules/negadoctor/)
operates on scans and separates substrate, corrections and print properties.
Its [source](https://github.com/darktable-org/darktable/blob/master/src/iop/negadoctor.c)
describes a Cineon-inspired profiled-RGB inversion with paper-grade controls.
It is an established practical reference, but feeding it our record densities as
if they were camera/scanner RGB would introduce an unqualified conversion.
The source link is a review snapshot, not an adoption pin; pin bytes/license first
if selected for execution. No code is copied or adopted by this review.

## Data Audit And Concrete Gaps

### E100

The pinned [August 2018 E-4000](https://www.kodakprofessional.com/sites/default/files/wysiwyg/pro/resources/e4000_ektachrome_100.pdf)
contains Status A characteristic curves, spectral sensitivity at E.N.D.1.0 and
three spectral dye curves normalized together for visual neutral density 1.0
under a 5000 K viewing source. They are representative product-chart data, not
our camera's calibration, batch measurements or a complete exposure-dependent
spectral model. Current fixtures contain the first two, not the dye curves.

Next audit: transcribe the complete plotted characteristic support and dye curves
with original axes/normalization, check base information, spectral support/tails
and densitometer weighting availability. A chart normalization is not permission
to treat each dye curve's amplitude as an independent measured exposure response.

The pinned upstream [E100 profile](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/src/spektrafilm/data/profiles/kodak_ektachrome_100.json)
has processed channel/base spectra and density models, with CC BY-SA 4.0 metadata.
It declares D55 reference illumination, D50 viewing and sensitivity-density-over-
minimum 0.2. Our audited plot instead states E.N.D.1.0. This is an unresolved
convention/provenance difference, not proof that upstream is wrong. Its broad
datasource attribution does not establish an exact source-PDF hash or generation.
Do not splice its spectra into our curves or label them an exact measured match.

### Portra

The pinned [January 2025 E-4050](https://www.kodakprofessional.com/sites/default/files/2025-07/e4050.pdf)
provides Status M curves and sensitivity, but its spectral-density plot identifies
minimum density and a midscale neutral, rather than three separated dye spectra.
Those constrain a candidate basis; they do not uniquely specify its off-neutral
absorption. Additional qualified data or a declared existing reconstruction is
needed. E100 dyes must not be substituted for Portra's missing separation.

The upstream [Portra profile](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/src/spektrafilm/data/profiles/kodak_portra_400.json)
targets `kodak_portra_endura`, declares D55 reference /
D50 viewing and includes processed channel/base spectra. It is a candidate complete
reference chain, not a measurement of our experimental material. Audit that paper's
process, source data and licensing together rather than selecting its contrast
because the current diagnostic looks flat.

## Curve-Support Policy

Current Portra samples cover log H [-3.44,0.56]; E100 covers [-2.8,0]. These are
**our transcribed sample extents**, not yet a demonstration that every published
vector endpoint was retained. First recover/audit the full plotted support with
per-record endpoints. Keep reference exposure and previous fixtures unchanged;
additional source-derived coverage gets a separately versioned fixture.

| Policy | Use | Limitation |
| --- | --- | --- |
| Strict published-domain PCHIP | Authoritative reference, retained | Incomplete images are honest but unsuitable as finished previews |
| More source-derived plotted samples | First implementation priority | Cannot invent the response beyond the actual curve |
| Constant endpoint hold | Optional, separately labeled preview comparison | Flat tails lose detail and have slope discontinuity; endpoint is not proven D-min/D-max |
| Unbounded PCHIP extrapolation | Reject | Boundary polynomial continuation is not film behavior |
| Fitted asymptotic toe/shoulder | Defer | Requires physical limits/constraints and separate review; no automatic new solver |

[SciPy's PCHIP documentation](https://docs.scipy.org/doc/scipy/reference/generated/scipy.interpolate.PchipInterpolator.html)
separates interpolation from optional boundary-polynomial extrapolation. Our
strict `extrapolate=False` choice remains correct for source qualification.
Upstream [fast interpolation](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/src/spektrafilm/utils/fast_interp.py)
uses endpoint holds outside its axis. That established implementation choice is
not evidence those endpoints are measured infinite-exposure limits.

If endpoint hold is later approved, keep source-supported and preview-extended
outputs/statuses separate. Count below/above/unknown-zero cases, retain the strict
mask and compare join derivatives, chroma, hue and lost detail. A prettier complete
image cannot override the authoritative missingness result. Film EV stays upstream;
neither support nor exposure may silently depend on each image's histogram.

## Proposed Batched Implementation

For approval, one bounded batch with staged stop conditions:

1. **Source coverage and basis audit:** full E100/Portra vector extents; E100 dye
   chart/base/normalization; upstream source/criterion/paper metadata and licensing.
   Report actual additional supported RAW samples using retained compact stage
   data where available. Do not assume native probes represent every pixel.
2. **Existing optical reference:** selectively pin required upstream functions/data
   into the current research environment. Begin with self-consistent synthetic
   optical amounts and an intact E100 profile. Do not force current status records
   through it. Separate no-correction output from any reference/display corrections.
3. **Compatibility and negative-paper check:** only connect our material after a
   documented compatible basis is established. Otherwise keep the upstream chain
   a separately labeled comparator; evaluate one intact Portra/paper reference.
   Missing source evidence yields hold, not an invented conversion or solver.
4. **Review once:** controlled spectra/neutral/color ramps first, then a compact
   fixed RAW comparison if those pass. Keep independent diagnostic controls and
   immutable previous reports. Optional endpoint-hold preview is an explicit
   authored comparison, not the authoritative material or an app default.

Optical gates: zero density returns the declared illuminant, greater nonnegative
density cannot increase transmission, spectral integration matches an independent
sum, base is included exactly once, and black/white normalization is not hidden.
Verify material/basis/order compatibility, signed-input rejection/handling, record
and view-exposure separation, neutral/color trajectories and the original support
mask. Test reversal directly and negative through paper, not a shared sign flip.
Inspect actual lamps, chrome, skin when supported, foliage, sky and deep shadows;
retain unresolved individual highlight/fringe causes rather than whitening them.

Use the existing venv and active build; no whole external GUI application. Start
with direct chunked three-amount-to-XYZ reference computation. Only after accuracy
is established consider an existing bounded LUT acceleration and quantify its
interpolation error separately. No full-frame spectral tensors, duplicate RAWs,
new environments or large exports. Use sequential guarded 64 MiB sessions, retain
compact findings and selected crops, and prune regenerable proxies. App, saved
edits, stock defaults, halation, grain and installer remain unchanged.

## Completion And Next Approval

Research/reuse review completed; no render/code/test-baseline changes were made.
No new runtime test passes or photographic success are claimed. Next approval is
the bounded audit/reference batch above, not a custom solver, wholesale external
profile adoption or app integration. Reproduction of current checks remains in
[04B](implementation-04b.md); this milestone adds no command or endpoint.
