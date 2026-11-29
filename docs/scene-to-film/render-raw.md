# Render A RAW

From `D:\Codebases\DFEE` in PowerShell:

```powershell
.\render-raw.ps1 'E:\new_raws\9503186366.rw2' portra800 -Exposure 2
.\render-raw.ps1 'E:\new_raws\9503186366.rw2' k64 -Exposure 2
```

You can also supply just the filename if the file is in `E:\new_raws`:

```powershell
.\render-raw.ps1 '9503186366.rw2' k64 -Exposure 2 -Size 640
```

Each command prints the path to a clean `render.png`. Results are saved in a
uniquely named folder under `test-outputs`, alongside a settings/provenance
`report.json` and compact technical evidence. Original RAWs are read-only.
There are no labels or side-by-side panels in the rendered photo.

## Options

| Argument | Meaning |
| --- | --- |
| First argument | RAW path, or a filename in `E:\new_raws`. Quote paths containing spaces. |
| Second argument | `portra800` or `k64`. |
| `-Exposure` | Early input exposure, -12 to +12 EV. Default **0**, with no automatic brightness matching. Positive values brighten the input before stock tone/color processing. |
| `-Size` | Output long edge, 128 to 1024 pixels; default **1024**. The current offline native adapter does not support full-resolution exports. |
| `-Output` | Optional new directory under `test-outputs`, for example `-Output test-outputs/my-k64-test`. Existing directories are rejected, never overwritten. |

Exposure is not inferred from the filename or chosen by stock. The recent
comparisons used +1 EV for portrait/night and +2 EV for flower/daylight/car.
Those are explicit review choices, not automatically correct values for your
photos. Start at 0 and adjust to taste; a technically rendered RAW can be dark.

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
from the [matched comparison](stock-comparison-01.md): Portra `finished-tone01`
and K64 v2 `kodachrome64-character02`. The technical decode, inverse-ColorMatrix
characterization, approved automatic clipped-highlight policy and pinned ACES
view are reused unchanged. Source values remain signed/HDR until viewing; the
final output is an **8-bit sRGB PNG**, not a linear master, TIFF or RAW file.

Grain, halation, bloom and acutance are off, exactly as in the comparison.
This command renders the frozen stock tone/color looks; it does not silently
promote separately experimental spatial assemblies or switch to the old app path.
These remain authored appearances, not measured film calibrations.

The versioned [stock contract](render-stock-contract-v1.json) pins complete native
profile IDs/hashes. It does not depend on old `test-outputs` reports or photos.
Changed profiles fail explicitly instead of silently substituting another look.
The settings report records input exposure, view, source identity/geometry,
producer hashes, display clamping and pruned intermediates.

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
  1,199,508 / 466,223 bytes.
- Seven focused tests and the complete **481-test research suite** pass, with
  zero errors, failures or skips (92.04 seconds). Expected negative storage and
  missing-PFM tests emit diagnostics; these are not suite failures. Native code
  was not changed or rebuilt for this wrapper.
- Final aggregate: 1009.83 MiB / 1024 MiB, D: free 18.16 GiB. The guard, not
  silent cleanup or a C: spill, controls subsequent render headroom.
