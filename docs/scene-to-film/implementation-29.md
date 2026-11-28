# K64 Coordinated Palette And Exposure Review

Date: 2026-11-29. Branch: `scene-analysis-v2`.
Decision: **retain v2 as the next working authored palette for review**, not a
calibrated K64 match, final tone decision or app/default promotion.

## Scope And Reuse

One profile must respond coherently to local exposure, hue and chroma across
different photographs. No image-specific coefficients, semantic skin exemption,
histogram-based stock retuning or new solver was introduced. The existing smooth
hue controls, chroma curves and selective depth controls were sufficient.

[darktable's color equalizer documentation](https://docs.darktable.org/usermanual/5.6/en/module-reference/processing-modules/color-equalizer/)
supports treating hue, saturation and brightness as distinct selective controls;
we reused our existing operators, not darktable code or a new guided filter.
[ACES chroma-compression documentation](https://docs.acescentral.com/system-components/output-transforms/technical-details/chroma-compression/)
also reinforces that final-view colorfulness is not identical to material chroma.
The viewing transform stayed fixed; no inverse-ACES saturation compensation.

All parameters are **authored**, not measured K-14 chemistry. See the exact
[v2 parameter manifest](kodachrome64-parameters-v2.json) and the
[appearance guide](kodachrome64-color-character-guide.md).

## Delivered Controls

`authored_kodachrome64_character02()` / RAW recipe
`kodachrome64-character02` uses the existing `body-mild.v1` tone as its working
control. This tone is not newly accepted as final. The comparator is the **old
palette on that same body/mild tone**, not the original full v1 tonal recipe.
Existing recipes and shipping profiles are unchanged.

- Moderate colors gain body; weak warm colors remain restrained without an
  object/skin mask. Strong colors grow continuously but with reduced growth.
- Smooth hue movement, chroma and selective depth are coordinated across three
  exposure groups. Added neutral cast is zero; global gain is one.
- Twelve broad periodic hue nodes remain. There is still one shared radial
  chroma curve per exposure group, not independent measured family surfaces.
- Grain, bloom, halation and acutance remain separate; no texture was added to
  conceal local tone/color failures.

Native `dfee_kodachrome64_tone_reference --palette2-samples` accepts
`dfee.k64-palette2-samples.v1` and returns
`dfee.k64-palette2-controls.v1`. Four same-tone controls isolate changes:
`baseline`, `candidate`, `palette` (new palette, old depth), and `depth`
(old palette, new depth). Existing CLI modes remain available.

`tools/kodachrome64_palette_reference.py` validates the manifest, independently
replays native traces and writes `dfee.k64-palette-reference.v2`. It rejects
existing output paths and malformed controls. Optional photographic offsets
are checked, including the combined placement plus offset, before decoding.
No endpoint, shipping dependency or duplicate environment was added.

## Numerical Results

Retained evidence: `test-outputs/k64-palette2-20261129/report.json`.
8,241 primary swatches per control, 32,964 across the four controls, plus stress
samples. **505/505 checks passed**. Final-float independent replay is exact;
maximum intermediate normalized error is below 1.66e-14. Added neutral drift is
zero. Checks cover continuity, hue wrap, monotonic chroma, bounded extremes,
weak warm restraint, exposure trajectories and signed/HDR input handling.

Nominal input r=0.30, EV=0 diagnostic output/input C/L ratios:

| Family | C/L ratio | Hue movement |
| --- | ---: | ---: |
| Red | 1.3352 | -0.67 degrees |
| Orange | 1.3004 | -1.27 degrees |
| Yellow | 1.3120 | -2.51 degrees |
| Green | 1.3133 | -2.66 degrees |
| Cyan | 1.3769 | -1.73 degrees |
| Blue | 1.3844 | -2.00 degrees |
| Violet | 1.3047 | +0.49 degrees |
| Magenta | 1.3414 | +0.69 degrees |

These ratios are neither saturation percentages nor measured K64 responses.
Orange at r=0.03/0.08 instead gives 1.0065/1.0376. A 45-degree warm coordinate
at r=0.08 gives 1.0522: chroma-dependent restraint, not semantic immunity.

**Open result:** the sampled yellow's material chroma rises about 9.56% versus
the old palette, but its final displayed chroma is about 0.60% lower. Increased
material color does not establish increased visible yellow richness. Keep this
result explicit; do not compensate with indiscriminate saturation or silently
change the view. C, L and C/L are recorded separately for this reason.

## Photographic Review

Six RAWs use one frozen profile. Source identity, technical statistics and
geometry match their camera baselines. All six baseline overview scene hashes
also exactly match the previous `body-mild` results. Placement stays +2 EV for
flower, lighthouse, car and boat; +1 EV for portrait and night. Readout/view EV
is zero. Brackets change early creative film exposure, not display brightness.

Every overview/crop has baseline and candidate nominal on the top row, then
candidate -1 and +1 EV below. All six overviews and six native-proxy-scale crops,
plus the atlas, were inspected. Overviews have 384-pixel long edges; crops are
128 native proxy pixels. This is compact review, not full-resolution qualification.

| Case | Observed result and limit |
| --- | --- |
| Portrait | Richer lips, warmer skin/hair, stable gray background. Warmth needs broader skin/lighting review; one fair-skinned portrait is insufficient. +1 becomes paler. |
| Flower | Modestly richer water/blue and vegetation; pale petals remain pale. Underexposure gives deeper color, overexposure paler/yellow-green appearance. Final-view yellow remains open. |
| Reflective car | Clearer red body with chrome still distinct. +1 moves toward coral/salmon, -1 deepens/darkens red. Does not qualify every red material. |
| Lighthouse | Restrained cool-color/body change; white building stays stable. Landscape crop is not dedicated foliage qualification. |
| Night | Modestly richer signs/sky, neutral core retained. No new purple wash observed at review scale. +1 reveals more sky/noise; -1 loses dark detail. Existing source glow is not newly simulated halation. |
| Boat | Modest blue/cyan separation with stable neutrals. Crop covers water/sky horizon, not hull or cloth. +1 is paler, -1 deeper. |

The model is exposure-dependent, not exposure-invariant: equal apparent output
across brackets is not an acceptance goal. No obvious new rims were seen in the
reviewed lamp boundary, but this is not exhaustive spatial qualification.
All eleven [family coverage rows](kodachrome64-family-coverage-01.md) remain
partial. No claim of perfect historical K64 appearance follows from these tests.

## Regression And Retention

- 444 research tests passed, no failures, errors or skips; 77.11 seconds.
- 14/14 native suites passed; 35.49 seconds.
- An initial regression run was stopped by a storage-scan race, **not a pass**.
  A queued temporary directory disappeared before enumeration. The scanner now
  handles only `FileNotFoundError` for disappearing entries/directories and
  rechecks queued links; permission and other errors still fail closed.
  Three tests cover disappearing directories, permission errors and link rechecks.
  [Python's scandir contract](https://docs.python.org/3.13/library/os.html#os.scandir)
  permits concurrent directory changes; this is not a claim of atomic protection
  from all adversarial filesystem races.
- Photo session complete, exit zero: 11 MiB budget, 10,315,910-byte peak;
  4,946,298 bytes / 27 files retained. All 60 regenerable PFMs were hash-recorded
  then pruned. Native JSON reports are retained losslessly compressed.
- Final regressions: `test-outputs/k64-palette2-regressions-final-20261129`.
  The earlier `k64-palette2-regressions-20261129` is the interrupted attempt.
- Final aggregate: 1017.30 MiB / 1024 MiB, D: free 18.36 GiB. No source photos,
  references or active builds were deleted. Another 11 MiB reservation does
  **not** currently fit: review owned artifact compaction before another batch.

## Reproduce

From the repository root, with the existing shared research environment:

```powershell
python tools/research_storage.py status
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_float_raw_reference dfee_kodachrome64_tone_reference --parallel 2 -- /v:q
# Full photo batch: reclaim reviewed headroom first; output must be new.
python tools/research_storage.py run --output test-outputs/k64-palette2-next --limit-mib 11 -- $py tools/kodachrome64_palette_reference.py --output test-outputs/k64-palette2-next
# Empty --cases runs metrology only.
python tools/research_storage.py run --output test-outputs/k64-palette2-metrics-next --limit-mib 1 -- $py tools/kodachrome64_palette_reference.py --output test-outputs/k64-palette2-metrics-next --cases
python tools/research_storage.py run --output test-outputs/k64-palette2-tests-next --limit-mib 1 -- $py tools/run_engine_regressions.py --output test-outputs/k64-palette2-tests-next --group research
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py status
```

## Next Gate

Review this coordinated candidate rather than add per-photo grades. Prioritize
warm-skin strength and displayed yellow/gold/highlight richness; use the retained
ablations to distinguish palette, depth and view effects. Expand missing valid
purple/pink, wood/earth and diverse-skin evidence before claiming complete family
coverage. Separate acutance and eventual app integration remain unfinished.
Do not reopen transport, camera characterization or a custom solver without a
demonstrated gap and review. Tone target misses from [28](implementation-28.md)
remain recorded, not silently accepted by this palette experiment.
