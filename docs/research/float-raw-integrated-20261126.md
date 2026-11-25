# Integrated Float RAW Reference

Date: 2026-11-26. Branch: `scene-analysis-v2`. Offline only.

## Decision

**Accept the restricted Bayer float transport for further offline work. Retain
inpaint-opposed as the selected repair method. REVISE/HOLD cross-sensor and app
acceptance.** Actual photographs now pass through the selected method; this is
not another synthetic-only screen. Fuji X-Trans is not implemented in the float
worker, Canon sRAW is not a CFA qualification case, and clipped source brightness
and color remain uncertain. No app/default/preset/reference-image changes.

The experiment deliberately retains scene EV 0 and identical pinned ACES viewing
at -2/0/+2 EV. It does not fit brightness, whiten cores, detect red objects, apply
film, or add halation/grain/bloom. Dark 0-EV results remain visible, not concealed.

## Implemented Contract

`FloatMosaicReference` and `decode_raw_float_reference` extend the shared technical
decoder additively. The existing decoder performs unpacking, its established crop,
black correction and green merge. At PRE_INTERPOLATE iteration 1, it supplies
unbalanced camera CFA / nominal corrected white, factual levels, exact current
CFA tile, dimensions, margins, cropbox, flip, camera identity and WB multipliers.
Original observations are checked bitwise after the callback. The callback returns
separate finite, nonnegative float camera RGB with the same pre-orientation extent.

The decoder then intentionally cancels LibRaw: integer demosaic, output LUT and
integer RGB conversion do not run. LibRaw 0.22.1 recycles metadata on cancellation;
the adapter snapshots value fields beforehand and never dereferences copied image
pointers. Only successful, validated callback completion plus the expected cancel
code is accepted. Shared metadata/profile extraction and scene characterization
remain in use. Flip bits are applied in original-image vertical/horizontal order,
then transpose, matching LibRaw's source-index convention. Signed scene output is
preserved after technical characterization.

The native research adapter selects the installed technical DCP through existing
helpers. A black single-pixel sample obtains the same technical characterization
context used later for the photo. Its `camera_white_applied` supplies normalized
WB gains before opposed/RCD. Gains are undone once before the existing developer
applies its own technical camera transform. The final matrix must match the
capture-time matrix exactly. Adobe tone/look/baseline exposure are not applied.

The GPL workers remain separate EXEs, not linked into `dfee_core` or the app.
Pinned kernel arithmetic/extractions remain unchanged. Full-frame RCD is explicit:
append `full-frame-v1` to its existing protocol; legacy dimensions remain capped
at 2048. Full-frame dimensions cap at 16384 per axis / 64 million sites. RGB is
written rowwise to avoid a redundant full-frame packed RGB allocation.

