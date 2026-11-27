# Implementation 26: Bright-Color Cause Audit

Date: 2026-11-28. Branch: `scene-analysis-v2`.
Scope: diagnose the pale high-exposure K64 results from [25](implementation-25.md).
**No film coefficients, viewing defaults or app behavior changed.**

## Cause Verdict

The authored K64 tone's upper region adds about 1.1-1.3 stops to the sampled
bright scene colors **before** the pinned ACES output transform. The tone operation
preserves scene chromaticity. Nevertheless, the additional brightness changes
the viewed lightness/color response: selected petals and skin become brighter
and less colorful. The local K64 color stage generally offsets some of this
effect rather than causing wholesale desaturation.

This is a **confirmed contributing mechanism in our composed pipeline**, not
proof that ACES is broken, every pale pixel needs repair, or our sensor data
contains recoverable highlight detail. Near white, brightness and chromatic
separation cannot be chosen independently within a bounded display gamut.
The desired amount of highlight color remains a photographic authoring decision.

The appropriate next experiment is a K64-specific **composite shoulder** review,
not a new camera matrix, a universal saturation increase or a custom solver.

## Evidence And Method

First remeasured 216 retained traces: six photos, four variants and nine overview
points. Exposure and authored tone were checked independently. All retained
stage values also replay exactly through the current native controls (maximum
normalized discrepancy zero), using the recorded exposed samples and unchanged
profile parameters. This checks historical evidence without repeating six decodes.

The overview grid did not sample bright petals precisely enough. Added opt-in
`trace_crop_samples` to the existing native research request; its default is
false, and existing `trace_samples`/CLI behavior remains unchanged. Every new
trace is checked against the actual rendered float pixel before serialization.
No new shipping/native dependency or service was introduced.

Two subject areas were then examined at native scale, with all other controls
fixed. Four diagnostic arms:

1. **direct +1:** same explicitly placed and +1 EV exposed input, no authored
   material tone/color, then the unchanged ACES view.
2. **tone +1:** same exposed input plus the frozen K64 tone, identity palette.
3. **full +1:** same exposed input plus frozen K64 tone/color/depth.
4. **nominal +0:** existing full K64 at nominal creative EV, for context only.

Only the first three arms establish the same-exposure counterfactual. Nominal
is not brightness-matched evidence, and direct is a diagnostic bypass, **not**
a proposed new rendering default or recovered film response.

The technical decode, source identity, full scene statistics and oriented geometry
match their retained baselines. Source pixels stay immutable during viewing.
Separate scene-stage and display-stage measurements use independent D65 Oklab
metrology. C/L is a diagnostic ratio, not a universal perceptual saturation scale;
the meaningful counterfactual below compares **display with display**.

## Actual Native Samples

For each example, coordinates identify the exact point in its 128-pixel crop.
Scene C/L is retained by the tone; the full material may then strengthen it.

| Actual sample | Exposed scene C/L | After tone C/L | Full scene C/L |
| --- | ---: | ---: | ---: |
| Petal (102,64) | .127254 | .127254 | .138220 |
| Forehead/skin (64,64) | .113332 | .113332 | .120843 |

Same-exposure display results:

| Sample / display arm | Linear display Y | Display C/L |
| --- | ---: | ---: |
| Petal direct | .655071 | .052486 |
| Petal tone | .830659 | .027487 |
| Petal full | .829885 | .033214 |
| Skin direct | .325042 | .078734 |
| Skin tone | .535547 | .050637 |
| Skin full | .530675 | .055951 |

For the selected bright-petal subset, median tone lift is 1.196 EV and full
material C/L gain is 1.089. For the corrected skin crop, lift is 1.150 EV and
material gain is 1.063. These are sparse diagnostic samples, not whole-image
statistics or measurements of historical K64.

An important limit: the brightest sampled petal center (64,64) is already almost
neutral in the direct view: display C/L .00319, versus .00177 after full K64.
Removing the authored tone does not magically make every white reflection colorful.
This argues against automatic highlight recoloring as a supposed repair.

Native crops and equally scaled overviews were actually opened. The direct arm
has more color/body than tone-only at several bright petal/skin points; full K64
partly restores color without returning to the direct arm's brightness. No late
color overlay, whitening, source-color detection or automatic exposure fit was used.

## Confirmed, Ruled Out And Unresolved

**Confirmed:** extra pre-view tone lift contributes to the pale display response;
the local color profile does not erase the measured scene chroma; viewing changes
the final response even when scene chromaticity is held constant. The +1 creative
exposure is an additional real early-exposure change, not output compensation.

**Ruled out as the main explanation for these probes:**

- Double white balance or a changed camera route: identical technical statistics.
- An added neutral cast: the color candidate's cast remains zero.
- A universal K64 highlight-desaturation switch: none was introduced.
- Grain, bloom, halation or sharpening: off in every arm.
- PNG clipping as the major color change: measured crop clamp deltas are at most
  6.676e-6 in encoded RGB; skin probes have none. Float-stage differences precede it.
- Double sRGB encoding: the unchanged view returns encoded RGB; the writer only
  quantizes/clamps for PNG, as in the prior qualified path.

**Unresolved:** the desired finished K64 highlight brightness/color balance,
broader skin/lighting coverage, and how best to allocate shoulder behavior between
authored material appearance and final viewing. This audit treats OCIO as one
controlled output-transform boundary; it does **not** individually isolate its
internal chroma compression, gamut mapping or white limiting. Captured clipping
may still matter for some pixels; no aligned sensor-reliability map or recovered
spectra/detail is invented here.

