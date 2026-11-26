# Implementation 01: Native Scene Input

2026-11-26. Branch: `scene-analysis-v2`. Initial C2 slice, not app promotion.
Historical initial-slice record. Runner integration and subsequent qualification
are now recorded in [Implementation 02](implementation-02.md).

## Delivered

`cpp_engine/include/dfee/scene_input.hpp` and `src/scene_input.cpp` implement a
move-only native `SceneInput`, a validator/adapter, a highlight policy selector
and an optional compact positive-exposure summary. The adapter consumes existing
`dcp::SceneLinearRaw`; it neither decodes again nor applies WB, exposure or a view.

- `make_scene_input(SceneLinearRaw&&, SceneInputDescriptor)` validates provenance,
  matrix/exposure consistency, float-CFA source, full-frame dimensions/orientation,
  sensor bounds, CFA occupancy and ceiling evidence. It rejects integer/developed
  routes and malformed/nonfinite input with `std::invalid_argument`.
- It requires unique OpenCV buffer ownership, then moves the allocation without
  copying pixels. Public rows are `span<const float>`; no mutable OpenCV header
  escapes. The caller must relinquish pre-existing raw pointers and must not
  mutate retained references concurrently. This is an API ownership contract,
  not memory protection against deliberately casting away const.
- Basic full-frame statistics count signed RGB, above-one RGB, and negative,
  zero and positive Y in one streaming pass, using the technical matrix's Y row
  in double precision. No luminance image or full-size masks are allocated.
- `exposure_summary()` is opt-in, binds to pixel revision/geometry/scene EV, and
  computes min/max/mean `log2(Y/0.18)` over positive Y only. No median placement,
  arbitrary floor, histogram, automatic WB or material adaptation is introduced.
- `report_json()` emits `dfee.scene-input.v1` metadata, exact technical context,
  buffer geometry, scale, statistics and selected/applied reconstruction state.
  Film normalization is unset, user WB is identity and illumination is unknown.
- `select_scene_highlight_policy` implements eligible plateau selection and
  nominal fallback independently of reconstruction. Explicit nominal and strict
  explicit plateau modes are supported. Invalid evidence is never fallback.
- The existing float decoder now records `at_observed_maximum_sites` during its
  current CFA scan, resetting the count when a higher maximum is found. This is
  additive metadata only; decoded samples and other CLI consumers are unchanged.

The descriptor supplies source identity, pixel revision, producer and worker
versions. These are producer assertions: this adapter does not hash a RAW file,
certify the external worker binary, or prove which algorithm created the pixels.
The integrating runner must bind identities to its verified files/settings and
cache keys. Matrix/context validation is consistency checking, not calibration.

## Selected Is Not Applied

Default selection is `observed_plateau_else_nominal_v1`. Eligibility uses the full
captured CFA's exact common near-nominal maximum and counts, not proxy or post-film
color. The standalone selector receives typed summaries; the adapter additionally
checks their geometry/count consistency against captured metadata.

If reconstruction is declared applied, its worker revision, policy and float32
threshold must match the selected result. If it is disabled, applied settings must
be absent. Selecting a policy does not itself repair an image, and an ineligible
strict explicit-plateau request still fails rather than silently changing intent.
The selector does not catch worker exceptions because it does not launch workers.

This does not resolve the known valid-near-white counterexample. Nominal/plateau
levels remain evidence, not verified sensor saturation. Reliability is summary-only;
there are no new per-pixel source/estimate influence maps.

## Build And Use

Run in PowerShell from `D:\Codebases\DFEE`:

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_scene_input_tests --parallel 4
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release -R '^dfee_scene_input_tests$' --output-on-failure
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python -m pytest tests/test_float_raw_reference.py tests/test_raw_baseline_reference.py tests/test_exposure_audit.py tests/test_research_storage.py tests/test_halation_reference.py -q
python tools/research_storage.py status
```

Native usage: populate `SceneInputDescriptor` from the verified producer, then
call `make_scene_input(std::move(scene), descriptor)`. Consume `row(y)` and
`statistics()`; request `exposure_summary()` only when needed. Pass reconstruction
provenance only if the upstream worker actually ran with those settings. The
native header is the API specification; this adds no endpoint, server or new CLI.

## Verification And Decision

Native controls cover ownership/alias rejection, noncontiguous row stride, all
eight orientation dimension conventions, all 36 authored X-Trans tile shifts with
partial tile extents, signed/zero/above-one samples, EV scaling including -16/+16,
optional log validity, strict/automatic policy selection, malformed metadata and
selected/applied reconstruction mismatches. A real shared decoder invocation with
authored CFA codes exercises black, near-ceiling and above-one transport through
technical characterization into the adapter. This uses a synthetic RGB callback,
not a claim of real-camera RCD/Markesteijn or visual qualification.

Ten native CTests and 64 focused Python tests pass. Existing scene-linear tests
also check look/tone independence. Legacy luminance behavior is explicitly tested
unchanged. An initial `unittest tests.*` invocation failed module discovery; the
repository tests were rerun successfully using pytest's file paths.

**Accept the native boundary as an initial implementation; C2 remains partial.**
No actual-photo run through this new adapter or fresh visual review was performed.
It deliberately accepts only full-frame float-CFA provenance; sRAW, reduced scene
buffers, user WB adjustment and full color/spatial analysis are not implemented.
It validates CFA structure/occupancy but does not requalify a demosaicer or repeat
sensor-to-CFA registration. The full raw geometry is retained from the audited
producer. Profile provenance records embedded matrices or producer fingerprints;
it is not an independent source-file authenticity check.

Next: connect the existing offline runner to the descriptor/report, verify actual
Bayer/X-Trans handoffs and applied-policy errors without duplicating render dumps,
then qualify any optional analysis required by the material research. No shipping
defaults, stock rendering, presets, view processor, grain, bloom or installer changed.

No new dependencies or RAW copies. Generated research storage remains 349.21 MiB
of 1 GiB; D: free approximately 20.22 GiB after the build. No new research artifacts
were retained; native test outputs stay in the existing active build.
