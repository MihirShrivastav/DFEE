# Implementation 11: Native Film Character Consumer

Date: 2026-11-27. Branch: `scene-analysis-v2`.
Code: `3bae02d`, followed by exact-no-op/consumption refinement `a860736`.

## Delivered

Implemented the approved [consumer design](character-consumer-review-01.md): a
native scene-referred authored color branch, separate from the optical paper
comparator. This is not a Portra calibration or app promotion.

`film_character.hpp/.cpp` now provide:

- Validated identity/version label and shadow/mid/highlight controls.
- Global and 12-node hue-selective chroma gains, hue displacement, monotonic
  relative-chroma compression and separately controlled neutral-axis casts.
- Matched double-precision ProPhoto/D50-to-Oklab and inverse conversions, using
  the existing technical matrix chain without signed/HDR clipping.
- Bound SceneInput/SceneAnalysis validation, explicit crop and AREA render grid,
  on-demand local features, explicit relative film EV and immutable source pixels.
- Exact profile-disabled and per-pixel inactive-control bypasses; no conversion
  round trip on a mathematically unchanged color sample.
- Reports identifying active modules and specifically consumed capabilities,
  unsupported-color bypass counts, Y/channel changes and negative/above-one output.

The legacy clipping color helpers and shipping renderer are unchanged. Tone shaping
is identity in this color-control experiment; the existing pinned ACES viewing
reference is applied once after the authored scene branch. No automatic exposure,
white balance, semantic masks, grain, bloom or halation was added.

## Native API And Parameter Contract

```cpp
dfee::CharacterProfile profile;
profile.id = "authored:my-look.v1";
profile.zones[1].chroma_gain = 1.2;
auto result = dfee::render_character(scene, analysis, profile, {}, 0.0);
// result.rgb remains signed/HDR linear ProPhoto/D50; result.report_json traces use.
```

`CharacterGrid` defines an oriented crop rectangle plus maximum output edge
(16..2048); all-zero crop selects the full frame. Partial-zero/invalid/outside
crops are rejected. Existing row stride is honored. Actual output dimensions and
X/Y pixel footprints are recorded; no upscaling. Local features are evaluated on
the actual render samples, not interpolated EV/hue maps. Grid origins/footprints
describe pixel-edge supports; full-frame local sample indices identify pixel
centers at the corresponding integer pixel indices.

Parameter limits: finite hue displacement +/-30 degrees, global/selective gains
0..2 with combined gain at most 2, relative-chroma threshold 0.02..0.8 and strength
0..4, opponent-axis cast magnitude at most 0.05 times positive lightness. Film EV
is finite within +/-16 and applied once before local look evaluation. Source scene
EV is already applied; output view EV is separate. These are authored safety
limits, not film chemistry or measured stock parameters.

Hue nodes have uniform 30-degree spacing from zero Oklab hue. Periodic normalized
exp(4*(cos(delta)-1)) weights prevent a wrap seam. Hue-selective gain/displacement
fade with the native coordinate-reliability heuristic. Global gain does not vanish
on low-chroma pixels; casts do not vanish on neutrals. Cast is proportional to L,
so exact black remains black. Compression is the reviewed rational shoulder on
C/L after gain, preserving hue before the separately authored hue/cast controls.

Exposure-zone weights come from the existing native local sample API. The matched
double color pair supplies transformation coordinates and C/L for compression;
the native sample supplies selection hue and reliability. Small coefficient/
precision differences were qualified in 10 and are not calibrated uncertainty.
Holding Oklab L is not a claim of constant physical Y; both changes are reported.

Nonpositive-Y or nonpositive-L samples preserve the once-exposed input with explicit
bypass counts. Supported sample/transform bounds remain abs(coordinates)<=1e20;
nonfinite/out-of-domain operations fail explicitly, not hidden floors or clipping.
There is no guarantee of physically valid spectra from signed working coordinates.

Analysis creation reports remain immutable producer reports, with no film applied
at that producer stage. Each separate character output carries its own active/
consumed report; this does not retroactively mutate the analysis report. Global
histograms, spatial descriptors and summary-only capture reliability are explicitly
unconsumed by these local controls. No per-pixel capture-confidence map is claimed.

## Offline Adapter And Viewing

The existing float IPC adapter accepts an optional `character` request containing
unique recipe names, long edge (16..1024), crop edge (16..384) and film EV. Existing
CLI/default outputs are preserved. Technical proxies remain separate and unchanged.
The native worker owns input and analysis throughout rendering; Python only views
and validates the resulting floats and reports. No native bundle is rehydrated
from JSON and no feature math is duplicated in Python.

`tools/film_character_reference.py` evaluates six explicitly authored control
recipes: identity, gain, hue, compression, cast and combined. It decodes each RAW
once, renders a 768-edge overview and two 256-edge crops natively, and views all
variants at scene/film/view EV=0 using the same pinned ACES view. It saves fixed
2-column/3-row overview comparisons plus identity/combined crop pairs, then prunes
its own PFM intermediates with filenames/sizes/hashes retained. No extra encoding
is applied to OCIO's display-encoded result.

The first attempt stopped after native daylight rendering because the Python
reader was incorrectly passed a stem instead of a `.pfm` filename. Corrected the
caller to reuse the existing checked reader. That failed folder retains reports
and a pruning record; its 21 PFM files (49,680,679 bytes) were removed after native
validation. No source/reference files were deleted. A complete reviewed run then
preceded the final no-op/consumption refinement; do not confuse it with final evidence.

## Tests And Photographic Interpretation

