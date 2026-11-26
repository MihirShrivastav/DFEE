# Implementation 10: Native Analysis Feature Bundle

Date: 2026-11-27. Branch: `scene-analysis-v2`.

## What Changed

Implemented the engine-side portion of ANALYSIS-02. The native engine now builds
an immutable `SceneAnalysis` bundle from `SceneInput`, with typed tonal/color/
spatial accessors, source/geometry validation and on-demand full-resolution local
signals. The offline float-RAW adapter attaches its additive report under
`film_analysis`. No film look, stock parameters, saved edits or app dispatch changed.

This is actual C++ implementation and real RAW handoff testing, not only a schema
proposal. It makes the analysis available to future film consumers; it does not
claim that the existing Python film renderer already uses it to adjust color.

## Feature API

Header: `cpp_engine/include/dfee/scene_analysis.hpp`.

```cpp
const auto analysis = dfee::analyze_scene(input, {512, true});
analysis.validate(input);
const auto& tonal = analysis.tonal();
const auto& color = analysis.color();
const auto& spatial = analysis.spatial();
const auto local = analysis.local_row(input, row_index);
const auto report = analysis.report_json();
```

- Tonal: positive-Y EV min/max/mean, nine percentiles, 64 quarter-stop bins over
  [-10,6), signed/zero exclusions and explicit exposure tails. No-positive-Y
  statistics use absent optionals/null, not a fabricated floor.
- Color: existing ProPhoto/D50-aware hue/chroma summaries, hue occupancy/entropy,
  palette descriptors, neutral/unreliable fractions and zone-chroma means.
- Joint occupancy: 16 exposure x 13 hue x 8 relative-chroma cells, with positive-Y
  denominator and explicit nonpositive exclusion and exposure/chroma tail counts.
  Tails still fold into terminal occupancy bins; separate counts disclose them.
- Spatial: texture, edges, fine/coarse structure, noise estimate/evidence heuristic,
  compact/broad brightness and up to 32 bright regions. Bounds are normalized on
  the analysis proxy. Estimates are not object labels or measured sensor noise.
- Local: signed Y, optional log2(Y/0.18), Oklch (hue in radians), C/L, authored hue
  reliability and three normalized fixed-EV zone weights. For nonpositive Y,
  exposure is absent, weights and hue reliability are zero. This is not film-
  record exposure or capture-confidence estimation.
- Reliability: actual highlight policy/evidence, `summary_only`, no fabricated
  spatial confidence, recovered illumination or source brightness. Legacy
  grain/halation masks are deliberately not exposed as new material evidence.

Local coordinates are generated per row, independent of composition, rather than
retaining full-frame feature maps. There is also a single-sample API
`analyze_scene_color_sample` for tiled consumers. Changing film/view controls does
not require rebuilding source analysis. User scene edits require a new SceneInput.

## Binding, Sampling And Limits

Each SceneInput receives a process-local native instance ID. Analysis binds this
ID, source identity, pixel revision, oriented dimensions and already-applied scene
EV. Validation rejects another instance even if a caller reuses revision labels;
ownership moves preserve validity and moved-from sources are rejected.

This is intentionally stricter than matching filenames, but is NOT a portable
content hash. Native bundles cannot be deserialized/rebound from JSON. The
existing runner retains source/worker hashes and revision provenance. A future
persistent cache needs a separately validated content-digest binding; it must not
trust a serialized process-local ID. The bundle is not an automatic cache.

Default analysis proxy edge is 512, configurable 16..1024. Reuse OpenCV AREA linear
RGB reduction before nonlinear statistics. Actual oriented proxy dimensions and
independent X/Y footprints are recorded; padded native row strides are respected.
Full-frame signed statistics remain separate from proxy distributions. Tiny
highlights and proxy noise/texture can differ by resolution; no invariance claim.

The existing analyzer still creates temporary legacy effect masks internally;
they are discarded, not retained as transport/reliability features. Removing that
temporary work is a possible optimization, not a reason to rewrite the analyzer
in this batch. Spatial arithmetic outside a safe float domain reports unavailable;
valid signed/HDR color features remain supported within the declared sample bound
of abs(RGB)<=1e20. Larger inputs fail explicitly rather than silently overflow.

Existing color aggregate metrics include all proxy pixels, with nonpositive
lightness/unreliable fractions disclosed. Joint occupancy separately excludes
nonpositive Y. Zone-chroma summaries use fixed-anchor seven-zone indices 1/3/5;
they are not the grouped three-zone weights used by the local API.

## Research And Qualification

