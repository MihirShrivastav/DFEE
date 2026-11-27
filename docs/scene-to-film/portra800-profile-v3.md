# Portra 800: Authored Profile V3

Date: 2026-11-27. Branch: `scene-analysis-v2`.
Status: offline implementation; retain for appearance review, not app promotion.
Implementation commit: `c6bab95`.

Subsequent user review rejects the washed-out appearance. V3 remains a preserved
comparator, not an accepted stock look. [Curve/readout design 01](film-curves-readout-design-01.md)
supersedes the next-gate recommendation below: tonal foundation before palette tuning.

Companions: [character guide](portra800-color-character-guide.md),
[approved design](portra800-parameter-design-v3.md),
[original proposal](portra800-parameters-v3.proposed.json),
[v2 comparator](portra800-profile-v2.md).

## What Changed And Why

Implemented `authored:portra800-character.v3` with the existing native profile
types, periodic hue interpolation and monotonic chroma curves. No new solver,
dependency, decoder or stock-relative coordinate system. This is an authored
scan-like interpretation, not measured Portra chemistry or calibrated reproduction.
The research/reuse decision and sources remain in the approved design and guide.

- Moderate stronger warm color gets slightly more room in the mid chroma curve.
- Green amplification is moderated; blue retains its cyanward direction.
- Violet/pink gains are reduced, and the blue hue warp reaches less into violet.
- Tone, selective lightness, neutral casts, global gain, input placement and ACES
  remain the v2 controls. Fixed parameters do not imply identical output luminance:
  changing hue/chroma can change scene Y and the nonlinear viewed result.

The entire native numerical profile matches the original proposal within 1e-12,
including all zone gains, shifts, lightness controls, curves, casts and tone knots.
The implementation has its own ID; the original proposed pack remains unchanged.
The runner also verifies the twelve-node periodic interpolation contract.

The v2 recipe and existing runner default remain available unchanged. New optional
modes isolate v3 hue changes, chroma changes and their combination. Ablations
start from v2, not identity, so unchanged tone/casts/depth cannot confound them.
Five variants fit the existing six-variant native bound. Exposure brackets use a
separate three-variant batch rather than widening that limit.

## Effective Response

Independent Colour 0.4.6 D65 Oklab metrology, full native material output before
readout/view. Input is fixed scene Y-EV 0; r means input C/L. These are derived
software measurements of authored controls, not measurements of physical film.

| Pointer | V2 gain | V3 gain | V2 hue delta | V3 hue delta |
| --- | ---: | ---: | ---: | ---: |
| h45, r.10 | .9941 | .9777 | +.026 | +.154 |
| h45, r.25 | 1.0564 | 1.0926 | -.235 | -.117 |
| h135, r.10 | 1.4849 | 1.4455 | -6.392 | -6.396 |
| h225, r.10 | 1.7586 | 1.8278 | -22.133 | -21.062 |
| h285, r.25 | 1.5364 | 1.4516 | -12.874 | -4.900 |
| h315, r.10 | 1.5483 | 1.3626 | -4.677 | +2.916 |

**76/77 authored target checks pass; the aggregate target result is false.**
The single miss is h285/r.25 chroma gain 1.451632 versus the maximum 1.450000.
Its hue displacement passes. The target was not relaxed, and coefficients were
not adjusted to disguise a 0.11% relative overshoot of an authored bound.
Retain the exact proposal as the review candidate, with this explicit exception;
do not label it fully target-qualified or infer photographic accuracy from it.

The atlas has 2,425 points: identity, v2, v3 hue-only, v3 chroma-only and full v3;
five Y-EVs, one neutral and four chroma levels, with 15-degree hue sampling.
Original v1/v2 and foundation self-test atlases retain their existing keys/counts.
The yellow hue window is conservatively encoded as -9..+2 degrees; other windows
follow the design table directly. Near-neutrals are excluded from ratio-based
exposure gain limits, not silently reported as saturated colors.

Native v3 invariants cover exact black, restrained neutral drift, signed/HDR finite
output, 5-degree hue sweeps without folds, one-stop hue continuity, monotonic
chroma above the near-neutral cast region, extreme-blue compression, composition
independence, source immutability and exact trace/image parity. Fixed-Y sweeps use
the same ProPhoto Y definition as the design, not a fixed Oklab L surrogate.

## Photographic Evaluation

Retained evidence:

- `test-outputs/portra800-v3-controls-20261127`: synthetic controls/targets.
- `test-outputs/portra800-color-v3-20261127`: five-RAW ablations, 144.46 seconds.
- `test-outputs/portra800-v3-brackets-20261127`: compensated exposure follow-up.
  All five RAWs completed in 151.87 seconds, with three variants per case.

