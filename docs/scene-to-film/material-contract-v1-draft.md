# Material Contract v1: Profile-Independent Draft

2026-11-26. F2 design draft for review, **not an implemented native API or frozen
serialization schema**. Companion: [response-space descriptors](film-response-space-v1-draft.md).
This extends the [behavior dossier](film-behavior-spec-01.md), not shipping profiles.

Implementation update: [implementation 03](implementation-03.md) delivers a separately
versioned sample-level independent evaluator, typed input/output subset and compact
reports. Full image-backed contracts, camera mapping and readout remain draft scope.

## Nonnegotiable Design Rule

Each material is defined on its own declared exposure, process and measurement
basis. It MUST NOT depend on another named film's contrast, hue, saturation or
look. Anchor stocks test shared contracts; they do not establish the axes or
defaults of those contracts. Comparative notes are useful review commentary,
not executable material definitions, inherited calibration or fitting targets.

A feature-space description is a reproducible account of response under stated
conditions, not automatically the response operator itself. Two materials may
share descriptors; uniqueness comes from a versioned identity/content revision,
not a claim that a few feature tags uniquely recover film chemistry.

## Existing Code And Reuse Boundary

Audited `film_density.hpp`, `film_density.cpp`, `film_density_output.hpp` and
`scene_input.hpp` on 2026-11-26:

- `FilmDensityPrototype::evaluate_material` accepts working RGB, applies a record
  matrix, divides by 0.18, adds reference exposure/Film EV and floors the log input.
  That is not a pure effective-exposure material boundary.
- Its profile includes `scan_exponent`; samples include diagnostic transmittance
  and preview RGB. Keep these historical controls labeled; do not inherit them
  into a purported measurement-only material state.
- Its evaluator/inverse is increasing-only. A reversal material must not be
  implemented as another stock name passed to that class.
- Existing curve interpolation and reference data are reusable control evidence,
  not approval to change their goldens or copy every tail/inverse assumption.

No source-code changes are made by this draft. Review generic curve evaluation,
typed state and diagnostics before implementing the next batch.

## Logical Interfaces

The identifiers below name proposed responsibilities. Fields are semantic
requirements, not a wire-format promise or final C++ declarations.

| Interface | Required content | Explicit exclusions |
| --- | --- | --- |
| `FilmExposureInput` | Immutable nonnegative finite record exposures; record basis/order; source revision; mapping and normalization identity; geometry when image-backed; applied EV/transport history; domain/support evidence | Working RGB masquerading as band exposure, implicit 0.18 normalization, new WB, display pixels |
| `MaterialDefinition` | Product/generation/format identity or explicit unknown; process identity; evidence per parameter; input basis/reference units; curve support/direction; declared output representation; limits where known | Other-stock offsets, scanner exponent, generic saturation/teal-orange strength, histogram adaptation |
| `MaterialState` | Material revision; process/input provenance; explicitly typed values and record basis; support/estimate annotations; unsupported-domain counts/status | Preview RGB, invented dye amounts, automatic conversion of status records to spectral transmittance |
| `ReadoutDefinition` | Accepted state representation; diagnostic/scan/print/reversal kind; measurement or authored status; light/balance/output-space and encoding assumptions; independent readout revision | Mutating material state, adjusting Film EV, silently applying another complete scene-to-display transform |
| `ResponseDescriptor` | Read-only metrics/landmarks with coordinate protocol, conditions, evidence, support and uncertainty/availability | Runtime stock rules, unique physical fingerprint claims, automatic material reconstruction |

All interfaces MUST distinguish unavailable evidence from zero-valued behavior.
Synthetic exposure fixtures may satisfy the input contract with an authored basis
without a RAW source. They must say so, rather than fabricate camera provenance.

### Exposure And Normalization

Scene input remains signed. The mapper owns any reviewed domain approximation
needed to produce nonnegative effective exposures; the material evaluator must
not quietly clamp negative working RGB. Mapping and material qualification are
separate. Pure material controls require no camera mapper or rich scene analyzer.

For each record, define `h_i = H_i / H_ref,i`, with positive H_ref and its units,
normalization rule and evidence declared. Positive h gives `e_i=log2(h_i)`.
Zero remains a distinct endpoint; it has no finite EV. Unit reference is permitted
only as a labeled authored control, not measured ISO or camera radiometry.

Published log10 exposure axes require an explicit bridge:
`log10(H_i) = log10(H_ref,i) + e_i * log10(2)` in the source's stated units.
Do not equate radiometric sensitivity exposure with a photometric lux-second
axis without a declared illuminant/normalization model.