Opposed's additional CLI is `WIDTH HEIGHT THRESHOLD GAIN_R GAIN_G GAIN_B
full-frame-v1 PHASE`. Four Bayer phases are supported. Threshold is 1.0 against
the declared processing ceiling, **not calibrated sensor saturation**. Every
below-ceiling balanced CFA site must remain bitwise unchanged by repair. This
does not require interpolated RGB neighbors to stay unchanged.

### Geometry Gate

The pinned opposed mask has floor(width/3) stride, while lookup uses col/3.
Remainder columns alias the following coarse row. Height remainders can cross a
mask plane if rounded allocation has no spare capacity. We reject either case;
no crop, padding, CFA-origin adjustment or source-math patch was made.

The five completed Bayer inputs have divisible-by-three widths and safe plane
capacity. Their incomplete bottom bins, if any, address zero-initialized padding
and do not contribute to chroma estimation. Upstream also excludes its last full
coarse row/column from mask construction. These are retained border limitations,
not claims of complete partial-bin coverage or sanitizer qualification.

## Actual Photo Review

Evidence: `test-outputs/float-raw-integrated-20261126/`.
All 15 retained sheets were inspected: overview plus two native 384-pixel crops
per completed photo; each sheet compares OFF/ON at the three fixed view exposures.
The first crop is centered on the OFF frame's brightest minimum-RGB sample; the
second is at frame center. Both use identical coordinates for ON. They are review
samples, not exhaustive segmentation or skin/valid-color acceptance tests.

| Case | CFA dimensions | Changed CFA sites | Observed result |
| --- | --- | --- | --- |
| Sony mountain/sky | 6000 x 4000 | 2,457,397 | Broad clipped pink sky becomes a plausible gray/blue cloud field. Foreground center crop is exactly unchanged. Fine colored traces near the mountain/sky boundary are not a claim of perfect reconstruction. |
| Nikon sun/trees | 8256 x 5504 | 61,597 | Pink sun core becomes neutral-looking; rays and silhouettes remain. Center crop exactly unchanged. Fully clipped core detail/true light color remain unknown. |
| Panasonic lanterns | 6000 x 4000 | 136,994 | Small violet practical moves toward white/cyan; lantern colors and structure remain visually stable. Patchy clipped lamp-through-paper detail persists; not recovered detail. Center crop includes a bright lantern and is not an untouched control. |
| Reflective red car | 6048 x 4032 | 3,221 | Overall body paint, surroundings and chrome remain visually stable. Small highlight/fringe differences occur. Thin pink traces on bright reflective edges remain visible; not a complete fringe cure. |
| Lighthouse/daylight | 8256 x 5504 | 7 | Effectively unchanged overview; mean absolute linear-scene difference about 9.55e-9. Sky/wall center crop exactly unchanged. |

All five repair runs changed **zero below-ceiling CFA observations**. OFF/ON source
CFA hashes and complete capture/technical contexts match exactly. Source RAW
SHA-256 is verified before/after each case. No inferred highlight estimate is
labeled a measured exposure. The full-size Sony output is oriented 4000 x 6000;
its CFA remains 6000 x 4000 in capture coordinates.

**Explicit gaps:** night Fuji reports unsupported X-Trans demosaicing, with no
Bayer substitution. Its width 4894 also fails the independent opposed-mask gate.
Its previously audited 4094 RAW plateau is below nominal 4095: a universal 1.0
policy cannot be claimed to repair it. Canon portrait sRAW reports unsupported CFA
capture. The existing technical sRAW route remains untouched, but this batch does
not qualify integrated portrait/skin rendering or provide a new sRAW bypass render.

No broad red wash, new sign-wide glow or new dark rims were apparent in the five
completed comparisons. This is not a night-lamp verdict, not proof of valid-color
safety for every light, and not a replacement for the known global-chroma coupling
and hard-colored-edge risks recorded in prior tests.

## Primary Sources And Reuse Decision

- [Pinned opposed implementation](https://github.com/darktable-org/darktable/blob/3c17b2976793303c186a5f64e8c9635ecf8b15d3/src/iop/hlreconstruct/opposed.c): reuse unchanged in an isolated worker; declare its geometry limits.
- [Pinned Markesteijn implementation](https://github.com/darktable-org/darktable/blob/3c17b2976793303c186a5f64e8c9635ecf8b15d3/src/iop/demosaicing/xtrans.c): selected X-Trans direction, not implemented in this batch. It needs its upstream border interpolation and framework helpers, not a Bayer fallback.
- [LibRaw processing order](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/postprocessing/dcraw_process.cpp) and [exception handling](https://github.com/LibRaw/LibRaw/blob/0.22.1/internal/libraw_cxx_defs.h): shared capture hook plus explicit metadata retention on cancellation.
- [Later upstream opposed correction, 8dc85d3](https://github.com/darktable-org/darktable/commit/8dc85d38b1fc0597aa76af3328bd44b4fadae978): upstream already added bounded row/column mask lookup and changed allocation/accumulation. **Not adopted silently.** Prefer a separately pinned, reviewed upstream update/backport for the Fuji geometry gap over inventing a custom solver. This update changes more than bounds; its photographic behavior must be compared deliberately.

## Startup And IPC Specification

Prepare existing pinned sources/dependencies as documented in
[the float worker contract](float-demosaic-worker-20261126.md) and the BASE-01
viewing reference. Reuse the active build; do not create another environment.

```powershell
& 'C:/Program Files/CMake/bin/cmake.exe' --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_float_raw_reference dfee_float_demosaic_reference dfee_opposed_reference -j 2
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/float-raw-NEW --limit-mib 64 -- python tools/float_raw_reference.py --output test-outputs/float-raw-NEW
python tools/research_storage.py status
```

Optional `--cases sony nikon panasonic` selects a named subset. Existing output
paths fail. All cases run sequentially against read-only `E:/new_raws`; no RAW or
full-resolution RGB is written to disk. Partial/unsupported cases are recorded;
unexpected failures produce nonzero exit status. Unsupported cases do not imply
full-corpus acceptance even when the command exits zero.

Native adapter: `dfee_float_raw_reference RAW NEW_OUTPUT`.
Binary little-endian float32 protocol `dfee.float-raw-ipc.v1`:

1. stdout: one bounded JSON header line, then exactly width*height CFA floats.
2. stdin: one JSON line with matching protocol and 1..4 bounded display-coordinate
   `[x,y,width,height]` review regions; then exactly width*height*3 unbalanced camera
   RGB floats at the original CFA origin, followed by EOF.
3. Native output: compact scene-linear overview/crop PFMs and factual JSON report;
   diagnostics on stderr. The Python runner verifies/encodes comparisons and
   prunes only its verified direct-child regenerable PFMs.

Report schemas: `dfee.raw-float-cfa.v1`, `dfee.float-raw-case.v1`,
`dfee.float-raw-batch.v1`; technical scene/view schemas stay unchanged. No endpoint
or shipping API change. Generated review status is pending at generation time;
this document records the subsequent actual visual review and supersedes that
pending label, without rewriting measurement evidence.

## Verification And Retention

- 136 relevant Python tests passed, including seven integrated contract/worker
  checks; nine native CTests passed (36.14 seconds on the occupied laptop).
- Exposure-audit and highlight-selection native self-tests passed; guarded
  headroom and integer-bridge regression self-tests passed.
- Native float adapter self-test covers headroom without integer round-trip,
  metadata retention, exact CFA phase, exact corrected black and invalid/mutating/
  throwing callback rejection. Additional nonfinite/geometry guards are exercised
  after the photo session; they do not change accepted photo arithmetic.
- 31.76 MiB retained; peak session 53.90 MiB within 64 MiB. Thirty regenerable
  linear proxy files totaling 113.79 MiB were pruned with hashes. Full mosaics and
  RGB traveled only through IPC. Aggregate after the session: 325.86 MiB; D: free
  20.31 GiB. No dependency/build copies or source-photo edits.
- Executable hashes in the generated batch identify the evaluated binaries.
  Final source adds fail-fast pattern/size/nonsquare-pixel guards, a nonfinite
  self-test, import cleanup, stricter failure classification and future-run source
  hashes; no kernel math, tested exposure, WB, matrix or view changed afterward.

## Next Gate

Do not restart the method search or tune this around one lamp. Complete the bounded
X-Trans/updated-upstream-mask integration separately, plus a genuine CFA skin
control (the sRAW portrait cannot serve that role). Keep Fuji's plateau/reliability
policy explicit and validate legitimate colored lights.

The supported Bayer scene baseline can now feed the next **camera-to-film effective
exposure record** contract while those limitations remain visible. Carry source
clipping and estimated-vs-observed provenance into that interface. Reuse the
existing scene analysis/density work for separate negative/reversal development;
do not treat ACES as film chemistry or reopen the parked spectral solver.