Cases are the existing lighthouse, Fuji night lamp, reflective red car, supported
portrait and flower. Technical scene/view EV are zero; explicit input placements
are respectively +2/+1/+2/+1/+2 EV. These are declared review conditions, not
stock defaults, camera calibration or automatic histogram fitting. Creative film
EV is zero for ablations. Readout counters only the deliberate +/-1 film bracket.
No case-specific stock coefficients. Pinned ACES 2.0 SDR viewing is unchanged;
OCIO output is already encoded and receives no second sRGB encoding.

Inspected the actual synthetic atlas, all five overviews and selected lamp,
chrome, portrait and petal crops, not only numerical traces:

- Lighthouse: cyanward sky remains; masonry/cloud structure is retained. This is
  still a subdued scene, not a newly sunlit or brightness-matched photograph.
- Flower: richer cyan-blue sea/sky versus identity, red petals remain present,
  and foliage retains separation. V3 versus v2 is modest, not a blanket vibrance
  increase. Pale flower tips remain pale rather than being painted yellow.
- Portrait: no conspicuous broad skin boost; warm hair/lips remain. Differences
  are small on this fair-skinned portrait. It cannot qualify other skin/lighting.
- Car: red paint and reflected cyan-blue retain body; chrome structure remains.
  Colored reflections are not assumed to be neutral highlights.
- Night: dark blues and warm emitters retain their identities. No additional
  spatial glow or new purple lamp-core cast. The inherited clipped boundary and
  unknown source intensity remain unresolved; this palette change does not fix them.

Nominal full-v3 overview PNG clamp error is zero except night at 6.67572e-6,
the existing tiny viewing overshoot. Material/display measurements are retained
separately. Overview traces match native float image samples exactly, point and
image viewing agree within 3e-6, and viewing leaves source samples unchanged.

All five compensated bracket overviews were inspected. Palette changes remain
modest without visible hue discontinuities; no broad portrait-skin failure was
seen. Tone/readout compensation is not an exact inverse of material development,
so some contrast/brightness difference remains and is not labeled push/pull.
These images support retaining the candidate, not matching a particular lab scan.

Validation: **227 Python reference tests pass; 11/11 CTest targets pass**, including
15 scene-input groups. Tests include keeping failed authored targets visible,
detecting parameter transcription drift, preserving legacy variant defaults and
ensuring all variant labels fit the selected crops. Colour's optional Matplotlib
warning does not affect the used numerical/viewing API; no test was skipped for it.

## Reproduction And Retention

Use a new output child each time; existing paths are rejected. No app/server is
started or changed. From the repository root in PowerShell:

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_scene_input_tests dfee_float_raw_reference
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/portra-v3-review-NEW --limit-mib 128 -- $py tools/portra_color_reference.py --output test-outputs/portra-v3-review-NEW --mode v3
python tools/research_storage.py run --output test-outputs/portra-v3-brackets-NEW --limit-mib 128 -- $py tools/portra_color_reference.py --output test-outputs/portra-v3-brackets-NEW --mode v3-brackets
& $py -m unittest discover -s tests -p 'test_*reference.py'
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py status
```

`--controls-only` skips RAW rendering. `--cases` selects named existing fixtures;
`--placement CASE=EV` is explicit input placement, not stock tuning. Existing
default `--mode v2` and its six comparisons are unchanged. No new API endpoint.
Reports retain executable/runner/view hashes, native profiles and exposure context.

Each batch has a 128 MiB cap under the aggregate 1 GiB/5 GiB-reserve guard. No
full-size render dumps or duplicate environments. Proxies are regenerable: after
validation they are pruned with hashes/sizes retained. Original photos, visual
references, app profiles, saved edits, installer, grain and spatial effects remain
untouched. Missing proxies in historical reports must not be mistaken for retained
files. Compact JSON, atlas PNGs, overviews and selected native-proxy crops remain.

The ablation/bracket batches retained 33.97/25.11 MiB and pruned 92/62 regenerable
files respectively, with zero PFM files remaining. Synthetic controls and both
batches added about 67.29 MiB overall. Post-session aggregate: 679.70 MiB; D: free
19.19 GiB. The generator's `visual_review: pending` is immutable execution
metadata; this document and each batch's separate `review.json` supply the
subsequent human/assistant inspection record, without rewriting producer output.

## Decision And Next Gate

Retain v3 as a bounded offline refinement for user appearance review; preserve v2.
Hold app/default promotion and claims of exact Portra reproduction. One authored
numerical bound is narrowly missed. Broader skin, mixed-light and saturated pink/
violet material coverage remains needed; the Canon pink-clothes sRAW is still an
unsupported technical-input case, not a missing photo or approved TIFF substitute.
Next: review these actual outputs, then target demonstrated appearance failures
or propose app integration separately. No further solver/engine rewrite is implied.
