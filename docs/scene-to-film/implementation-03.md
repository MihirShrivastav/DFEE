# Implementation 03: Independent Material Controls

2026-11-26. Branch `scene-analysis-v2`. **Accept scoped independent numerical
controls; hold photographic renderer promotion.** No app dispatch/default, saved
edit, shipping stock, halation, grain or installer change.

## What Changed And Why

Implemented a separately versioned material evaluator taking declared effective
exposures, not an Adobe-like positive or RAW RGB. It evaluates each record's own
exposure/density curve independently. It knows no anchor stock names, scene
histograms, relative contrast ranking, view exponent or output palette.

This supplies a controllable negative/reversal baseline before interaction models.
One material can be loaded alone, and renaming it changes no numeric output.
Record-ratio controls are authored numerical tests, not recovered colors/spectra.

Implementation: `cpp_engine/include/dfee/independent_material.hpp` and its source;
native tests, `dfee_material_reference` report tool, two experimental fixtures,
`tools/material_control_reference.py` guarded session runner and pinned E100
extraction utility. The old density prototype and its behavior remain unchanged.

## Implemented Interface And Numerical Choices

| Interface | Implemented scope |
| --- | --- |
| `IndependentMaterialDefinition` | ID/revision, process, input/output bases, exposure units/reference/evidence and one or three labeled records; own knots/directions and optional zero endpoint |
| `FilmExposureInput` | Basis, source revision and normalized nonnegative H/H_ref values; gain/WB/mapping/transport are upstream, not repeated |
| `IndependentMaterialState` | Definition revision, source revision, typed effective-record basis and per-record support/density/derivative results |
| `MaterialRecordSample` | Supported/below/above/unknown-zero status; optional density and density-per-EV derivative; no preview RGB or spectral transmittance |
| Readout | Not implemented in this batch; appearance metrics explicitly unavailable |

This is a **sample-level subset** of the draft contract, not a full image-backed
film exposure adapter. Geometry, spatial support maps, calibrated normalization,
mapping and full readout contracts remain future work. The supplied revision is
declared metadata; the guarded session additionally binds actual profile, binary
and producer bytes with SHA256 and checks they stay unchanged during execution.

