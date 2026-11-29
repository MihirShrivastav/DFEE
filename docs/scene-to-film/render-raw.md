# Render A RAW

From `D:\Codebases\DFEE` in PowerShell:

```powershell
.\render-raw.ps1 'E:\new_raws\9503186366.rw2' portra800 -Exposure 2
.\render-raw.ps1 'E:\new_raws\9503186366.rw2' k64 -Exposure 2
.\render-raw.ps1 'E:\new_raws\9503186366.rw2' gold200 -Exposure 2
```

You can also supply just the filename if the file is in `E:\new_raws`:

```powershell
.\render-raw.ps1 '9503186366.rw2' k64 -Exposure 2 -Size 640
```

Each command prints the path to a clean `render.png`. Results are saved in a
uniquely named folder under `user-exports`, alongside a settings/provenance
`settings.json`. Compact technical evidence stays in `test-outputs`; it is not
mixed into your export folder. Original RAWs are read-only.
There are no labels or side-by-side panels in the rendered photo.

## Options

| Argument | Meaning |
| --- | --- |
| First argument | RAW path, or a filename in `E:\new_raws`. Quote paths containing spaces. |
| Second argument | `portra800`, `k64` or `gold200`. |
| `-Exposure` | Early input exposure, -12 to +12 EV. Default **0**, with no automatic brightness matching. Positive values brighten the input before stock tone/color processing. |
| `-FilmExposure` | Creative film EV, default **0**. Added to input placement before optics/analysis/stock response; combined early EV must be within -16..+16. |
| `-ReadoutExposure` | Compensation after stock tone/color but before ACES, default **0**. This changes output brightness without changing the exposure that selected the material response. |
| `-Size` | Output long edge, 128 to 1024 pixels; default **1024**. The current offline native adapter does not support full-resolution exports. |
| `-Finish` | `stock` (default): reviewed Gold/K64 grain, bloom and weak halation. `off`: tone/color only. Portra remains tone/color-only. |
| `-Output` | Optional new directory under `user-exports`, for example `-Output user-exports/my-k64-photo`. Existing directories are rejected, never overwritten. |

Exposure is not inferred from the filename or chosen by stock. The recent
comparisons used +1 EV for portrait/night and +2 EV for flower/daylight/car.
Those are explicit review choices, not automatically correct values for your
photos. Start at 0 and adjust to taste; a technically rendered RAW can be dark.

For an exposure-dependent Gold variant, keep placement fixed and vary film EV;
optionally compensate during readout. This does not simulate push development:

```powershell
.\render-raw.ps1 '9503186366.rw2' gold200 -Exposure 2 -FilmExposure 1 -ReadoutExposure -1
```

Input and film EV are deliberately additive at this stage, not two repeated
exposure operations. Readout EV is separate. Inverse EV compensation does not
guarantee identical brightness through a nonlinear film curve; there is no hidden
histogram matching. Existing commands retain their zero-compensation behavior.

From **Command Prompt / CMD**, invoke PowerShell explicitly; typing a `.ps1`
filename alone may open its file association instead of running the script:

```bat
powershell -NoProfile -ExecutionPolicy Bypass -File .\render-raw.ps1 "E:\new_raws\9503186366.rw2" gold200 -Exposure 2
```

Direct Python command, with automatic use of the existing research interpreter
and storage guard:

```powershell
python tools/render_raw.py 'E:\new_raws\9503186366.rw2' --stock k64 --exposure 2 --size 1024
python tools/render_raw.py --help
```

The PowerShell launcher uses the shared research Python directly, so no venv
activation or global package installation is needed. If PowerShell blocks local
scripts, use the direct Python command rather than changing machine policy.

## Pipeline And Limits

This uses the **new offline scene-referred engine**, with the frozen profiles
from the reviewed stock contracts: Portra `finished-tone01` and the stronger
K64 `kodachrome64-punch-combined02` from the
[density/contrast reassessment](kodachrome64-punch-review.md). The technical decode, inverse-ColorMatrix
characterization, approved automatic clipped-highlight policy and pinned ACES
view are reused unchanged. Source values remain signed/HDR until viewing; the
final output is an **8-bit sRGB PNG**, not a linear master, TIFF or RAW file.

K64 now includes its reviewed fine-grain, minimal-bloom and very weak halation
finish by default. Use `-Finish off` to reproduce the tone/color-only comparison.
Portra is unchanged, and additional acutance/sharpening stays disabled.
These remain authored appearances, not measured film calibrations.

## Gold 200

