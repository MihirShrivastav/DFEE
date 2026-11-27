# Halation And Bloom Assembly Review 01

Date: 2026-11-27. Branch: `scene-analysis-v2`.
Status: approved by the user and implemented in [22](implementation-22.md).
This document preserves the reviewed design. See the implementation/findings for
actual evidence and remaining gates. No shipping/default change.

## Audit And Reuse Decision

The accepted local look and readout grain are available. The new character runner
does not yet apply halation or bloom. Earlier optical-material work concerns dye
transmission/readout, not a qualified spatial-effects handoff.

`tools/halation_reference.py` already provides normalized, nonnegative,
cell-integrated Gaussian scattering, physical frame geometry and an effective-band
return ledger. Reuse its mathematics and tests. Its nonnegative, unbalanced camera
RGB input is NOT the signed linear ProPhoto/D50 input of today's character engine.
Its synthetic development was rejected photographically and must not return.

Do not reuse the legacy renderer's screen blend, receiver masks, pixel-radius
floors, output clipping or highlight-core subtraction. Do not restore red-object
promotion. Brightness beyond a clipped source remains unknown, even with the
current plateau/opposed highlight treatment.

## Research And Alternatives

- [Kodak's reference guide](https://www.kodak.com/content/products-brochures/Film/kodak-essential-reference-guide-for-filmmakers.pdf)
  describes secondary exposure from returning light and anti-halation suppression.
  It does not supply calibrated return fractions or a PSF for our stocks.
- [Spencer et al., SIGGRAPH 1995, primary paper listing](https://graphics.stanford.edu/courses/cs348c-95-fall/reader/physically/)
  establishes an established glare-model research context. Human-eye glare is not
  a measured camera lens or film PSF; do not copy its parameters as film data.
- [OpenCV filtering documentation](https://docs.opencv.org/4.13.0/d4/d86/group__imgproc__filter.html)
  supports floating-point separable convolution and explicit border conditions.
  Reuse the installed OpenCV implementation; no dependency download or solver.

| Approach | Advantage | Boundary / decision |
| --- | --- | --- |
| Old camera-band return model | Existing exposure ledger | Camera-dependent bands; not a drop-in scene-color adapter |
| Signed scene-color convolution | Linear, preserves valid color coordinates | Coordinates are not nonnegative band energies; appropriate for an achromatic PSF, not a photon ledger |
| Nonnegative luminance source with authored return color | Camera-independent scalar source; no red-object detector | Loses source spectral selectivity; qualify as an authored appearance approximation |
| Spectral reconstruction / new film-layer solver | Potentially richer material interpretation | Unsupported information and new solver; not proposed |

Recommendation: signed-color optical redistribution for bloom, and an explicitly
authored luminance-driven halation candidate first. These are practical effect
models, NOT a measured CineStill model. Source-color/spectral-selectivity limits
must remain visible in the report and photographic review. No automatic stock
defaults are approved by this recommendation.

## Proposed Stage Contract

```text
immutable qualified scene input
  -> explicit scene placement + film EV, exactly once
  -> optical bloom redistribution
  -> authored halation return
  -> fresh analysis of resulting pixels
  -> frozen local tone/color, with film EV no longer reapplied
  -> existing readout exposure and sole ACES view
  -> separately enabled readout grain
```

Both effects operate on the full oriented frame, never independently on a crop.
Keep original capture evidence attached; a new pixel revision and analysis binding
must identify changed pixels. Original RAW reliability is not recomputed from the
effect result. Scene placement and film EV affect source exposure; readout EV does
not. The hook must explicitly prevent the current character renderer from applying
film EV twice. Zero effects retain the existing path exactly, including its pixel
identity and analysis. Do not round-trip the zero case through a new color space.

For signed scene coordinates E, the bloom proposal is:

```text
B(E) = (1 - b) E + b Kb(E),  0 <= b <= 1
```

Kb is normalized and achromatic. It preserves an interior uniform field and
linearity without clipping negative coordinates or values above one. Direct-light
redistribution is intrinsic to this PSF, not a trick to darken highlight cores.
With zero exterior exposure, escaped contribution is reported and frame-edge
uniformity is not claimed. Signed-channel sums are coordinate diagnostics, not
physical energy measurements. Existing lens glare in the RAW may be compounded;
there is no automatic inference or removal of it.

For the initial halation appearance proposal:

```text
S = max(Y(B(E)), 0)
H = g Kh(S) c
result = B(E) + H
```

Y is the existing ProPhoto/D50 luminance transform. c is an explicitly authored
return color expressed in that space, with positive Y normalized to one; g is an
authored effective gain, not measured backing reflectance. Never clamp E to create
S. Count nonpositive-Y exclusions. Scalar transport is linear/superposable on its
nonnegative source domain; the max operation means this claim does not extend to
arbitrary signed-color sums. Halation is intentionally additive secondary exposure;
its interior uniform color/exposure change must be measured, not secretly canceled.
Do not reuse the old effective-band energy ledger as proof of conservation here.

Equal source luminance gives equal initial returned magnitude, regardless of hue
or object identity. This avoids red-object promotion but is NOT spectral accuracy:
equally luminous blue and red lamps can differ on real film. Review saturated-color
controls before accepting this simplification. Reflected surfaces can contribute
according to exposure; no algorithm can infer emitter identity from RGB alone.
If this causes unacceptable widespread glow, record failure rather than adding
semantic selection, color boosts, hidden thresholds or stronger glow.

Use the existing Gaussian family initially, not a newly fitted PSF. Declare radii
in virtual full-frame mm and record oriented dimensions/pitch. Reject underresolved
spread instead of enlarging it. Kernel mixtures, wavelength-dependent spread and
stock tuning are later proposals, not prerequisites hidden in this batch.

## Reviewable Implementation Sequence

1. Native isolated spatial stage and independent Python reference: explicit
   finite controls, source statistics, geometry, source/return integrals, pixel
   revision and zero-effect bypass. Keep CharacterProfile free of spatial knobs.
2. Runner assembly: exposure ownership, full-frame evaluation before ROI sampling,
   fresh analysis, frozen profile/view, off / bloom / halation / both comparisons.
3. Synthetic and photographic review; only then assemble with unchanged grain.
   Commit implementation/tests separately from actual-image findings.

Tests: exact off and black; exposure scaling; source-domain superposition;
uniform interior; increasing source area; impulse and edge profiles without
ringing/detached outlines; finite signed/HDR controls; hue-independent equal-Y
sources; nonfinite/invalid controls rejected; unchanged source buffer; exposure
ownership and fresh-analysis identity. Compare full-frame transport then AREA
against independent reduced transport and report disagreement. Nonlinear character
rendering and resizing must not be claimed to commute.

Photographs: night lamp/signs, reflective car, portrait and flower, unchanged
camera treatment/profile/view/placement. Inspect native-scale boundaries and
fixed-scale overviews. Reject purple wash, sign-wide red clouds, dark rims,
unexplained skin/foliage changes or a missing contribution from the brightest
source. Keep saturated red/blue controls and uncertain clipped cores separate
from neutral ramps. Numerical passes alone cannot approve the candidate.

## Storage, Delivery And Next Gate

Audit command: `python tools/research_storage.py status`.
Current result: 1002.15 MiB / 1024 MiB; D: free 18.42 GiB. Only 21.85 MiB aggregate
headroom remains. This audit creates no research output. Before producing photos,
inspect exact owned regenerable files and record any pruning; do not delete source
photos, reviewed references, active builds or user-supplied files. Budget each new
guarded session against actual remaining headroom. Use one case at a time and prune
validated regenerable proxies, retaining compact reports and selected comparisons.

```powershell
python tools/research_storage.py status
# Future producer, after implementation and storage review:
# python tools/research_storage.py run --output test-outputs/NEW --limit-mib N -- COMMAND
```

No new CLI, endpoint or service exists yet. Next gate: approve or revise the
authored source approximation and stage order above, then implement the three
slices. Kodachrome 64 follows spatial review; camera coverage, acutance, arbitrary
zoom/full-resolution parity and app/export integration remain open.
