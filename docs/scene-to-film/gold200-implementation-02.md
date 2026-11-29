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
- [x] G3: six RAWs, fixed-placement and compensated film-exposure brackets;
  inspect actual images and relevant crops, refine only on demonstrated failures.
- [x] G4a: separate restrained grain/bloom/halation finish; review off/on and native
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

## G3: Photographic Review

`test-outputs/gold200-photos-v2-20261129`: six complete full-size technical
decodes (lighthouse, night, reflective car, portrait, flower, boat), four local
controls each at 512-pixel edge, selected 128-pixel crops. Columns/rows are
identity, tone / cast-off, full. The profile object matches the synthetic
contract exactly, including metadata and coefficients; no per-photo retuning.

Assistant opened all six overviews and selected sky, architectural neutral,
chrome/paint, portrait and lamp crops. Sky/water have deeper blue/cyan separation;
flower reds/yellows are full, foliage is denser and varied, skin retains a warm
appearance, and chrome remains distinct from red paint. The small neutral cast
is intentionally much less visible than palette/tone. No broad purple wash,
new dark outlines or sign-wide glow were visible. These are subjective scoped
findings, not proof of a uniquely correct Gold appearance. Saturated reds are
deliberately strong; broader red fabrics/skin still need user review.

The initial portrait crop covered hair, not a cheek. Finish/final bracket review
uses `[1750,2400,128,128]` for actual cheek texture. The initial lamp crop mostly
covered its core; final review adds `[3550,350,128,128]` for the light boundary.
The complete face is inspected in the overview, not claimed as a native full-face
qualification. No source/reference photos were altered to improve the result.

`test-outputs/gold200-brackets-20261129` retains the initial inverse-EV compensated
sweep. Its labels ev0..ev5 are variant indices: film EV -2/-1/0/+1/+2/+3, not
the actual EV labels. The final sweep is separately and explicitly labeled:
`test-outputs/gold200-brackets-final-20261129`. Portrait, flower and night each
include six exposures, inverse-EV compensated panels and `*-fixed.png` panels
at unchanged readout EV 0, plus native crops. This records both exposure and
readout effects rather than mistaking compensation for a change in chemistry.
Compensation is exactly minus creative film EV, not an image/median/skin fit and
not a promise of matched brightness through a nonlinear curve.

Within the compensated sweep, heavier exposure gently softens bright color and
tonal separation; there is no abrupt neutral cast jump. Fixed-readout exposure
changes are naturally much larger. Night is dark at the declared placement;
there is no automatic brightening or tungsten spectrum inference. Unreliable
highlights retain the existing explicit policy and its limitations.

One RAW decode per case/experiment; local controls follow the existing reduced
linear proxy route. Whole-image traces are checked against isolated native pixel
responses in the final bracket/finish runner. This qualifies source locality,
not full-resolution nonlinear sampling commutation.

## G4a: Finish Review

`test-outputs/gold200-finish-20261129`: portrait, flower and night, paired base/
finish overviews and native 128-pixel crops. Existing optics run before Gold
characterization; source exposure is applied once, and analysis is refreshed
after spatial processing. Existing deterministic grain runs after ACES, in
linearized display RGB, with a fixed source identity and native crop origin.
No additional acutance/sharpening and no new grain algorithm.

The full finish is `authored:gold200-finish.v1`: strength .22, size .28, roughness
.40, chroma .08; bloom .006 at .08 mm virtual-frame sigma; halation effective
gain .0003 at .035 mm with return vector [1,.15,.03]. These are authored positive
readout controls. `target_pgi:44` is an internal generator setting, not a Kodak
measurement or conversion. The 36 mm virtual long edge is an appearance geometry,
not a claim about the source camera's sensor or film-base dimensions.

Assistant opened cheek/flower/lamp-edge crops and finish overviews. Native grain
is visible and fine; reduced previews correctly attenuate it. Tone/palette remain
recognizable; no broad red glow or detached lamp boundary was seen. Finish is
accepted for the offline Gold preset. Exact zero-grain identity, repeatability,
source/crop coordinates and full exposure/analysis ownership are also checked.

Reproduce additional sessions (always use new directory names):

```powershell
& $py tools/research_storage.py run --output test-outputs/gold-brackets-new --limit-mib 64 -- $py tools/gold200_reference.py --output test-outputs/gold-brackets-new --mode brackets --cases flower portrait night
& $py tools/research_storage.py run --output test-outputs/gold-finish-new --limit-mib 64 -- $py tools/gold200_reference.py --output test-outputs/gold-finish-new --mode finish --cases portrait flower night
```

This evidence is compact and regenerable: float proxies were pruned after review
image creation and native JSON losslessly archived. Early sessions did not retain
individual proxy hashes; their retained native archives and commands remain.
The final runner additionally records the exact removed proxy names/hashes/sizes
and archive path. Earlier crops must not be mistaken for available float maps.