The official [ACES tone-mapping description](https://docs.acescentral.com/system-components/output-transforms/technical-details/tone-mapping/)
and [chroma-compression description](https://docs.acescentral.com/system-components/output-transforms/technical-details/chroma-compression/)
explain that the output transform combines lightness mapping and lightness-dependent
color rendering. They support the processing interpretation, not measured K64
targets or proof that one internal ACES component alone caused these photographs.
Sources rechecked online 2026-11-28. No algorithm was copied or solver proposed.

## Recommended Next Batch For Review

Keep the accepted K64 v1, its tone-only control, existing Portra, camera route,
palette and pinned viewing reference unchanged as comparison arms.

Use the existing PCHIP to try two bounded K64 upper-tone alternatives, authored
in the stock's own response space. Preserve knots through +1 EV and the middle
gray/slope goals; investigate reduced extra lift in approximately +2 to +5 EV,
with continuous monotonic tails. Evaluate colored exposure ramps and neutrals
together, then all six subjects, not a flower-specific correction.

Tentative experiment sizes, not implemented coefficients: a mild arm would
reduce the existing added lift by roughly .2-.3 EV in that upper band; a firmer
arm by roughly .4-.6 EV, tapering toward the defensive upper tail. Preserve exact
middle-gray value/slope and compare densely sampled lower/middle response too:
unchanged PCHIP knots alone do not guarantee unchanged values between them when
neighboring interval slopes change. Do not add another curve on top of v1.

**Tradeoff requiring review:** lower upper-tone lift makes bright subjects less
bright as well as potentially more colorful. It may deliberately miss the old
upper-neutral Y windows. Those windows are authored preferences, not immutable
Kodak measurements. Report misses honestly and review any revised goals; do not
quietly loosen the targets or claim the original eleven windows still pass.

Alternatives considered:

- Keep v1 if its pale +1 highlights are preferred. Not every exposure needs a fix.
- Use existing color-selective depth for an explicitly authored material option,
  but only after separating its hue/chroma side effects. Do not covertly cancel
  the output transform or add a skin/object exception.
- A different viewing treatment would be a separate pipeline/readout design,
  with larger validation scope. Do not swap the pinned reference just for K64.

Rejected shortcuts: global saturation, guessed highlight color, inverse-ACES
compensation, automatic brightness matching, camera retuning for a stock look,
or glow/sharpening to mask weak color. No coefficient proposal is promoted here.

## Retention, Tests And Startup

Local evidence, under the existing 1 GiB aggregate/5 GiB free-space policy:

- `k64-highlight-retained-20261128`: compact six-case trace measurements.
- `k64-highlight-replay-20261128`: guarded replay command; 216 traces, exact match.
- `k64-highlight-flower-20261128`: petal ROI [2588,1732,128,128].
- `k64-highlight-portrait-20261128`: initial ROI [1642,1371,128,128], near hairline;
  **not treated as the forehead result**. Retained as a labeled inspection miss.
- `k64-highlight-forehead-20261128`: corrected skin ROI [2035,1420,128,128], with
  some crossing hair. It is not a diverse-skin qualification.
- `k64-highlight-regressions-20261128`: research regression results.

All directories above are children of `test-outputs`. The new audit and native
crop-trace option have focused tests for finite data, exposure/tone consistency,
actual trace/pixel equality, immutable viewing, summaries, geometry and output
path rejection. The actual RAW runs independently check every emitted trace
against its float image; all generated PFMs were hashed/pruned before PNG retention.
No source photos, saved edits, legacy references or shipping profiles were changed.

All **416 research tests pass**, zero failures/errors/skips, 107.69 seconds.
All **14 native CTest suites pass**, 42.06 seconds. The nested zero-budget guard
rejection in the research suite is intentional storage-test coverage, not a failed
audit producer. The legacy app/export suite is not newly qualified by this work.
Retained audit evidence totals 2,144,780 bytes (about 2.05 MiB); largest observed
session peak is 2,650,184 bytes. Final aggregate is 1021.84 MiB / 1024 MiB,
18.37 GiB free on D:. No photo PFMs remain. Keep the explicitly labeled initial
hairline miss as historical evidence, not a claimed successful forehead sample.

From the repository in PowerShell, with the existing shared research environment:

```powershell
python tools/research_storage.py status
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_float_raw_reference --parallel 2 -- /v:q
python tools/research_storage.py run --output test-outputs/k64-audit-next --limit-mib 1 -- $py tools/kodachrome64_highlight_audit.py --output test-outputs/k64-audit-next
python tools/research_storage.py run --output test-outputs/k64-skin-next --limit-mib 2 -- $py tools/kodachrome64_highlight_audit.py --output test-outputs/k64-skin-next --case portrait
python tools/research_storage.py run --output test-outputs/k64-petal-next --limit-mib 3 -- $py tools/kodachrome64_highlight_audit.py --output test-outputs/k64-petal-next --case flower
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py status
```

Use a new output path and check aggregate headroom before every producer. Current
headroom is tight: the petal command may require reviewed retention cleanup first,
not a raised cap or a C: spill. These are storage budgets, not runtime limits.
The corrected portrait overview is deliberately smaller; its crop remains native
128 pixels. The direct bypass has diagnostic status only. No new service, shipping
dependency, environment or calibration solver was created.
