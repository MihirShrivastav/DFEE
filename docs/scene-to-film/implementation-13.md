# Implementation 13: Explicit Placement And Authored Portra 800

Date: 2026-11-27. Branch: `scene-analysis-v2`.
Implements [the approved placement review](exposure-placement-review-01.md).

## Delivered Boundaries

New offline modules:

- `tools/exposure_placement.py`: explicit placement ledger, selected-area meter,
  source/revision binding, saved proposal and scalar validation.
- `tools/portra_character_reference.py`: one-decode, fixed-placement comparisons
  of identity, prior authored control and a separately versioned Portra candidate.
- `dfee_float_raw_reference.cpp`: opt-in `portra800-authored-v1` recipe, reusing
  the existing native feature consumer. No duplicate Python color math.

This is a practical authored interpretation, not measured chemistry or a shipping
stock replacement. The native core API, legacy profiles, saved app edits, RAW
decoder defaults, installer, grain, bloom and halation are unchanged.

```text
technical scene, scene EV=0, existing qualified highlight policy
  -> film EV=0 -> native exposure-dependent color
  -> saved explicit readout EV -> optional authored OCIO tone grade
  -> unchanged pinned ACES view, view EV=0 -> display-encoded comparison

technical identity overview -> optional explicit region meter -> proposal only
                                                          -> accept/store scalar
```

Changing stocks never re-meters the source or modifies the saved readout scalar.
No automatic normalization on open, camera-name rules, histogram-driven stock
retuning, new solver or extra display tone mapper.

## Placement API

`area_meter(technical_rgb, scene_report, region, target_y)` uses normalized oriented
full-frame pixel-edge coordinates `(left,top,right,bottom)`. It integrates exact
fractional overlaps with the supplied technical grid's rectangular pixel supports.
Signed Y is `0.288 R + 0.7119 G + 0.0001 B`; zero/negative samples remain included.
The report records effective area, grid, nonpositive area fraction, mean/target Y,
scene identity/revision/EV and technical sample SHA256. It never mutates the source.

```text
suggested readout EV = log2(authored target Y) - log2(signed area-mean Y)
```

Reject invalid/outside/empty regions, nonfinite samples/controls, nonpositive mean
or target, and EV outside [-16,16]. No silent clamping or positive-only reweighting.
Signed/HDR samples are not clipped. The target is not recovered reflectance. The
measurement is on the native 768-edge technical identity proxy, not full-size RAW
samples or a guarantee of equal final display brightness. AREA reduction preserves
full-grid means, but arbitrary subregions depend on proxy resolution.

Meter schema: `dfee.area-meter.v1`. Placement schema: `dfee.readout-placement.v1`.
Set file: `dfee.readout-placement-set.v1`, containing per-case ledgers.

`placement(...)` defaults to the explicitly authored review EV. A meter proposal
does nothing unless `accept_meter=True`. Manual EV overrides an accepted proposal
while retaining its measurement/provenance. `validate_placement(...)` checks the
stored scalar and source binding without measuring pixels again. Changing source,
pixel revision or technical scene EV invalidates the ledger; stock identity and
display/crop metadata do not. Source hashes identify content, not a cryptographic
signature authenticating an externally edited ledger.

Capture reliability is still summary-only. Every proposal warns that highlight
regions require review; no automatic claim that a selected region is valid,
neutral or un-clipped. No source-color selection, reconstruction or whitening.

## Portra Candidate And Evidence

Sources checked 2026-11-27:

