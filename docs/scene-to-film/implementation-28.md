# Implementation 28: K64 Whole-Response Contrast And Tonal Body

Date: 2026-11-28. Branch: `scene-analysis-v2`.
Scope: approved [tone/palette roadmap](kodachrome64-tone-palette-review-02.md),
whole-response metrology and four-arm tonal-body experiment. No app migration.

## What Changed And Why

The previous shoulder pass did not qualify K64's overall contrast. This batch
measures the complete displayed neutral response and deliberately strengthens
central tonal separation while retaining the original palette, gray placement
and deep-shadow knots. It is an authored photographic approximation, not a
measurement of historical K64 gamma or a reconstruction of K-14 processing.

Reuse the existing native scene-EV PCHIP response, feature binding and independent
SciPy replay. The [official PCHIP reference](https://docs.scipy.org/doc/scipy/reference/generated/scipy.interpolate.PchipInterpolator.html)
supports that reuse; no custom solver, new curve representation or dependency.
Pinned ACES remains the sole viewing transform. Camera color, highlight policy,
white balance, explicit placement, readout EV and palette are unchanged.

## Native And Runner Contracts

`authored_kodachrome64_body(name)` supplies four controls, arranged in each
comparison as:

```text
original       mild
body           body-mild
```

Original and mild reproduce their previous native profiles and sample traces
exactly. Body adjusts the original scene-EV curve by -0.05 EV at input -2 EV,
-0.20 EV at -1 EV, and +0.10 EV at +1 EV. Body-mild adds the same body changes
to the previous mild shoulder. Every other knot and every palette field is held
fixed. All zero-EV knots remain +0.5 scene EV; this is the existing declared
placement, not a camera exposure calibration. PCHIP neighbor derivatives can
change interpolation beyond edited knot intervals, despite fixed endpoints.

New offline recipes: `kodachrome64-body01`, `kodachrome64-body-mild01`.
No existing recipe, saved-edit identity or default is replaced.

The native sample executable adds `--body-samples`:

- Request `dfee.k64-body-samples.v1`, `samples`: 1-20,000 finite RGB triples.
- Response `dfee.k64-body-controls.v1`, with four `profiles` and matching traced
  `rows`; existing color/shoulder/no-argument modes remain available.
- Traces preserve input, exposure, tone, chroma, depth, output and bound features.

`tools/kodachrome64_body_reference.py --output NEW [--cases CASE ...]` adds
report schema `dfee.k64-body-reference.v1`. Default is all six supported K64
cases; an empty `--cases` list runs metrology only. Reject existing outputs,
unknown/duplicate cases, malformed controls and invalid image geometry. Case
progress and failures are logged. Producer hashes, independent replay, actual
trace/pixel equality and immutable viewing are checked. No endpoint is added.

The existing shoulder photo helper now accepts explicit controls/grid/crop
options, with backward-compatible defaults. New comparisons use 384-pixel
overview long edge, native 128-pixel crops and short, unclipped panel headings.
No new rendering behavior is introduced by the plotting layout.

## Whole-Response Measurement

For fixed input EV e, measure `F(e) = log2(display-linear Y)` through the actual
native full-profile neutral samples and pinned view. Do not differentiate encoded
PNG values. The 129-point [-8,+8] grid has 0.125 EV spacing. Report central
finite-difference slopes, seven regional interval slopes and quarter-/one-stop
separation. Black is tested separately, not passed through a logarithm.

8,241 authored color/neutral coordinates per variant, 32,964 primary native
traces total, plus 129 native neutrals per variant and signed/HDR controls.
Independent replay matches final float output exactly; maximum normalized
intermediate error is below 1.72e-14. Actual native neutral output also agrees
with the independent curve implementation. Exact black/negative-Y bypass and
finite signed/HDR handling pass. Displayed neutral ramps remain increasing.

| Control | Gray display-linear Y | Gray-region log-Y slope | Original neutral-window misses |
| --- | --- | --- | --- |
| original | 0.147707 | 1.34320 | None |
| mild | 0.147707 | 1.35151 | +2, +3 EV |
| body | 0.147707 | 1.52670 | -1 EV |
| body-mild | 0.147707 | 1.53618 | -1, +2, +3 EV |

The authored experimental body-slope window is 1.40-1.65, explicitly not measured
Kodak data. Both body controls meet it. The original target sheet remains intact:
at -1 EV, display Y changes from 0.056434 to 0.046606, below its old 0.05 minimum.
This is an intentional design tradeoff to review, not a hidden passing result.

Regional interval log-Y slopes:

| Input EV interval | original | mild | body | body-mild |
| --- | --- | --- | --- | --- |
| -8..-5 | 2.42556 | 2.42556 | 2.42556 | 2.42556 |
| -5..-3 | 2.34832 | 2.34832 | 2.34832 | 2.34832 |
| -3..-1 | 2.15149 | 2.15149 | 2.01346 | 2.01346 |
| -1..+1 | 1.32056 | 1.32056 | 1.49433 | 1.49433 |
| +1..+3 | 0.55988 | 0.51941 | 0.52414 | 0.48367 |
| +3..+5 | 0.13747 | 0.16670 | 0.13747 | 0.16670 |
| +5..+8 | 0.03138 | 0.03887 | 0.03138 | 0.03887 |

These show contrast redistribution, not a uniform contrast increase. Central
planes separate more; lower-middle and bright intervals do not all become
steeper. Unchanged interval endpoints do not prove every interior sample or
slope is identical. Full slope grids/minima/maxima are retained for inspection.
At +1 EV, body display Y is 0.369928 versus original 0.352048: body is not simply
a global darkening. Regional acceptance bands beyond the original anchors and
experimental body window are not newly claimed as historically calibrated.

## Family Diagnostics, Not Palette Completion

Every [family-ledger](kodachrome64-family-coverage-01.md) row now has explicitly
named coordinate diagnostics under each tone control: red, orange, yellow,
green, cyan, blue, violet, magenta, low-lightness warm/brown control, low-chroma
warm/skin-coordinate control and neutral. Names are review pointers, not an
object detector or guarantees of material identity.

For each control/family, retain scene and display Y, L, C and C/L at five
exposures, plus 32 quarter-stop colored exposure pairs and neighboring-hue
distances for non-neutral samples. Scene/display measurements are separate;
no increased C/L is silently counted as increased absolute chroma. There are
44 family/control trajectories, with 1,408 quarter-stop pairs.

These probes expose exposure/contrast behavior. They are not a complete
per-family compression fit or proof of stock fidelity. All family rows remain
`appearance_qualified: false`. The palette coefficients have not been tuned in
this batch. Actual per-family hue/chroma/depth/compression refinement is next;
microcontrast/acutance, lighting response and app parity remain separate gaps.

## Photographic Review

All twelve six-case overview/crop comparisons were opened. Input placement stays
daylight/reflective/flower/boat +2 EV and portrait/night +1 EV, with creative film
EV/readout/view EV zero. This batch compares tone controls at nominal exposure;
it does not claim finalist -1/0/+1 bracket qualification. Grain/bloom/halation
are off; captured noise and pre-existing lens/source glow remain source content.

- Lighthouse: body gives foreground/structure a firmer tonal division; mild's
  upper changes remain restrained. No global color-cast change is apparent at
  overview scale. Initial crop landed on pale paving, not vegetation evidence.
- Portrait: stronger central body is visible in face/neck/hair separation.
  Skin crop includes hair and diffuse/specular variation; it does not qualify
  diverse skin or prove there is no excessive contrast under other lighting.
- Red car: body retains stronger material planes while chrome stays distinct.
  This is not a neighboring-red or emitter palette qualification.
- Flower: blues/foliage gain some tonal definition; mild gives small bright-petal
  changes. Near-white petal areas still approach white. Do not invent yellow
  there or claim curve changes finish the yellow family.
- Night: large lamp stays neutral in the inspected comparison. A new native
  boundary crop includes the core-to-surrounding-light transition, unlike the
  earlier nearly uniform core. No new spatial stage or glow was added.
- Boat: body reinforces blue/neutral tonal structure at overview scale. Initial
  native crop was largely uniform and is not counted as useful material evidence.

Additional ROI attempts in `k64-body-material-crops-20261128` retain rough
landscape texture and a blue-water/sky horizon boundary, respectively. The latter
is useful cool-boundary evidence, not a boat-hull or blue-cloth sample. Do not
claim the landscape patch establishes a specific foliage species/material or
that either attempt closes missing material coverage. Initial misses are
explicitly preserved rather than silently relabeled as successful crops.

Technical source identity, full-resolution statistics and geometry match prior
camera baselines in all runs. Every emitted trace was checked against actual
float pixels before archival. Passing continuity/replay does not prove a
historically accurate K64 look or full-frame absence of photographic artifacts.

## Decision And Next Gate

**Retain body and body-mild as explicit next-pass contrast candidates; no default
replacement or final stock acceptance.** The strengthened central response is
useful and measurable at stable gray placement. Mild's brightness/color tradeoff
remains separate. Keep original/mild as attribution controls rather than
silently rebaseline the original target windows.

Next implementation: tune the actual family palette against the detailed guide,
with particular attention to meaningful moderate-color richness versus extreme
compression, dark warm materials/skin overlap and blue/cyan/violet separation.
Carry both body controls until the upper brightness tradeoff is reviewed.
Then test finalist creative-exposure brackets. Do not substitute another global
gamma/saturation increase or texture pass for those tasks. If the existing broad
hue/shared-chroma controls fail a specific target, document that concrete gap and
research/review an engine extension before implementing one.

## Storage Safety And Reproduction

Final aggregate storage is 1012.58 MiB / 1024 MiB, with 18.38 GiB free on D:.
The additional two-case crop run retains 1,919,650 bytes, peaked at 6,884,754
bytes under its 10 MiB limit, and pruned all twenty float proxies. All four
overview scene hashes per case exactly match the main run: changing the selected
ROI did not alter full-frame rendering. A new 16 MiB reservation currently needs
further reviewed compaction even though the completed batches fit their budgets.

The broad cleanup dry-run proposed 606 deletions; it was not applied. Instead,
three completed, guard-owned historical `controls/report.json` files were
losslessly archived with the existing verified helper. Original bytes are
recoverable with `gzip.open`, and both file hashes/sizes are recorded under
`k64-body-retention-verified-20261128/report.json`:

- `curve01-five-raw-20261127-r2/controls/report.json.gz`
- `curve01-shadow-v2-20261127/controls/report.json.gz`
- `portra-native-night-20261127/controls/report.json.gz`

Net reclamation: 17,765,456 bytes (about 16.94 MiB). The proposed fourth run,
`portra-native-camera-20261127`, had an incomplete guard record and was left
untouched. Initial failed retention attempts changed no source report. No
retained image, user photo, source RAW, active build or reference was deleted.

The cleanup script now preserves `*.json.gz` evidence, not arbitrary gzip files;
its ownership allowlist is unchanged. A real PowerShell cleanup regression
checks that JSON archives survive while unrelated generated gzip files are
removed. This prevents future cleanup from discarding the archived measurements.

Main photo/metrology run: 5,210,411 retained bytes, observed peak 10,609,885 bytes,
within its 16 MiB budget. All 60 generated float proxies were hashed/pruned after
validation. Native per-case reports remain lossless gzip archives. Initial
`k64-body-photos-20261128` failed at report serialization before RAW rendering;
NumPy booleans were made JSON-native and a strict full-report test was added.
Only `k64-body-photos-final-20261128` is the completed six-case result.

Final verification includes nine focused body tests, **433 research tests with
zero failures/errors/skips**, and **all fourteen native CTest suites passing**.
The final release regression report is `k64-body-regressions-release-20261128`;
its 58.38-second run includes the crop-coordinate constants and cleanup safety
rule. Native CTest took 38.36 seconds. Nested zero-budget rejections are deliberate
guard tests, not failed research producers. No plotting test was skipped because
of the optional Colour/Matplotlib warning. Legacy desktop/export is not newly
qualified by this offline work.

From `D:\Codebases\DFEE`, PowerShell:

```powershell
python tools/research_storage.py status
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_float_raw_reference dfee_kodachrome64_tone_reference --parallel 2 -- /v:q
python tools/research_storage.py run --output test-outputs/k64-body-next --limit-mib 16 -- $py tools/kodachrome64_body_reference.py --output test-outputs/k64-body-next
python tools/research_storage.py run --output test-outputs/k64-body-metrics-next --limit-mib 2 -- $py tools/kodachrome64_body_reference.py --output test-outputs/k64-body-metrics-next --cases
python tools/research_storage.py run --output test-outputs/k64-body-tests-next --limit-mib 1 -- $py tools/run_engine_regressions.py --output test-outputs/k64-body-tests-next --group research
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py status
```

Use new output directories. Check current aggregate headroom before reserving
another batch; lossless compaction did not remove the 1 GiB aggregate/5 GiB
free-space requirements. No duplicate environment/build or C: spill. Startup
requires only the active native build and existing shared research environment.