The [complete implementation and review](gold200-implementation-02.md) records
Gold's independent curve and revised `gold200-combined07` hue/chroma/depth
treatment, visible exposure-dependent warmth and `authored:gold200-finish.v1`.
The v7 candidate follows independent photographic critique: warmer pale tones,
less orange/blue dominance, a gentler deep toe and more outdoor color density.
Final review: 8.2/10 overall, with portrait amber coupling still an optional
refinement. WB, exposure placement and finish are unchanged; earlier versions
remain frozen native research controls. This is an authored offline look, not
measured film calibration or a desktop promotion.
It is not a
Portra/K64 preset with a yellow overlay, and it does not use the old shipping
Gold YAML. Highlights roll off smoothly; reds/yellows are fuller, greens denser
and blues/cyans clearer. Color compression remains ordered at high chroma.

Grain is stronger/coarser than the reviewed K64 finish but still restrained;
bloom/halation are weak, not CineStill-style glow. These finish settings are
authored visual controls, not measured Kodak granularity or scattering constants.
Use `-Finish off` to isolate tone and color. No desktop/app behavior changes.

The guide includes six nominal RAWs, film-exposure/readout sweeps and native
finish crops. The export command pins the complete profile hash, fails on a stale
native build, records both exposure stages and prunes float intermediates. Mixed
lighting, diverse skin and exact scan matching are not universally qualified.

## Frozen K64 Finish

The texture/optical settings below remain frozen; the later density/contrast
reassessment changes K64 tone/color separately. Earlier finish comparisons used
the original v2 profile, which remains available as a native research control.
Finish ID:
`authored:k64-finish.v1`, stored in the existing stock contract.

| Component | Frozen setting / decision |
| --- | --- |
| Grain | Strength 0.16, size 0.23, roughness 0.35, chroma strength 0.06. Fine, restrained, mostly luminance texture with its peak in midtones. |
| Bloom | 0.008 redistribution fraction, 0.10 mm virtual-gate sigma. Minimal softening around bright transitions, not a broad glow overlay. |
| Halation | 0.0005 effective returned-Y gain, 0.035 mm sigma. Deliberately weak; not a CineStill-like red halo. |
| Acutance | Off. The extra-detail arm adds little at these settings and is not source-scale/preview qualified. Do not force it into the default merely to enable every available stage. |