- [Kodak E-4040, January 2025](https://kodakprofessional.com/sites/default/files/2025-07/e4040.pdf):
  manufacturer-described natural skin reproduction, balanced color, high-speed
  negative-film latitude. Daylight/flash EI800, C-41. Does not specify numerical
  Oklab shifts, teal shadows or a display rendering curve.
- [Richard Photo Lab controlled comparison](https://richardphotolab.com/blogs/post/find-your-film-stock-and-exposure-comparisons):
  authored photographs from Mamiya 645AF/80mm, open shade, incident metering and
  neutral-preference Noritsu scans. The lab describes dense Portra 800 negatives
  at an extra exposure stop without a major color shift. These observations include
  lab readout and are not isolated film transfer-function measurements. This batch
  uses the published conditions/descriptions, not a numerical fit to those photos.
- [darktable exposure/area mapping](https://docs.darktable.org/usermanual/5.6/en/module-reference/processing-modules/exposure/)
  and [OCIO 2.6 grading](https://opencolorio.readthedocs.io/en/v2.6.0/api/grading_transforms.html):
  established exposure/grade concepts. Existing pinned library reused; no copied
  GPL application implementation or dependency download.

Own native profile ID: `authored:portra800-character.v1`. It does not inherit or
delta another stock/control. Each render serializes all actual parameters.

| Parameter | Shadow | Mid | Highlight |
| --- | ---: | ---: | ---: |
| Global chroma gain | 1.06 | 1.16 | 1.02 |
| Relative-chroma shoulder threshold | 0.28 | 0.26 | 0.24 |
| Shoulder strength | 0.6 | 0.9 | 1.4 |
| Cast a/L | -0.001 | 0.0015 | 0.0005 |
| Cast b/L | -0.001 | 0.0035 | 0.002 |

The 12 periodic Oklab hue nodes (0,30,...330 degrees) share:

```text
hue chroma gains: [1.02,1.04,1.02,0.98,0.92,0.94,0.98,1.01,1.04,1.02,0.98,1.00]
hue shifts deg:   [1,-1,0,-2,-4,-3,-1,0,-2,-2,0,1]
```

These are authored choices: restrained warm-neutral drift, modest midtone color,
small yellowward green displacement, small cyanward blue displacement and
smooth compression for high relative chroma. Node labels are coordinates, not
semantic masks. Broad periodic weights mean node values are not exact isolated
color outcomes. Native reliability weighting protects near-neutral hue selection;
casts remain explicitly independent of that weighting.

The separate authored readout grade uses linear ACEScg primary contrast 1.035,
shadow master 1.04 and highlight master 0.95, with existing OCIO default supports.
Complete values and processor IDs are saved. This modest grade is an appearance
choice, not an independently measured Portra toe/shoulder. ACES remains the only
display rendering/encoding transform. No artificial black pedestal added.

Illumination assumption: technical as-shot WB is already applied. No recovered
illuminant spectrum or automatically inferred tungsten/daylight film mismatch.
Night rendering therefore does not claim the unfiltered tungsten response of a
daylight-balanced film. Stock transport, grain and detailed negative/scan physics
remain separate work, not secretly approximated by a global orange overlay.

## Evaluation And Findings

Default authored review placement: daylight +2, reflective +2, night +1, portrait
+1 EV. These are explicit corpus review entries, not engine scene detection or
calibrated camera gain. CLI overrides and saved-ledger replay are available.

Each equally scaled comparison contains three left/right rows:

1. Identity zero / identity placed.
2. Prior combined control placed / Portra color placed.
3. Portra color+tone placed / Portra color+tone zero.

Four sequential RAWs, a 768-edge overview and two 256-edge crops each. Candidate
palette and tone can be separated visually at identical placement. Producer review
flags remain pending; actual image inspection is recorded in a separate review
record rather than retroactively rewriting the producer.

### Completed Runs And Review

Main four-case run: `test-outputs/portra-placement-20261127`, complete in 155.55 s.
Root report SHA256:
`825c573d2fa0809f36baed409e37dee993892f894ba20ed4cec2179eee4421e4`.
Native executable SHA256:
`12101e3a07f381426b025484b5cfa7230ef5c54d9b72591dc9fa735c2d710161`.
Native Portra overview times: 0.369 / 0.376 / 0.372 / 0.268 seconds for
daylight/night/reflective/portrait. No shipping preview/cache/GPU claim.

All four overview comparisons inspected, plus lighthouse cloud/tower boundary,
night lamp, car headlamp/chrome and portrait skin crops. Observations:

- Placement makes the main visibility improvement without re-metering each stock.
  Lighthouse/cloud structure and foreground are more legible at the declared +2.
  Color changes are restrained here; this is not evidence of a strong film match.
- Portrait: candidate increases warm skin/midtone color relative to identity at
  the same +1 EV; the prior combined control has a different more golden rendering.
  Candidate tone slightly increases separation. Skin texture remains visible in
  the inspected crop. One model/lighting setup does not qualify diverse skin tones.
- Reflective: red paint becomes richer than identity at equal +2 placement, while
  chrome/headlamp structure remains visible. Upper paint highlights remain lighter
  than shaded panels. No obvious new detached outline or broad halo in that crop.
- Night: +1 retains a dark sky rather than normalizing it to daylight. Candidate
  preserves strong colored signals. Lamp core remains flat with its existing bright
  boundary/greenish surround; no detail recovered or boundary fix claimed. No new
  broad purple wash observed. Noise and source-highlight limitations remain.
- Candidate color/tone is deliberately modest, especially in the lighthouse.
  This is an initial usable authored look, not finished Portra identity or a
  reason to exaggerate all controls merely to make a larger difference.

The example portrait meter measured mean Y=0.153831825 on its declared technical
proxy and proposed +0.226642905 EV to reach authored target 0.18. It was **not
accepted**; the reviewed +1 EV remained applied. This demonstrates why an arbitrary
area target is not a substitute for photographic judgment or a skin-reflectance
measurement. The unchanged proposal, region and target are retained in the ledger.

### Display-Range Check And Real Replay

The main reports flagged night output channels numerically above one: identity
+1 had 2,499; Portra color+tone +1 had 2,818. Count alone cannot distinguish a
meaningful clipping problem from a tiny processor excursion. Added minimum,
maximum and PNG-clamp-delta reporting, then reran **night only**, reusing the saved
placement file, rather than decoding all four again.

Replay: `test-outputs/portra-placement-replay-night-20261127`, complete in 21.76 s.
Root report SHA256:
`609f5e99c62f4b4b1c58ba7f1b449fb6189fe5a2fb0a2d1b26764b631bd2d45a`.
All six overview variants peak at 1.0000066757202148, with maximum PNG range
clamp delta 0.00000667572021484375, far below one 8-bit code step. No negative
display samples there. The maximum excursion already exists in identity with
the pinned processor; it is not evidence of a large candidate-only overflow.
This check does not establish exact internal floating-point cause or remove
the ordinary ACES highlight rendering/uncertain-capture limitations.

All three night replay PNG SHA256 hashes match the original run byte-for-byte.
The saved ledger retained exactly +1 EV without re-metering. Replay also exercises
the final stricter validation flags; original producer/source hashes remain
historical, not rewritten after additive reporting/validation changes.

### Validation, Retention And Next Gate

Twelve placement/readout tests cover known EV scaling, exact fractional overlaps,
geometry/orientation/noncontiguous arrays, AREA mean consistency, signed/HDR input,
invalid controls/regions, explicit acceptance/manual override, stale/malformed
ledgers, source/stock independence, JSON scalar replay and pre-PNG range reporting.
The guarded native self-test adds exact black and 96-hue sweeps at five exposure
levels for this actual authored profile; generic character continuity/locality/
signed-HDR tests remain in the native suite. Numerical tests are not film matching.

Final **205 Python reference tests, 11 native CTest targets and seven storage
tests pass**, plus the guarded native profile self-test. No dependency conflict
or skipped numerical path. Existing optional Matplotlib/SWIG warnings do not affect
the exercised numerical API. No source photo or committed golden was changed
or rebaselined.

Main retention: 12 PNGs plus compact reports/placements, 19,339,979 bytes before
manual review. Pruned 50 own PFM intermediates, 126,631,616 bytes. Night replay:
three PNGs plus compact reports, 4,805,428 bytes; pruned 14 PFMs, 34,345,157 bytes.
Names/hashes/sizes remain in the reports. Aggregate after both runs is 511.52 MiB
/ 1 GiB, with 19.45 GiB free on D:. Each run used a 64 MiB session cap; no bulk
C: artifacts, copied RAWs or duplicated environments.

Decision: **accept the offline placement/ledger controls and Portra candidate as
a reviewable prototype; hold stock-accuracy claims and automatic app promotion**.
The next gate is user photographic review of these actual renders, then a focused
Portra v2 pass on the observed palette/tone gaps and broader subjects. Do not
repeat exposure infrastructure or invent automatic metering to unblock that work.
Fresh-path preview/export/app wiring remains separate from this offline delivery.

## Reproducible Commands

```powershell
$b = 'cpp_engine/out/build/windows-msvc-vcpkg'
$py = "$b/research-python/film-reference-venv/Scripts/python.exe"
cmake --build $b --config Release --target dfee_float_raw_reference -j 2
& $py -m unittest discover -s tests -p 'test_*reference.py'
ctest --test-dir $b -C Release --output-on-failure
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/portra-placed-review --limit-mib 64 -- $py tools/portra_character_reference.py --output test-outputs/portra-placed-review --meter 'portrait=0.40,0.30,0.60,0.50,0.18'
python tools/research_storage.py status
```

The meter in this command is an explicitly authored example skin-area rectangle,
not an automatic skin detector, gray card or instruction to apply its proposal.
Use `--accept-meter portrait` to accept; `--readout portrait=1.25` overrides it.
For exact scalar replay, replace those controls with
`--reuse-placement test-outputs/portra-placed-review/placements.json` and use a new
output child. Selected cases must be covered by the saved file; new controls cannot
be combined with replay for the same case. `--cases portrait` selects a smaller run.

Native controls can be exercised separately through the storage guard:

```powershell
python tools/research_storage.py run --output test-outputs/portra-native-controls --limit-mib 1 -- "$b/Release/dfee_float_raw_reference.exe" --self-test test-outputs/portra-native-controls
```

No service/endpoint added. The existing runners keep their original defaults.
Own PFM files are validated, hashed and pruned; keep compact reports, placements
and reviewed PNG comparisons. Aggregate budget remains 1 GiB with 5 GiB free-space
reserve. No RAW copies, cloned build/dependency environment or C: bulk outputs.