Reused existing analyzer/color-matrix code, its signed cube-root Oklab conversion,
fixed-EV weights and OpenCV reduction. No new solver, environment or decoder.
Sources: [Colour 0.4.6 Oklab](https://colour.readthedocs.io/en/v0.4.6/generated/colour.XYZ_to_Oklab.html)
and [OpenCV AREA reduction](https://opencv.org/resizing-and-rescaling-images-with-opencv/),
checked on 2026-11-27. No third-party source code was copied into this module.

Independent double-precision matrix controls and Colour 0.4.6 comparison were run.
For ProPhoto [0.2,0.15,0.1], native-matrix L/C/h are approximately
[0.55038378,0.05565701,0.83859346]. Colour's direct D65 XYZ-to-Oklab produces
[0.55039012,0.05561938,0.83816109]. The difference comes from the existing rounded
XYZ/sRGB/LMS coefficient chain, not another WB or missing D50 adaptation.
Tests retain tight agreement with the independently constructed native chain and
a separately stated Colour difference bound. This is scoped qualification, not
a proof of complete perceptual accuracy over signed/HDR space.

Native controls cover binding/ownership, padded stride, orientation, exposure
scaling, hue/chroma scaling, exact black/nonpositive validity, HDR tails,
occupancy mass, source immutability, disabled spatial analysis and safe arithmetic.
Python validation checks additive source/space/matrix/EV/geometry binding, finite
values, capability states and histogram/occupancy accounting. Existing consumers
without an attached sidecar remain supported; a claimed attachment must validate.

## Real RAW Evidence And Retention

Reports-only corpus: lighthouse daylight, Fuji night, reflective Nikon car and
the genuine full-CFA Nikon studio portrait. All four handoffs verified with
available descriptive spatial features; no new PNG/PFM or appearance claim.
The initial contiguous-input run completed in 130.93 seconds; analysis itself
took 0.186..0.279 seconds per image. It retained 292,742 bytes across ten JSON
files under `test-outputs/scene-analysis-engine-20261127`.

That initial run predates the padded-stride correction. Its contiguous-source
findings remain historical; the final verification record is recorded below.
All sources read in place; no photos, references, dependencies or builds copied.

Final producer: code commit `d3bf051`, native executable SHA256
`a3abd649d5455b1a59d0f8596f039a4ddfc9c8829edf740fa7eefb446e869a1a`.
Authoritative evidence: `test-outputs/scene-analysis-engine-final-20261127`.
All four cases verified again after the stride correction; full-frame statistics
match the initial run in every case. Final run: 126.51 seconds total, feature stage
0.2175 / 0.2853 / 0.1933 / 0.1697 seconds for daylight/night/reflective/portrait.
Ten retained JSON files total 292,774 bytes, no images or intermediates to prune.
Root report SHA256:
`375778dbdf530e0f6dbe3006a3d0b9caee5d6accd293b68992dc4ec480e823f0`.

Final validation: **11 rebuilt native Release targets, 184 Python reference tests
and seven storage tests pass**. The initial overstrict independent-color test
failed and was traced as described above; both independent comparisons now pass.
Spatial descriptors remain heuristic despite successful transport. No photographic
look evaluation was performed because no pixel-changing consumer was added.
Artifact aggregate after both runs: 435.58 MiB / 1 GiB; D: 19.57 GiB free.

## Commands And Next Gate

From repository root in PowerShell:

```powershell
$build = 'cpp_engine/out/build/windows-msvc-vcpkg'
$py = "$build/research-python/film-reference-venv/Scripts/python.exe"
cmake --build $build --config Release --target dfee_scene_input_tests dfee_float_raw_reference -j 2
ctest --test-dir $build -C Release --output-on-failure
& $py -m unittest discover -s tests -p 'test_*reference.py'
& $py -m unittest discover -s tests -p test_research_storage.py
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/scene-analysis-review --limit-mib 8 -- $py tools/scene_analysis_reference.py --output test-outputs/scene-analysis-review
python tools/research_storage.py status
```

Use a new output child; the runner rejects existing paths. Optional `--cases`
selects unique daylight/night/reflective/portrait cases. No server or endpoint.
The previous float runner CLI is preserved and now exports `film_analysis` too.

Next: ANALYSIS-03, a reviewed film-color consumer of the native local signals,
with attached-versus-consumed reporting, disabled-output equality and actual
photographic review. Then Portra stage diagnosis/character authoring. Spatial
reliability propagation and persistent/crop-proxy caches remain separate work;
neither is silently replaced with guessed evidence or required for local color.