Controls exercise signed/HDR inverse accuracy, exact black, disabled identity,
inactive shoulder exactness, neutral cast, bounded validation, monotonic shoulder,
hue wrap, actual exposure-zone gain changes, local composition independence,
out-of-gamut output preservation and stale/wrong-grid rejection. New Python tests
cover output/report binding, actual consumption, filename/path validation and
signed statistics. No test goldens or original stock profiles were rebaselined.

Initial complete photographic review found:

- Portrait: gain enriches skin/hair; compression softens chroma; the combined
  authored recipe is warmer. The cast also shifts the neutral background; it is
  an authored effect, not automatic illuminant correction or proof of Portra color.
- Night: saturated red/orange signals respond to compression and gain; the lamp
  stays near-neutral, with no added spatial red glow. Small casts still affect
  highlight color; capture uncertainty remains summary-only.
- Daylight: gain/hue effects are modest; compression changes zero overview pixels
  because this source stays below the authored threshold. That is expected
  conditional behavior, not justification to force a stronger effect.
- Reflective car: paint and neutral chrome respond separately; no obvious broad
  color halo in the overview. Underlying bright reflections/camera limitations
  still require crop review; no whitening or reconstruction was introduced here.
- Daylight/car and deep night shadows are dark at the unchanged zero placement.
  Tone/exposure/readout quality is still an open photographic issue, not solved
  by this color layer. Dark foliage cannot be fully qualified from these overviews.

These observations establish useful independent controls, not a finished nice film
look. Final verification/retention findings follow after the final producer run.

### Final Verification And Retention

Authoritative evidence: `test-outputs/character-controls-final-20261127`.
Its root producer report SHA256 is
`9c996177f1a8753ead03a088e6fa1aec7ebe9c9d219ca71746f8007f8e1b0e56`;
native executable SHA256 is
`6fb92b47c693f92ab5e3172d68110ca6fe565e54c8eda858767d2c1b2d5b53f8`.
The separate `review.json` records manual inspection without rewriting producer
review flags or automatically rebaselining any visual reference.

All four final cases complete, in 155.91 seconds total. Combined overview time is
0.368 / 0.299 / 0.308 / 0.317 seconds for daylight/night/reflective/portrait; identity
is cheaper. Performance includes no shipping preview-cache or GPU claim.
All 12 final comparison PNGs are pixel-identical to the earlier complete reviewed
run after the exact-no-op/consumption refinement. Actual selected final crops
inspected: lamp core, two chrome/headlamp regions and two portrait skin/ear regions.
No new spatial halo or purple lamp core was seen in those scoped comparisons.
Caption text truncates in the small crop panels; full metadata remains in JSON.

Night compression changes 238,936 / 393,216 overview pixels; daylight compression
changes zero. Combined output retains 1,674 signed-negative night channel samples
before the view, rather than clipping them. No unsupported-color bypass occurred
in the four final overviews. The color controls do not solve lost highlight data.

Identity median scene Y is 0.0522 daylight, 0.0111 night, 0.0303 reflective and
0.1183 portrait. This confirms different numerical placement already exists at
input; it neither calibrates exposure nor justifies fitting every image median
to 0.18. Under the same view, identity is also dark on daylight/car, so those
limitations are not introduced solely by the color layer. Do not claim their full
shadow/foliage quality has been accepted or compensate blindly with saturation.

**11 rebuilt native Release targets, 188 Python reference tests and seven storage
tests pass.** No skips or new dependency environment. Optional Matplotlib and
existing SWIG deprecation warnings do not affect the exercised numerical paths.

The final run retained 12 PNG comparisons plus compact JSON: 14,475,724 bytes
before its small separate manual review record. It pruned 86 PFM intermediates,
202,046,648 bytes, recording their names/sizes/hashes. The earlier complete run
retains its comparisons for the pixel-equivalence check; the failed attempt has
only compact reports/pruning record. Aggregate after final rendering is about
463.3 MiB / 1 GiB with 19.53 GiB free on D:. Each render run used a 64 MiB session
cap. No source, user render, committed fixture, active build or C: dependency state
was removed or duplicated.

Decision: **accept the experimental native color-control foundation; hold stock
accuracy and app promotion.** The next photographic gate is tone/exposure/readout
plus Portra-specific character authoring, not another analysis infrastructure pass.

## Commands And Next Work

From repository root, PowerShell:

```powershell
$b = 'cpp_engine/out/build/windows-msvc-vcpkg'
$py = "$b/research-python/film-reference-venv/Scripts/python.exe"
cmake --build $b --config Release --target dfee_scene_input_tests dfee_float_raw_reference -j 2
ctest --test-dir $b -C Release --output-on-failure
& $py -m unittest discover -s tests -p 'test_*reference.py'
& $py -m unittest discover -s tests -p test_research_storage.py
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/character-review --limit-mib 64 -- $py tools/film_character_reference.py --output test-outputs/character-review
python tools/research_storage.py status
```

Output must be a new child. `--cases daylight night reflective portrait` selects
the corpus. No service, endpoint, installer or shipping native dependency added.

Next is COLOR-01/Portra authoring: explicit tone/exposure/readout treatment and
researched own-stock palette parameters across all four subjects. The current
authored control recipe must not be silently renamed Portra 800. Keep the optical
paper comparator and its data limitations; no spectral solver is required to
develop a practical scene-referred film look. Full preview/export/app integration
and calibrated spatial reliability remain later gates.

Research reuse: [darktable color equalizer](https://docs.darktable.org/usermanual/development/en/module-reference/processing-modules/color-equalizer/)
and [OCIO 2.6 grading](https://opencolorio.readthedocs.io/en/v2.6.0/api/grading_transforms.html),
checked 2026-11-27, plus the existing engine's rational shoulder and matrix chain.
No third-party implementation was copied or new chemistry solver introduced.
