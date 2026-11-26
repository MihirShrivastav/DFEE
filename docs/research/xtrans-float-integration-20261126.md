# Float X-Trans Integration And Ceiling Review

2026-11-26, `scene-analysis-v2`. Implementation: `c19b468`. Offline only.

## Decision

**Accept the restricted float X-Trans transport and explicit bounds backport for
offline work. HOLD automatic plateau classification and application promotion.**
The Fuji frame now renders through Markesteijn, not a Bayer substitution or an
integer round-trip. An explicit observed-ceiling experiment removes the lamp's
purple cast. That is a useful photographic result, not proof of its true color,
missing brightness or recoverable core detail. No film, halation, grain, bloom,
stock/default/saved-edit/installer or shipping dependency changed.

## Reused Implementations

- [Pinned darktable Markesteijn](https://github.com/darktable-org/darktable/blob/3c17b2976793303c186a5f64e8c9635ecf8b15d3/src/iop/demosaicing/xtrans.c), three passes, tile size 122, with its actual [VNG border interpolation](https://github.com/darktable-org/darktable/blob/3c17b2976793303c186a5f64e8c9635ecf8b15d3/src/iop/demosaicing/vng.c). Arithmetic is unchanged. Only allocation, single-thread framework, copy and exact CFA lookup services are adapted.
- [Upstream opposed bounds correction, 8dc85d3](https://github.com/darktable-org/darktable/commit/8dc85d38b1fc0597aa76af3328bd44b4fadae978): backport ONLY its bounded `_raw_to_cmap` function and caller argument. Do not silently adopt its other accumulation/allocation/algorithm changes. Reversing these two replacements reproduces the original pinned include exactly; a test enforces this.

The new `dfee_float_xtrans_reference` and `dfee_opposed_bounds_reference` targets
are GPL research EXEs, `EXCLUDE_FROM_ALL`, without a `dfee_core` link. The legacy
workers remain available. No custom demosaicer or reconstruction solver was added.
Shared source addition is 205,511 bytes; hashes are pinned in
`tools/xtrans_reference.py`. Reuse the active build/cache, not another environment.

The bounds correction clamps coarse row/column lookup to the actual floor-sized
mask grid, rather than letting remainder columns alias a following row or a
remainder row cross planes. It does not pad/crop the photograph. The pinned mask
builder still excludes its last complete coarse row/column; that border limitation
is retained, not silently repaired. The new worker fails on mask allocation failure
instead of quietly dropping quality. Existing successful-allocation math is unchanged.

## Contracts And Tests

X-Trans accepts the exact 36 origin phases of the qualified 6x6 pattern, not any
arbitrary array with plausible channel counts. Negative neighborhood coordinates
use a phase-preserving modulo lookup. The shared RAW capture's actual tile is
passed unchanged to both reconstruction and demosaicing.

Protocol `dfee.float-xtrans.v1` reuses the existing binary float CFA/RGB framing:
`WIDTH HEIGHT XT<36 channel digits> 1 POISON FAIL_ALLOCATION [full-frame-v1]`.
The scale is fixed at one; dimensions are at least 36, at most 16384 per axis and
64 million sites. The process checks input immutability, output finiteness,
allocation guards and scratch ownership. It is single-threaded, not a sanitizer.
Full-frame RGB is streamed rowwise rather than retained as an extra packed copy.

145 relevant Python tests pass, including nine new tests with all 36 phases,
uniform headroom through 16, exact black, partial/multiple tiles, smooth ramps,
exposure doubling, poisoned-vs-unpoisoned determinism, both scratch allocation
failures, bad tile rejection, legacy/bounded parity, partial-bin edge clipping,
valid CFA preservation and the plateau counterexample below. All nine native
CTests pass (39.25 seconds on the occupied laptop); 35 focused worker/adapter tests
were rerun after the worker builds. No golden images or tolerances were rebaselined.

**Known upstream corner failure:** with an authored constant [2,4,16] field, a few
extreme corner channels can instead become the observed channel, e.g. [4,4,4],
when VNG has no neighbor of the required color. Non-corner uniform comparisons
pass; the tests explicitly expose/bound corner substitutions. This is not accepted
as physically correct corner color, and no hand-written compensation was added.

## Actual Photo Findings

Evidence is retained in two guarded sessions:

| Session | Scope | Result |
| --- | --- | --- |
| `test-outputs/xtrans-integrated-nominal-20261126` | Fuji and Sony, nominal ceiling, bounds backport | Fuji OFF/ON comparisons exactly equal: zero CFA changes. Sony changes 2,457,397 ceiling sites and all three PNG hashes match the previous reviewed Bayer result exactly. |
| `test-outputs/xtrans-integrated-plateau-20261126` | Fuji, explicitly selected observed-common-ceiling experiment | 52,053 CFA sites change; zero sites below the declared experimental ceiling change. Lamp purple becomes a muted near-neutral core. No recovered texture is claimed. |

Both use the same source data, technical DCP/WB and ACES reference, scene EV zero,
view EV -2/0/+2. No brightness fitting or creative glow. The nominal Fuji overview
and core were opened; the plateau overview plus all four native 384px crops were
opened: lamp, sign, red signal and sky. The nominal center crop is also numerically
identical OFF/ON. Sony's three sheets reuse the earlier actual review by exact PNG
hash equality rather than pretending new visual evidence is different.

The plateau run's sky crop is exactly unchanged. The sign and signal are NOT
claimed bitwise unchanged: their maximum scene-channel differences are about 1.10
and 1.12, but mean absolute changes are .000622 and .003118. These localized
clipped-site/interpolation changes did not produce an apparent broad wash in the
inspected controls. Existing thin colored edge traces and the featureless lamp
plateau remain. Dark zero-EV viewing is deliberately retained, not hidden by gain.

Current capture is 4894x3264, margins/crop origin (30,12), with the exact 6x6 phase
matching the earlier exhaustive [RAW registration audit](clipped-highlight-diagnosis-v1-findings.md).
That audit checked 15,974,016 sites, stride 5120, with zero code/phase mismatches.
Its existing evidence is reused, not described as a new exhaustive registration run.
Current source RAW hashes are verified before/after; OFF/ON CFA hashes and technical
contexts match. No source or reference photograph was edited.

## Why The Ceiling Policy Is Still Held

Fuji corrected nominal white is 3840, while all observed channel maxima are 3839.
There are [27,886, 56,076, 11,415] sites at that observed plateau. At nominal one,
none reach the selection threshold. The explicit experiment uses float32
3839/3840 = .9997395873; no threshold was fitted to the lamp's displayed hue.

The opt-in `observed-common-ceiling` policy requires matching near-nominal maxima
and repeated observations. The .98 proximity / 100-site checks are authored
experiment eligibility guards, **not a scientific saturation classifier**.
No automatic policy selection occurs; no sensor-saturation claim is made.

Crucially, an authored, genuinely valid equal-code exposure at 3839/3840 is also
possible below a known ceiling of one. Nominal repair leaves it exactly unchanged;
declaring the observed plateau clipped alters it by more than .1 in balanced CFA.
That regression test prevents accepting this heuristic merely because the lamp
looks better. Keep the experiment available, but do not ship it as universal RAW
clipping detection. The method is selected; trustworthy ceiling/reliability policy
is the remaining issue, not another reconstruction parameter sweep.

## Startup And Retention

```powershell
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/xtrans-prepare-NEW --limit-mib 1 -- python tools/xtrans_reference.py --prepare --output test-outputs/xtrans-prepare-NEW
& 'C:/Program Files/CMake/bin/cmake.exe' --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_float_xtrans_reference dfee_opposed_bounds_reference -j 2
python tools/research_storage.py run --output test-outputs/xtrans-nominal-NEW --limit-mib 64 -- python tools/float_raw_reference.py --output test-outputs/xtrans-nominal-NEW --bounds-backport --cases night sony
python tools/research_storage.py run --output test-outputs/xtrans-plateau-NEW --limit-mib 64 -- python tools/float_raw_reference.py --output test-outputs/xtrans-plateau-NEW --bounds-backport --clip-policy observed-common-ceiling --cases night
python tools/research_storage.py status
```

Prepare the existing Bayer/OCIO sources first if absent, following the earlier
float/baseline contracts. New output paths are mandatory. Default clipping remains
nominal; the new X-Trans experiment requires the explicit bounds-backport flag.
Without it, X-Trans fails visibly before creating full float evidence. Existing
Bayer-only runs do not require preparing the new X-Trans source cache.

Schemas remain additive: batch/case v1 now record explicit bounds version,
clipping policy, measured plateau evidence and worker hashes. The native transport
and technical/view transforms are unchanged. The completed reports identify the
evaluated binaries; final formatting, clearer policy metadata and an allocation
failure guard do not change successful-run arithmetic. The earlier experimental
`automatic_reconstruction_or_whitening:false` field meant no automatic policy
choice, not that ON reconstruction was disabled; it is now split into unambiguous
`policy_selected_automatically` and `whitening_applied` fields for future runs.

Retain 14.83 + 8.53 MiB; session peaks 35.97 and 37.18 MiB within their separate
64 MiB budgets. Twenty-two verified regenerable PFMs totaling 75.02 MiB were
pruned with hashes. Aggregate after review: 349.21 MiB, D: free 20.24 GiB. No full
CFA/RGB disk maps, copied build trees, new environment or global installation.

Next: [camera-to-film boundary review](camera-to-film-boundary-review-20261126.md).
Do not let another lamp-only tuning loop block the supported scene pipeline.