[Kodak E-88](https://125px.com/docs/film/kodak/e88-2009_06.pdf) describes extremely
fine grain and high sharpness. That supports the direction, not these numerical
settings. In particular the internal `target_pgi: 20` is an authored generator
control, **not** Kodak's RMS granularity or a conversion of that measurement.
Bloom and return coefficients are authored, not measured K64 optical data.

Processing order: scene exposure once -> existing full-frame bloom/return ->
fresh bound analysis -> selected K64 tone/color -> unchanged ACES view ->
fine grain. No object-color detection, highlight whitening, new solver or late
screen blend. Geometry comes from the actual oriented native capture header,
not approximate EXIF dimensions or a second decoder. Source capture/highlight
evidence is retained; unrecoverable brightness remains unknown.

Reviewed comparisons: `test-outputs/k64-finish-review-20261129`, six PNGs covering
portrait, flower/daylight and night overview/native crops. Columns are base,
fine finish, finish plus detail. The accepted middle arm preserves the look and
adds fine native-scale texture without conspicuous broad halos, pore enhancement
or lamp-outline artifacts in these examples. The extra-detail arm is not enabled.
Native-crop encoded RMS changes are 0.00699 / 0.00471 / 0.00277. Grain is naturally
much quieter in reduced overviews; its variance is not boosted to make it visible.

512-to-256 grain-only sampling checks on a shared viewed baseline give linear
RMS delta disagreements 0.0000946 / 0.0000430 / 0.0000602. These quantify the
remaining order dependence; they do not prove full-resolution nonlinear parity.
The existing native grain tests separately check crop alignment, deterministic
identity, strength behavior and area projection. Noise/source focus is not
automatically reconstructed or classified.

Completed command-line exports were inspected at
`user-exports/k64-finished-flower/render.png` (1024 pixels) and
`user-exports/k64-finished-unseen/render.png` (your `001.ARW`, 640 pixels).
The latter adds a real portrait/foliage/bright-background holdout without retuning.

**Decision: freeze this authored K64 look for the offline renderer and move on
to the next stock.** Full-resolution export, desktop migration, stronger
illumination/spectral fidelity and universal zoom parity remain shared engine
work; they are not represented as completed or a reason for endless K64 tweaking.
No further K64 adjustment is planned unless a specific new photograph reveals a
reproducible problem.

The same grain code now accepts a bounded float32 binary pipe (`--pipe`, protocol
`dfee.grain-pipe.v1`), retaining its existing file CLI and controls. This avoids
large grain intermediates on disk. File/pipe outputs and zero-strength identity
are checked exactly. Both experimental grain implementations must be enabled;
their flags and binary hash are recorded. It is an I/O change, not new grain math.

The versioned [stock contract](render-stock-contract-v1.json) pins complete native
profile IDs/hashes. It does not depend on old `test-outputs` reports or photos.
Changed profiles fail explicitly instead of silently substituting another look.
The settings report records input exposure, view, source identity/geometry,
producer hashes, display clamping and pruned intermediates.
It also links to the retained research evidence directory. Completed images are
copied and hash-verified before removing the duplicate processing PNG. Publication
is refused for failed renders or mismatching bytes. Export folders are ignored
by Git and are user-owned, not research-cleanup targets.

The established native IPC requires a review region, so a temporary 16x16
corner crop is supplied and checked. It is not composited into the photo or
retained as an extra image. All float intermediates are hash-recorded and pruned
before output publication, including on ordinary failure paths. Technical JSON
is archived losslessly. Guard termination can leave partial evidence; it is not
a successful render.

Unsupported cameras, missing exact technical profiles and unsupported RAW modes
(including current Canon sRAW limitations) fail visibly. There is no TIFF,
embedded-JPEG, nearby-camera-profile or legacy-renderer fallback.

## Storage And Prerequisites

The command automatically launches its producer through `research_storage.run`:
the existing 1 GiB aggregate ceiling and 5 GiB free-space reserve still apply.
A 1024-pixel run reserves 14 MiB; smaller sizes reserve less. No C: spill,
dependency duplication, automatic photo deletion or overwritten output.

```powershell
python tools/research_storage.py status
```

If the guard reports insufficient headroom, review owned generated artifacts
before retrying; lowering `-Size` reduces the reservation. The command does not
raise storage limits or delete older results automatically.

Uses the existing active native build and shared
`cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv`.
No new dependency, service, endpoint or installer change. On another checkout,
build/qualify the existing offline pipeline and install its pinned research
environment first; copying this script alone is not a standalone renderer.

## Validation Record

Initial end-to-end attempts rejected an empty review-region list. The established
IPC requires at least one region; the wrapper now supplies the temporary crop
instead of changing native defaults. Failed runs remain explicitly failed and
retain compact error reports. A regression test covers this contract and the
unsupported-input failure report.

Successful PowerShell smoke runs:

- Portra 800: `9503186366.rw2`, +2 EV, default 1024 edge; PNG 1024x768,
  inspected. `test-outputs/render-cli-portra800-final-20261129`.
- K64: the long, space-containing `DAO_5332.nef` filename, +1 EV, 640 edge;
  PNG 424x640, inspected and pixel-exact with the K64 side of the earlier
  matched portrait comparison. `test-outputs/render-cli-k64-final-20261129`.
- Both report `complete`, both guards exit zero, no PFMs remain. All eight
  temporary float files (12,723,173 bytes) were hash-recorded and pruned.
  Sampled session peaks: 9,556,682 / 3,373,915 bytes. Retained final sessions:
  1,199,508 / 466,223 bytes before the later export-folder change.
- Seven focused tests and the complete **481-test research suite** pass, with
  zero errors, failures or skips (92.04 seconds). Expected negative storage and
  missing-PFM tests emit diagnostics; these are not suite failures. Native code
  was not changed or rebuilt for this wrapper.
- Final aggregate: 1009.83 MiB / 1024 MiB, D: free 18.16 GiB. The guard, not
  silent cleanup or a C: spill, controls subsequent render headroom.

Export-folder follow-up: the two successful smoke images are now under
`user-exports/portra800-flower/render.png` and
`user-exports/k64-portrait/render.png`, each with `settings.json`. Byte hashes
were verified, and original processing directories contain `export.json` pointing
to these destinations rather than duplicate PNGs. Eight focused tests pass,
including publication and overwrite protection; the earlier 481-test full-suite
result above predates this small destination change.

K64 completion checks: eleven focused tests pass, including native/file-vs-pipe
equality, repeatability, zero-strength identity, malformed pipe inputs and exact
header-based gate orientation. The complete research suite passes 485 tests,
zero failures/errors/skips (152.17 seconds); all fourteen native suites pass
(63.62 seconds). The final pipe build-flag metadata addition is also checked in
the focused tests. No desktop build or saved-edit changes.

Two completed historical material-response reports were losslessly gzip-archived
to reserve headroom, with exact hashes in
`test-outputs/k64-final-retention-20261129/report.json`. Their original JSON bytes
remain recoverable as `report.json.gz`; no image references or user files were
removed. Final storage status is recorded in the work plan.
