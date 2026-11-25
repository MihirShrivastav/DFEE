# FLOAT-01A: Isolated Bayer Float Worker

Date: 2026-11-26. Branch: `scene-analysis-v2`.
Implements slice A of the [reviewed roadmap](float-demosaic-options-20261126.md).

## Decision

**Accept the synthetic worker/headroom contract for the next offline evaluation.
Hold photographic quality and all app integration.** This is neither a completed
RAW pipeline nor a successful highlight reconstruction. No RAW photographs were
processed, and no app defaults, saved edits, grain, bloom, halation or installer
behavior changed in this milestone.

The actual pinned upstream CPU functions preserve tested above-one exposure
without an integer round-trip. Known CFA samples are unchanged in all 124 authored
conditions. However, the synthetic hard colored edge shows interpolation overshoot
and undershoot, particularly at the outer border. This is retained as a quality
risk to inspect in photographs, not hidden by the numerical transport passes.

## Implementation

- `tools/float_demosaic_reference.py`: hash-verified source preparation, protocol
  adapter, synthetic evaluation, compact reports and reviewed plots.
- `cpp_engine/tools/float_demosaic_kernel.c`: C framework shim and the unmodified
  pinned RCD/PPG arithmetic, including actual pre-median/math helpers. RCD calls
  PPG with median disabled, as upstream does. No translated algorithm or new solver.
- `cpp_engine/tools/float_demosaic_reference.cpp`: standalone binary worker with
  validated controls, separate original samples, exact source mutation check,
  source fingerprint, finite-output validation and guarded buffers.
- `tests/test_float_demosaic_reference.py`: ten contract/native checks, including
  six authored scratch-allocation failures, malformed payloads, invalid controls,
  all Bayer phases and exact black. Source/native checks skip if not prepared/built.

The target is `EXCLUDE_FROM_ALL`, inside `DFEE_BUILD_TESTS`. C11 is enabled only
in that tests branch; the native worker uses MSVC `/fp:precise`, `/W4`, and no
OpenMP. Its project references only `ZERO_CHECK`, with standard Windows system
libraries, not `dfee_core`, LibRaw, OpenCV or application targets. Desktop sets
tests OFF; deployment builds `DFEE` and copies that EXE plus DLLs, not this worker.
GPL-3.0-or-later remains isolated research code. Future distribution requires its
own licensing review; this architecture is not a legal conclusion.

The source cache reuses the existing active build's
`research-vendor/darktable-opposed` directory and LICENSE. Newly cached source
filenames are prefixed `demosaic_`, preventing a cached `math.h` from shadowing
system headers. The first compile exposed that collision; matching owned files
were moved to safe names, not edited. The complete upstream `sqrf` helper and
alignment adapter were then added before any numerical evaluation. Early bootstrap
reports are superseded; their interim extracted include was explicitly invalidated
after checking its recorded hash. Full pinned source bytes remain intact.

## Source And Domain Contract

Upstream: darktable commit `3c17b2976793303c186a5f64e8c9635ecf8b15d3`.
Full-file hashes are pinned in the runner, not floating latest URLs. Source spans
retain their license/authorship notices and exact arithmetic. The generated include
hash is `3b03c392fe1a8d9e5e24a12f34c424c91d706a5816a2b128828871f1a498277f`.
The manifest records the source hashes, filenames, extraction and tile size 112.
No new dependency environment or build tree was created. Additional shared source,
include and manifest storage: 153,043 bytes, excluding the already shared LICENSE.

This worker accepts **finite nonnegative relative camera exposure**, not display
RGB or log encoding. Current safety domain: samples [0,64], width/height [32,2048],
four Bayer phases, no crop/pad/resize and no channel-specific scaling. This bounded
research interface does NOT claim mathematical unboundedness or full-photo-size
qualification. Above-one flat fields are explicitly tested through 16.
Signed coordinates after camera characterization are outside this CFA worker.

