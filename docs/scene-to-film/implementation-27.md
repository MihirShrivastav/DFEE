# Implementation 27: K64 Frozen-Palette Shoulder Comparison

Date: 2026-11-28. Branch: `scene-analysis-v2`.
Scope: offline upper-tone controls and six-photo evaluation. No app promotion.
Companions: [cause audit](implementation-26.md),
[family completion ledger](kodachrome64-family-coverage-01.md).

## Purpose And Reuse

Test the identified extra upper-tone lift before refining color families. Keep
camera input, analysis, palette, explicit placement and pinned ACES view fixed.
No saturation compensation, automatic exposure fitting, highlight recoloring,
new solver or glow/sharpening/grain adjustment.

Reuse the existing native monotone scene-EV curve and the existing independent
SciPy PCHIP replay. The [official PCHIP documentation](https://docs.scipy.org/doc/scipy/reference/generated/scipy.interpolate.PchipInterpolator.html)
describes monotonicity-preserving interpolation and continuous first derivatives.
This is a reuse decision, not a newly calibrated film characteristic curve.

## Controls And API

`research_kodachrome64.hpp` adds `authored_kodachrome64_shoulder(name)`:

| Control | Change from original tone at input EV +2 / +3 / +5 |
| --- | --- |
| original | 0 / 0 / 0 EV |
| mild | -0.25 / -0.30 / -0.25 EV |
| firm | -0.50 / -0.60 / -0.50 EV |

All other knots, all palette/depth/chroma controls and zero added cast are
unchanged. The words mild/firm name authored controls, not measured K64 grades.
Existing tone/color recipes and saved profile identities remain unchanged.
New offline RAW recipes are `kodachrome64-shoulder-mild01` and
`kodachrome64-shoulder-firm01`; neither becomes a default.

The existing native sample executable adds an independent `--shoulder-samples`
mode. Request schema `dfee.k64-shoulder-samples.v1` contains `samples`: 1-20,000
finite RGB triples. Response schema `dfee.k64-shoulder-controls.v1` contains
`profiles` and `rows` for original/mild/firm, with native intermediate traces.
Existing no-argument and `--color-samples` contracts are preserved.

`tools/kodachrome64_shoulder_reference.py --output NEW [--cases ...]` runs
the dense numerical comparison and selected RAW cases sequentially. Default:
all six supported K64 review cases. It rejects existing output paths and invalid
or duplicate cases. Report schema: `dfee.k64-shoulder-reference.v1`.
It logs case/placement/progress and failures, records producer hashes, retains
profile controls and original target misses, and verifies unchanged inputs.
No endpoint, desktop control, environment or shipping dependency was added.

## Numerical Findings

8,213 authored swatches per control, 24,639 native traces total. Independent
replay matches final float output exactly; maximum normalized intermediate
error is below 1.72e-14. The palette is checked for exact equality across arms.
Black and negative-Y bypass remain exact; signed/HDR stress results are finite.

The dense [-16,+16] EV sweep remains strictly increasing. Response at and below
0 EV is identical. Changing neighboring upper knots affects interpolation between
0 and +1 EV even though those two knots are unchanged:

| Control | Maximum 0..+1 difference | Composite gray log-Y slope | Original target misses |
| --- | --- | --- | --- |
| original | 0 EV | 1.34320 | None |
| mild | 0.02195 EV | 1.35151 | +2 and +3 EV |
| firm | 0.04888 EV | 1.36168 | +2, +3 and +5 EV |

Gray placement remains unchanged. Original neutral windows were not loosened.
At input +2 EV, display-linear Y changes 0.59211 -> 0.54663 -> 0.50006;
at +3 EV, 0.76503 -> 0.72330 -> 0.67722. The original +8 EV anchor is
unchanged. More restrained highlight lift necessarily changes brightness; this
is not free saturation recovery or proof of a more accurate historical stock.

## Actual Photographic Review

Retained comparison order is **original / mild / firm**, identical nominal film
EV in each arm. Input placement: daylight/reflective/flower/boat +2 EV,
portrait/night +1 EV. These are declared input placements, not automatic fits or
creative brackets. This batch does not repeat the previous -1/0/+1 RAW renders.

Overviews are 128-pixel long edge; crops are native-scale 96-pixel squares.
Both are fixed-scale comparisons, not zoom-to-fit per arm. All twelve PNGs were
opened for review. Tiny overviews support coarse balance only, not detailed
palette, banding, acutance or full-frame artifact qualification. Narrow portrait
panel headings truncate the trailing exposure text; control names remain visible
and all arms have the identical exposure recorded in JSON.

| Case | Observed at retained scale | Limits |
| --- | --- | --- |
| Flower | Bright petal crop becomes slightly deeper/more yellow toward firm; sky/foliage differences remain modest | Near-white petal areas remain pale; not recovered highlight color or complete yellow-family qualification |
| Portrait | Slightly deeper bright skin toward firm; no obvious new neutral cast in the inspected crop | Crossing hair and one skin example; not diverse-skin acceptance or removal of all pale highlights |
| Reflective red car | Red body remains strong; bright red/chrome crop changes subtly, not a newly organized red palette | Cannot infer neighboring-red or emitter separation from this crop |
| Lighthouse/daylight | Restrained changes in bright structure/sky; no obvious new tint at overview scale | Native crop mostly covers a bright edge; insufficient foliage-family evidence |
| Night | Lamp remains visually neutral and the frame retains its dark structure | Crop is nearly uniform lamp core, not its boundary; does not qualify halos or recover missing source information |
| Boat | Blue sky, cyan water and white subject remain distinct at coarse scale; differences small | Native crop largely sky/noise; not blue-cloth or broad texture evidence |

Technical source identity, full-resolution statistics and geometry match each
case's prior accepted camera baseline. Native samples were checked against actual
PFM pixels before retention. Source hashes and worker controls remain in each
transport record. Grain, bloom and halation are off in this comparison.

## Decision And Next Gate

**Retain mild as a next-pass comparison control; hold replacement of v1.** It
provides a smaller brightness change than firm. Firm remains a useful stress
comparison, not the winner because it appears darker or richer. Selecting either
as the next tonal foundation requires review of the changed upper-neutral goals.

The experiment supports a modest tone/view contribution, not the claim that
shoulder editing solves the palette. All eleven family-ledger rows remain
partial. Next: effective hue/chroma/depth/compression evaluation for each family,
including adjacent pairs, low-lightness warm colors, bright material versus
reflection, blue/cyan/violet boundaries and skin/material overlap. Keep the
original and mild controls available so color tuning cannot hide a tone tradeoff.
Do not silently change the shared hue kernel, invent per-hue film measurements,
or use texture to close a failed color-family row.

## Retention And Reproduction

Final verification: **424 research tests pass**, zero failures/errors/skips,
116.68 seconds; **all fourteen native CTest suites pass**, 37.81 seconds. Eight
focused shoulder tests cover profile isolation, curve progression, independent
native replay, signed/HDR behavior, malformed controls, output rejection and
exact archival retention. The nested zero-budget rejection in the research
suite is deliberate guard-test coverage, not a failed photo producer. The
optional Colour plotting warning does not affect the numerical/view/PIL paths;
no plotting test was skipped. Legacy desktop/export behavior is not newly
qualified by these research suites.

`test-outputs/k64-shoulder-photos-20261128` retains 909,608 bytes (about 0.87 MiB),
including overview/crop PNGs, numerical report and per-case provenance. Observed
session peak: 1,794,325 bytes, below the declared 2 MiB limit. All 48 generated
PFMs were hashed/pruned after validation. Each original native report is retained
losslessly as `CASE/report.json.gz`, with compressed/uncompressed hashes, sizes
and exact decompression verification. No original technical evidence was
replaced with a lossy summary. Open these with Python `gzip.open` and `json.load`.

An earlier regression attempt was interrupted and has no completion report;
`k64-shoulder-regressions-20261128` is not a passing test result. The separate
final regression destination is authoritative. No source/reference photos,
active builds, prior baselines or shipping profiles were deleted or changed.
Final aggregate: 1022.71 MiB / 1024 MiB, with 18.37 GiB free on D:. The interrupted
attempt contains no retained scratch files. The final regression session peak
is 1 MiB and its guard record confirms successful completion.

From `D:\Codebases\DFEE`, PowerShell:

```powershell
python tools/research_storage.py status
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_float_raw_reference dfee_kodachrome64_tone_reference --parallel 2 -- /v:q
python tools/research_storage.py run --output test-outputs/k64-shoulder-next --limit-mib 2 -- $py tools/kodachrome64_shoulder_reference.py --output test-outputs/k64-shoulder-next
python tools/research_storage.py run --output test-outputs/k64-shoulder-tests-next --limit-mib 1 -- $py tools/run_engine_regressions.py --output test-outputs/k64-shoulder-tests-next --group research
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py status
```

Commands require a new output directory and sufficient aggregate headroom at
startup. The currently retained run does not imply another 2 MiB reservation
will fit. Check before reproducing; no raised cap, duplicate environment/build
or C: spill. Budgets are storage limits, not runtime limits.