Use established Fritsch-Butland PCHIP interpolation: harmonic-mean interior slopes,
standard one-sided limited endpoints, linear two-knot case, flat segments allowed,
either monotonic direction. [SciPy's reference documentation](https://docs.scipy.org/doc/scipy/reference/generated/scipy.interpolate.PchipInterpolator.html)
was checked before implementation; SciPy is used only as an independent test oracle,
not a new native/runtime dependency. Existing old interpolation/tails are untouched.

Density derivative is reported in density units/EV, with conversion factor
log10(2), not mislabeled log10-exposure gamma. Evaluate only supported intervals;
there is no tail continuation. Endpoint snapping is limited to 16 machine epsilons
times the log-coordinate scale, addressing floating-point exp/log round trips,
not projecting physically unsupported values into support.

Zero stays zero exposure. A supplied, validated authored zero-density endpoint
can be evaluated; its log derivative is unavailable. The source-backed controls
have unknown zero limits, so they return no density there. Their plotted first/
last samples are not interpreted as D-min/D-max. Negative/nonfinite exposure,
incompatible input basis/count, invalid curves/evidence and unknown/duplicate YAML
fields fail explicitly. Missing material results remain optional, not NaNs or zero.

## Experimental Source Bindings

`profiles/experimental/portra_400_independent_v1.yaml` reuses all 30 audited
Portra knots unchanged from the historical fixture, retaining source hash
`70b15171673c5d01505f58ace448995ad72acbe5e401d1966563a61ac0712838`.
It does not reuse the old record matrix, log floor, coupling, tail or scan exponent.
Output convention is effective Status M; process C-41. Reference log H -1.44 is
the published chart reference, not camera-to-film calibration.

`profiles/experimental/e100_independent_v1.yaml` binds 45 samples transcribed
from E-4000, August 2018, page 3, figure F009_0524AC: daylight 1/100 second,
E-6, Status A. PDF SHA256:
`d6e6fa1497c4fc16010997b1a8510d9df3b4692e34c48599c8a4338d5768fab6`.

The extractor verifies the PDF hash, samples original polylines 64=red, 65=green,
66=blue, and records axis registration. Printed ticks map x=368.719 to log H=-3,
x=507.613 to 0, y=542.966 to density 0 and y=358.595 to density 4. Samples are
at log H -2.8..0 in 0.2 increments, rounded to four decimals. A rendered chart crop
was inspected for axis direction, labels and curve ordering. The final runner
compares every E100 profile knot with the extraction report, not only a midpoint.

E100 reference log H -1.4 is an authored in-support coordinate choice, not film
speed calibration, exposure matching to Portra, or a subjective contrast setting.
Rounding contributes at most 0.00005 density at stored knots; unknown source-chart
accuracy and off-neutral model error are additional, not certified by that number.

Both fixtures contain representative **neutral sensitometry**. Independent
evaluation away from the neutral locus is explicitly an authored surrogate, not
measured layer response. No isolated dyes, scanner or spectra are identified.

## Actual Results

- All 11 native CTest suites passed after rebuilding the test targets against the
  active core, including old density/output, scene input, sessions and spatial tests.
- All 84 focused Python tests passed: six new control tests plus exposure audit,
  storage, halation reference, float handoff, RAW baseline and RAW exposure suites.
- Native tests exercise one-/three-record increasing/decreasing and plateau curves,
  dense monotonic/bounds checks, C1 joins, derivative units, exact knots, unknown
  zero, unsupported tails, typed input, malformed definitions and record independence.
- Python compares native densities/derivatives with SciPy PCHIP at supported
  neutral atlas samples, checks rename invariance, output preservation, schema/
  comparative-field rejection, source reuse and E100 audit mismatch detection.

Each material received the same 3,977 unique exposure/record-ratio controls:

| Material | All records in curve support | Supported record evaluations | Below / above support |
| --- | --- | --- | --- |
| Portra independent control | 2,229 / 3,977 | 7,737 / 11,931 | 2,241 / 1,953 |
| E100 independent control | 1,453 / 3,977 | 5,418 / 11,931 | 3,405 / 3,108 |

These are numerical curve-support counts, **not physical film gamut/latitude or
accuracy measurements**. Unsupported results were retained as statuses. Reports
include fixed neutral samples and seven fixed-window slope summaries with support
counts/partial availability. No perceptual hue, saturation, similarity score or
photographic acceptance was invented from these material-only results.

## Reproduce

Build only the active tree; no duplicate environment is needed:

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_independent_material_tests dfee_material_reference -- /m:2
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python -m unittest discover -s tests -p test_material_control_reference.py -v
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/material-controls-NEW --limit-mib 64 -- python tools/material_control_reference.py --output test-outputs/material-controls-NEW
```

Replace NEW with an unused session suffix; existing output paths are rejected.
The last command is offline. To repeat the networked source audit, use a new
output and then supply its JSON to the control runner:

```powershell
python tools/research_storage.py run --output test-outputs/e100-audit-NEW --limit-mib 8 -- python tools/extract_e100_reference.py --output test-outputs/e100-audit-NEW
python tools/research_storage.py run --output test-outputs/material-verified-NEW --limit-mib 64 -- python tools/material_control_reference.py --output test-outputs/material-verified-NEW --e100-audit test-outputs/e100-audit-NEW/source-audit.json
```

The extractor requires the existing PyMuPDF installation; Python source/CLI tests
use existing PyYAML/NumPy/SciPy. No global packages or environments were installed.
Native report CLI: `dfee_material_reference material.yaml new-report.json` in an
existing output directory, launched through the guard for research. JSON schemas
are `dfee.independent-material-reference.v1` and `dfee.material-control-session.v1`;
profile schema is `dfee.independent-material.v1`. These are offline tools, not
endpoints or a change to the desktop/public server API.

## Retention And Integration Decision

Authoritative session: `test-outputs/material-controls-verified-20261126` (two
material reports, summary and guard manifest). Source evidence:
`test-outputs/e100-transcription-20261126` (vector/axis/sample JSON, selected chart
crop and guard manifest). Preliminary audit manifests/JSON and the initial control
run remain small historical evidence, not the final verified run.

The duplicate crop in `e100-vector-audit-20261126` was pruned after inspection;
the final transcription crop remains. No source PDFs, wavelength/image tensors,
RAW copies, full-size renders, build clones or dependency environments retained.
Aggregate generated artifacts moved from 349.41 MiB to about 349.7 MiB before
duplicate-crop pruning; reserve stayed above 20 GiB. Exact final status is recorded
in the worklog. Timings were observed, not used as a machine-load rejection gate.

**Accept** generic independent numerical controls, source transcription and basic
response-window reporting. **Hold** complete film emulation/app integration:
camera-to-effective-exposure mapping, illumination/normalization and explicit
photographic readout remain unqualified. The next major task is that bounded
mapping/readout batch, not stronger casts/coupling or hidden tail filling. No new
photographic render has been produced in this milestone.