The nominal normalization control is fixed at 1. Values [.125,8] are available to
measure upstream epsilon/normalization sensitivity, never selected from the image
maximum. There are no thresholds selecting bright or colored objects and no
reconstruction. Lower-zero handling and directional-weight bounds remain exactly
as in upstream; float storage is not a promise of exact linearity.

Primary code:
[RCD](https://github.com/darktable-org/darktable/blob/3c17b2976793303c186a5f64e8c9635ecf8b15d3/src/iop/demosaicing/rcd.c),
[PPG](https://github.com/darktable-org/darktable/blob/3c17b2976793303c186a5f64e8c9635ecf8b15d3/src/iop/demosaicing/ppg.c),
[pre-median helpers](https://github.com/darktable-org/darktable/blob/3c17b2976793303c186a5f64e8c9635ecf8b15d3/src/iop/demosaicing/basics.c),
[math helpers](https://github.com/darktable-org/darktable/blob/3c17b2976793303c186a5f64e8c9635ecf8b15d3/src/common/math.h).

## Protocol And Startup

Protocol: `dfee.float-demosaic.v1`, one operation per process.

```text
dfee_float_demosaic_reference.exe dfee.float-demosaic.v1 WIDTH HEIGHT PHASE SCALE POISON FAIL_ALLOCATION
```

- `PHASE`: `RGGB`, `GRBG`, `GBRG` or `BGGR`, registered to the input's top-left.
- Stdin: exactly width*height little-endian IEEE float32 CFA samples, then EOF.
- Stdout: exactly width*height*3 interleaved little-endian float32 camera RGB,
  same geometry. No encoding, orientation change, alpha or integer conversion.
- Successful stderr: one JSON trace with protocol, geometry, phase, normalization,
  source FNV-1a fingerprint, guard/mutation results and compiler identity.
  The Python report also records SHA-256 of input and executable/source files.
- `POISON`: 1 fills allocated scratch with NaNs before upstream use; 0 leaves
  malloc scratch uninitialized as upstream does. Output RGB always starts as NaNs
  so unwritten channels cannot silently pass as black.
- `FAIL_ALLOCATION`: 0 normally; 1-6 fail that upstream scratch allocation for
  controlled failure testing. Errors exit nonzero without RGB output.

Producer checks plus 64-byte guards surround input, output and scratch allocations.
Original CFA is checked byte-for-byte; no in-place observation replacement.
These checks are NOT an address/undefined-behavior sanitizer and cannot establish
the absence of all invalid reads or stack-local defects. Do not label them as such.
Allocation failure terminates only the standalone worker, with a clear error;
there is no callable application kernel interface.

Reproducible startup, using new output paths:

```powershell
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/float-source-NEW --limit-mib 1 -- python tools/float_demosaic_reference.py prepare --output test-outputs/float-source-NEW
& 'C:/Program Files/CMake/bin/cmake.exe' --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_float_demosaic_reference -j 4
python tools/research_storage.py run --output test-outputs/float-controls-NEW --limit-mib 4 -- python tools/float_demosaic_reference.py evaluate --output test-outputs/float-controls-NEW
python -m unittest discover -s tests -p 'test_float_demosaic_reference.py'
python tools/research_storage.py status
```

Report schemas: `dfee.float-demosaic-source.v1` and
`dfee.float-demosaic-controls.v1`. Preparation refuses changed source/extraction
hashes; evaluation revalidates them. Status becomes complete only after diagnostic
PNGs are read back, checked nonblank and hashed. Numerical failures are reported
separately from manual-review status. No server or app startup is needed.

## Findings

Final evidence: `test-outputs/float-demosaic-controls-reviewed-20261126`.
124 authored conditions cover:

- Neutral and colored uniform CFA at 0, .01, .5, 1, 2, 4 and 16, all four phases.
- Neutral ramp, hard neutral/colored edges and fine texture.
- Interior and border impulses, including corners.
- Small supported sizes, odd sizes, incomplete tiles and multi-tile illumination.
- Normalization .25/1/4, doubled exposure, deterministic repeats and paired
  poisoned/uninitialized scratch runs on the nonuniform scenes and seam test.

All uniform fields pass full-frame truth comparison; all tested input CFA sites
match numerically in output (maximum observed-site error 0). Black is exactly zero.
All measured RGB is finite and nonnegative. Tested impulses remain localized to
one pixel in either axis. No guard changes or poison-dependent output were found.
Six allocation-failure checks exit with code 1 and no partial RGB payload.

Measured normalization sensitivity: maximum absolute RGB difference 0.0000250340.
After doubling exposure and dividing the result by two: maximum difference
0.00000441074. These are tested-scene results, not universal error bounds.
There is no assertion that directional demosaicing is strictly linear.

An affine neutral plane over 337x359 pixels crosses several 92-pixel valid-tile
strides. Seam-band and nonseam interior maximum truth error both equal
0.00000166893 for every phase. This supports the tested tile geometry, not all
possible images, dimensions, compiler options or CPU paths.

### Visual Review And Open Quality Issue

Both final figures were manually inspected: middle/outer-row profiles and a
full-frame colored-edge error map for each CFA phase. Neutral ramp/step profiles
track authored exposure. The colored edge is NOT artifact-free:

- Within the 13-pixel-trimmed interior, red excursion beyond the two endpoint
  colors is about .16225 and blue about .26308 in relative camera units.
- At the borders the maximum endpoint-range excursion reaches about 1.07.
  The fixed-scale full-frame map retains these failures rather than cropping them
  away. Excursions occupy columns 64-67 around the authored boundary at column 66.
- Source sites are unchanged; missing channels around an abrupt color transition
  are interpolated. This establishes neither the desirability of these fringes
  nor their acceptability in a photographic baseline.

Do not increase halo strength, smooth the border or alter source math to make this
test look good. The next paired photo comparison must inspect these regions before
any reconstruction-on result is credited as an improvement. No claims about skin,
foliage, chrome or clipped Fuji lamps are supported by this synthetic milestone.

## Regression And Retention

- Ten new Python checks pass; 129 total focused checks including RAW/exposure,
  storage, opposed, mosaic-bridge and halation suites pass.
- All nine existing native CTests pass (31.23 seconds). No core rendering code
  changed. The existing opposed target rebuilds with the shared source cache.
- MSVC 19.44 compiles the kernel as C11. Two C4244 warnings in unchanged upstream
  directional calculations are retained; source math was not patched to hide them.
- Final guarded evaluation: about 7.15 seconds, 124 reported conditions and no
  numerical gate failures. Performance is not a full-photo benchmark.
- Final report/figures: 487,063 bytes retained; guarded peak 486,572 bytes before
  the guard's own final manifest, below 4 MiB. No full-frame maps or RAW copies.
- Earlier compact bootstrap/control reports are marked by their separate paths;
  use the `controls-reviewed` run for the final figure set and current provenance.
- Aggregate research storage after validation: 293.98 MiB; free D: 20.35 GiB.
  No C: test collection, environment or cloned build was created.

## Next Gate

Proceed to the roadmap's capture-only RAW adapter, reconstruction OFF. Reuse the
technical decoder's preparation/metadata without integer output round-tripping.
Qualify larger worker dimensions and exact crop/orientation, then compare actual
photos through the same DCP and ACES view with particular attention to edge/border
color artifacts. X-Trans and opposed's arbitrary-size geometry remain separate
unclosed gates. Do not silently resize full CFA to fit the current worker cap.

Plain English: we now have a tested component that can assemble bright decimal RAW
samples into a color image without squeezing them back into integers. It is still
an experimental building block, and its sharp color-boundary artifacts are recorded
for the next real-photo check. The application currently renders exactly as before.