Film EV is applied once before the material evaluator and recorded. The evaluator
does not take a second hidden exposure gain. Unknown illumination must not become
daylight. Scene WB, film illumination assumptions and readout balance retain
their separate ownership in the existing scene-input contract.

### Representation And Curve Behavior

Initial controls use effective density records: `effective_status_M`,
`effective_status_A`, or `authored_effective_records`. Record labels, count,
measurement convention and direction are explicit. Color controls may use three
records; monochrome may use one. Do not infer capabilities by stock-name dispatch.

Independent control evaluation means `m_i=f_i(log10(H_i))` in supported positive
intervals, with a separately defined zero endpoint. A generic evaluator must
accept either monotonic direction and flat segments without confusing a plateau
with a uniquely invertible interval. Output is effective density, not necessarily
an isolated layer's state. The type must not imply physical layers were recovered.

Measured knots and support are not endpoint limits. D-min/D-max must be separately
identified if known. Out-of-support and unknown-zero-limit cases return explicit
unsupported status, not a fabricated density. An authored endpoint/tail policy is
a separately identified control that may produce diagnostic values with that
status retained; no policy is silently inherited from the old prototype.

The first reference path is strict supported-domain evaluation. Interpolation,
tail choices and numerical tolerances must be specified and reviewed in the
implementation proposal; this draft does not quietly approve a new curve solver.

### Readout

An authored record-based diagnostic can visualize the independent controls, but
must not claim calibrated scanning, spectral transmission or photographic color.
An optical/spectral readout requires a qualified representation and additional
data. Status A/M records are not a three-dye spectral basis. An incompatible
readout/state pairing fails visibly; no fallback by product family or stock name.

Changing readout cannot change material samples or material descriptors. Appearance
descriptors necessarily bind the readout and viewing revision; changing either
invalidates that descriptor without invalidating the upstream material identity.

## Independence And Failure Rules

- A material evaluates without another profile installed, without an anchor ID
  and without optional scene analysis. Reordering/renaming unrelated profiles or
  changing the corpus must not change its numerical result.
- Changing only a human-readable stock name changes no physics or control values.
  Revision/identity metadata may change, but equivalent numeric definitions yield
  identical numeric outputs. Dispatch by explicit representation/capabilities.
- Missing curves, incompatible units/bases, nonfinite inputs, missing required
  process information and unsupported domains are distinct errors/statuses.
  Never silently borrow a neighboring stock's parameters.
- Descriptor generation cannot fill missing density/dye data, estimate film
  spectra, infer absolute exposure or change the material used to produce it.
- Anchors, subjective comparisons and similarity tags cannot be dependencies in
  a production material definition. Reuse of generic algorithms is allowed; reuse
  of another stock's measurements requires an explicit approximation identity,
  not a false claim of independent stock calibration.

## Implementation Roadmap For Review

1. Freeze these logical boundaries and the response-coordinate protocol, including
   the evidence/availability rules. Confirm that descriptors are observational
   sidecars, not an inverse solver or a master film-classification system.
2. Implement a separately versioned independent effective-record evaluator with
   declared increasing/decreasing support and strict domain handling. First use
   authored fixtures exercising both directions and one-/three-record cases.
3. Bind the existing Portra transcription and an audited E100 transcription as
   separate evidence-backed controls. Their source conventions remain distinct;
   no stock-relative tuning. Preserve the old prototype and tests.
4. Add compact material-response reports at the fixed protocol coordinates. Leave
   appearance metrics unavailable until an explicit qualified diagnostic/readout
   is selected. No default stock tags are guessed from marketing descriptions.
5. Run independent/rename/corpus/domain/curve tests and report accept/revise/hold.
   Camera mapping, photographic readout, coupling, creative residuals and spatial
   effects remain separate gates; do not produce a seemingly complete renderer
   by hiding those gaps.

No new CLI/API, app/preset migration, dependency installation or runtime benchmark
is delivered here. Research producers, when approved, retain the existing guarded
64 MiB session, 1 GiB aggregate and 5 GiB free-space rules.

## External Basis And Limits

[Kodak's H-740 sensitometry workbook, November 2006](https://www.kodak.com/content/products-brochures/Film/Basic-Photographic-Sensitometry-Workbook.pdf)
provides established exposure/density and curve-slope characterization concepts.
Reuse these measurement concepts rather than inventing a stock-relative contrast
scale. This does not identify an off-neutral film model.

[ISO 5-3:2009 official abstract](https://www.iso.org/standard/52915.html) concerns
spectral conditions for density definitions. This reinforces explicit measurement
conventions; the full standard was not obtained or implemented, and no compliance
claim is made. Sources checked online 2026-11-26; only documentation produced.
