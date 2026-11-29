# Gold 200 Complete Offline Build

2026-11-29. Branch `scene-analysis-v2`. Approved scope: build the complete authored
offline appearance, test it and integrate the render command. Desktop migration,
absolute camera exposure calibration and measured film chemistry are not claimed.
Sources/character: [guide](gold200-color-character-guide.md).
Qualified cast mechanism: [G1](gold200-cast-foundation-01.md).

## Execution Plan

- [x] G2a: independent Gold tone, toe/shoulder and color/depth/chroma parameters;
  identity, tone-only, palette-only, cast-off and full controls.
- [x] G2b: numerical stage replay, neutral targets, color/exposure continuity,
  neutral-centered casts, signed/HDR, exact off and old-stock isolation.
- [ ] G3: six RAWs, fixed-placement and compensated film-exposure brackets;
  inspect actual images and relevant crops, refine only on demonstrated failures.
- [ ] G4a: separate restrained grain/bloom/halation finish; review off/on and native
  crops. Preserve existing algorithms and prior stock finish coefficients.
- [ ] G4b: `gold200` command, full-profile hash, explicit placement/film/readout EV,
  clean user exports, regression tests and final accept/revise/hold decision.

## Authored Targets Declared Before Rendering

These are digital appearance goals, not Kodak measurements. Composite neutral
windows are measured after the pinned ACES view, in display-linear Y:

| Input EV | Allowed Y |
| --- | --- |
| -3 | .002 .. .015 |
| -1 | .04 .. .10 |
| 0 | .13 .. .18 |
| +1 | .27 .. .42 |
| +2 | .48 .. .66 |
| +3 | .66 .. .84 |
| +5 | .86 .. .98 |

Gray-region composite log-Y slope: 1.15..1.70. Exact black; no raised black floor.
Strictly increasing neutral brightness over -8..+5 EV, continuous bounded tone
and cast response, and no new hue-wrap discontinuities or material hue folds.
Protect low-chroma warm coordinates from excessive saturation (nominal C/L gain
at .03/.08 no more than 1.35). Cast increment norm no more than .0035 and rate
no more than .0035 per EV for this first restrained appearance, not a generic
engine limitation. Extreme source chroma must remain compressed rather than
being pushed to one flat saturation plateau.

The intended nominal appearance has full reds/yellows, clear blue/cyan color,
dense differentiated foliage, believable gently warm skin and smooth bright-color
roll-off. Tone must stand on its own; warmth cannot excuse a washed-out result.
Near-neutrals may follow the small declared locus without automatic whitening.

G3 uses fixed input placement: flower/car/lighthouse/boat +2 EV and studio
portrait/night +1 EV, matching existing review choices. These are not automatic
or radiometrically calibrated. Creative film EV and readout EV are recorded
separately. No image histogram fitting or per-image profile coefficients.

## Boundaries

Fresh `CharacterProfile`, not a Portra/K64 subclass or legacy Gold YAML import.
Existing evaluator and native decode are reused. Published Gold exposure examples
inform qualitative decisions but are not scanned colorimetric targets. All new
profile/finish coefficients are authored. Any refinement keeps its failed result
and explains the change; acceptance windows are not silently relaxed.

Use the active build/shared research interpreter, sequential RAW cases, guarded
new `test-outputs` children, compact reports/crops and immediate float cleanup.
User exports remain separate. Exact commands and final findings follow below.

## G2: Local Response Delivered

`cpp_engine/include/dfee/research_gold200.hpp` defines one independent profile,
with identity/tone/palette/cast-off/full controls. Neither prior stock nor shipping
Gold YAML is imported. The existing monotone response, periodic hue interpolation,
relative-chroma compression, selective density and three-zone cast are reused.
No new solver or dependency. Coefficients are authored, not Kodak curve fits.

`tools/gold200_reference.py` consolidates numerical, photographic, bracket and
finish review modes. `dfee_character_cast_reference --gold-samples` adds a versioned
diagnostic without changing the original cast CLI. RAW recipes are separately
versioned; full profile objects are compared across synthetic/native RAW output.

Numerical record: `test-outputs/gold200-numerical-v3-20261129/numerical.json`.
1,800 authored hue/chroma/exposure coordinates per control, plus 417 dense neutral
samples. Independent PCHIP/matrix/color/cast replay maximum relative error below
1e-6. Composite gray slope 1.3833; neutral display-linear Y at -3/-1/0/+1/+2/+3/+5
EV: .00328/.05132/.14768/.34317/.56495/.75837/.91436. All predeclared windows pass.
Low-chroma warm maximum relative-chroma gain 1.264; hue-neighbor steps range
4.637..5.708 degrees for 5-degree input increments, including the hue wrap.
Cast increment norm .001783 and maximum change .000975/EV meet their bounds.
Exact identity/black, signed bypass, HDR transport, EV equivalence and unrelated-
content locality pass. Additional compression sweeps remain strictly ordered.

Two initial harness failures are retained, not hidden: v1 passed a flattened
array to the existing HxWx3 sRGB decoder; v2 incorrectly demanded a compressed
blue HDR swatch remain above one. The corrected HDR check verifies above-one
transport using a bright red sample and signed transport separately. It does
not forbid legitimate color compression. No profile coefficients or appearance
targets were changed to make these tests pass. The first photographic attempt
also exposed the generic verifier's legacy identity recipe-name assumption;
the runner now explicitly verifies the new identity control's exact bypass.

Reproduce from repository root with the shared research Python (`$py`):

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
& $py tools/research_storage.py status
& $py tools/research_storage.py run --output test-outputs/gold-numerical-new --limit-mib 16 -- $py tools/gold200_reference.py --output test-outputs/gold-numerical-new --mode numerical
& $py tools/research_storage.py run --output test-outputs/gold-photos-new --limit-mib 64 -- $py tools/gold200_reference.py --output test-outputs/gold-photos-new --mode photos
& $py -m unittest tests.test_gold200_reference tests.test_gold200_cast_reference -q
```

G2 numerical controls are accepted. Photographic/finish acceptance is a separate
gate below, not implied by these passes. No app/default or old-stock changes.
