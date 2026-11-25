# LibRaw Rebuild Qualification

Date: 2026-11-25. Branch: `scene-analysis-v2`.
Decision: **REJECT unmasked rebuild 5 as an automatic input policy**.
Retain the offline implementation/evidence for comparison. No app defaults, film,
halation, bloom, grain, saved edits or source photographs changed.

## What Was Tested

The previous screen qualified reconstruction after demosaicing only. This task
adds explicit offline entry points to the **same existing decoder**, not another
RAW decoder or custom estimator:

- `HighlightReference { camera_white, rebuild }` requires finite normalized DCP
  white coordinates in [.001,1], with maximum one.
- `decode_raw_highlight_reference(path, settings, error)` uses the existing file
  loading, crop, LibRaw normalization and output path. It sets inverse-white user
  multipliers before demosaicing; mode 1 is the matched no-rebuild control, mode 5
  enables LibRaw's own rebuild. Actual normalized `pre_mul` gains are undone in
  returned camera coordinates before the unchanged WB-containing DCP matrix.
- `decode_bayer_highlight_reference(...)` reuses the existing authored Bayer
  loader and common processing implementation. It fixes authored white/black
  levels, never overrides real RAW levels, and never modifies supplied CFA codes.

No automatic exposure, tone/look tables, whitening or additional creative view.
Reject unsupported prior WB, non-three-channel output, invalid gains, nonidentity
output LUT or wrong LibRaw version. Signed working coordinates and reconstructed
values above one survive the DCP conversion. Estimates are not measured exposure.
The default decoder API/settings remain unchanged; native isolation tests compare
its camera pixels and complete context before/after an offline-mode call exactly.

## Processing Order And Mechanism

Rechecked the pinned primary implementation:
- [LibRaw 0.22.1 processing order](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/postprocessing/dcraw_process.cpp):
  black correction/maximum adjustment, scaling/WB, demosaicing, reconstruction,
  camera-output conversion. Changing WB order can change demosaicing decisions.
- [Scaling](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/postprocessing/postprocessing_utils_dcrdefs.cpp):
  highlight modes 1/5 normalize gains by their maximum, unlike mode 0.
- [Rebuild](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/postprocessing/postprocessing_aux.cpp),
  lines 308-401: threshold `hsat[c] = int(32000 * pre_mul[c])`; modification can
  start at twice this value. In normalized unbalanced coordinates this is about
  `64000/65535 = .97658`, subject to integer quantization, **not verified clipping**.
  Four-pixel blocks seed channel ratios; empty/unreached ratio cells become one.
  A selected reference channel then provides an increase-only estimate.

Therefore a valid .99 sample can enter reconstruction even without clipping.
When no usable ratio exists, the balanced-camera neutral fallback can change a
legitimate color. This is an algorithm assumption, not evidence of double WB or
ACES causing the color change. We did not modify the algorithm to conceal it.

## Known-Truth Result

22 authored Bayer cases: seven uniform controls under each of two white balances,
plus a clipped-neutral/valid-magenta edge shifted through all four grid phases.
Black=256; nominal white=4351; corrected denominator=4095. Valid colored codes
remain strictly below white; control interior means agree with known input within
.001 (including authored code quantization). No missing brightness is invented.

| Known camera color | White [.5,1,.6]: control -> rebuild | White [.85,1,.35]: control -> rebuild |
| --- | --- | --- |
| Near-ceiling magenta | [.98997,.05005,.98997] -> [.98997,.05005,1.18797] | [.98996,.05005,.98997] -> [2.40422,.05005,.98997] |
| Near-ceiling equal codes, not a declared neutral | [.98997,.98997,.98997] -> [.98997,1.97995,1.18797] | [.98996,.98996,.98997] -> [2.40422,2.82850,.98997] |

Four of fourteen uniform controls fail preservation beyond two staged code units.
Moderate magenta, the tested red/blue controls, authored skin-like coordinates
and exact black remain unchanged. This does not qualify every real skin/spectrum.
The colors/white balances are authored camera-coordinate tests, not measured
spectral targets. No claim of physical sensor saturation/calibration follows.

For all four edge phases, the valid magenta side changes even well away from the
edge: maximum .197995 or 1.414267 depending on WB. Compact aligned edge profiles
are retained. Moving the edge does not remove the false-color change; adding a
halo/mask blur would not address this cause.

Final measurements: `test-outputs/highlight-qualification-controls-final-20261125/report.json`.
The five-photo session contains the earlier synthetic report with identical core
measurements; final controls additionally record explicit preservation gates and
edge profiles. The native test suite locks down the .99 counterexample and default
decode isolation so future work cannot mistake purple removal for a complete pass.

## Five Real RAWs

Four fixed columns: technical control, late-WB rebuild, early-WB no-rebuild,
early-WB rebuild. Each has identical pinned ACES views at -2/0/+2 view EV, scene
EV zero. Full-resolution processing is sequential. Save a linear-AREA overview
at long edge 768 and two native 384-square crops: largest existing ceiling
component, and the worst early-rebuild change in a zero-ceiling observed pixel.
Those classes are **decoded observations, not sensor reliability masks**.

All five source hashes remain unchanged. Profile identity, identical early-mode
settings apart from highlight 1/5, gain expectations, normalization denominators,
geometry and unchanged DCP matrices are checked. Recorded corrected processing
maxima: Fuji 3839, Nikon 15375, Sony 15871, Panasonic 15807, Canon 16383. RAW
plateaus, channel maxima and processing maxima remain separate evidence, not
proof of physical sensor saturation. No thresholds were fitted to these photos.

| Scene | Early rebuild: changed channels at observed zero-ceiling pixels | Visual review |
| --- | ---: | --- |
| Fuji lamp | 655 | Early WB alone leaves purple. Rebuild reduces core purple but colored fine boundary remnants remain; red traffic-light crop changes toward yellow. |
| Nikon sun | 1,267 | Same pink-core issue without rebuild; reconstruction reduces it. Native tree/ray boundaries inspected, not certified artifact-free. |
| Sony mountain sky | 1,026 | Rebuild removes broad mauve; early WB alone does not. Worst-change crop is foliage; isolated changes are not obvious at overview scale. Original sky color unknown. |
| Panasonic lanterns/sign | 2,754 | Violet lettering improves, but colored outlines remain in both selected sign crops. Early WB alone does not solve it. |
| Canon portrait | 36 | No obvious broad skin change in overview; selected crops show reflective garment/beads, not a native skin qualification. This is sRAW, not Bayer CFA evidence. |

Manually inspected all fifteen sheets: five overviews, five highlight crops and
five worst-change crops. Ordering differences are measurable; late/early
reconstruction are not asserted equivalent. At selected Fuji core, early-WB
control still maps to ProPhoto [1.6056,.7289,1.8797], while rebuild gives
[1.8539,1.8722,1.7136]. This is changed estimated appearance, not recovered truth.
No absence-of-artifact claim is inferred from numerical passes.
The remaining real-image fringe causes are not fully isolated between demosaicing
and reconstruction support; the authored valid-color failure already blocks
automatic promotion without another lamp-only tuning cycle.

## Outcome And Next Work

The first screen was encouraging but insufficiently demanding near the ceiling.
This qualification **supersedes its candidate recommendation**. Reusing a known
method was useful: we found a concrete limitation before shipping it. Keep the
reference path and known-failure controls, but stop tuning mode 5 for this task.

Next evaluate an existing inpaint-opposed implementation against these same
counterexamples, after checking its input domain, clipping-mask requirements,
CPU feasibility and license. References:
[darktable 5.6](https://docs.darktable.org/usermanual/5.6/en/module-reference/processing-modules/highlight-reconstruction/),
[RawTherapee](https://rawpedia.pixls.us/exposure/).
Do not port a custom solver, silently clip new headroom, add blanket whitening,
or treat guessed channels as measured halation energy. Accurate reliability and
fully missing-highlight appearance remain open; camera-to-film stays paused.

## Reproduction And Storage

```powershell
& 'C:/Program Files/CMake/bin/cmake.exe' --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_highlight_comparison dfee_raw_headroom_reference dfee_exposure_audit dfee_scene_linear_tests -- /verbosity:quiet
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/NEW-qualification --limit-mib 96 -- python tools/raw_highlight_method_evaluation.py --qualify --output test-outputs/NEW-qualification --raw 'E:/new_raws/4592278954.raf' 'E:/new_raws/5648671659.nef' 'E:/new_raws/credit @ryanbreitkreutz _DSC0027.ARW' 'E:/new_raws/7188822121.rw2' 'E:/new_raws/Free Raw Files - Tag @signatureeditsco 0J5A9961.cr2'
python tools/research_storage.py run --output test-outputs/NEW-qualification-controls --limit-mib 1 -- cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_highlight_comparison.exe --qualify-self-test test-outputs/NEW-qualification-controls
python tools/research_storage.py run --output test-outputs/NEW-headroom-regression --limit-mib 1 -- cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_raw_headroom_reference.exe --self-test test-outputs/NEW-headroom-regression
python -m unittest discover -s tests -p 'test_raw_*.py'
cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_exposure_audit.exe --self-test
& 'C:/Program Files/CMake/bin/ctest.exe' --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py status
```

New schemas: `dfee.raw-highlight-decode.v1` (additive nested decode context),
`dfee.highlight-qualification-input.v1`, `dfee.raw-highlight-qualification.v1`,
`dfee.highlight-qualification-session.v1`, `dfee.highlight-qualification-synthetic.v1`.
The existing method-screen CLI/schema remains unchanged unless `--qualify` is used.
No endpoint or service was introduced. Main report:
`test-outputs/highlight-decode-qualification-20261125/report.json`.

Deliberate 96 MiB cap covers four methods/two native crops across five photos.
Peak 81,151,092 bytes (77.39 MiB). Retained 50,699,358 bytes (48.35 MiB), fifteen
PNGs/reports. Pruned 60 verified owned PFMs totaling 165,151,560 bytes with hashes
and sizes retained. No source copies, full-frame dumps or duplicate environments.
Tiny final-control/headroom reports have separate 1 MiB guards. Main case times
52.9/114.2/34.2/37.7/29.5 s are end-to-end offline runs, not pure reconstruction
timings or a speed gate. Aggregate storage remains far below 1 GiB.

Validation: 104 focused Python checks; native reconstruction-counterexample,
default-decode isolation, source immutability and malformed-WB checks; exposure
audit, original kernel, final qualification and headroom self-tests. All nine
native CTests pass. Build warnings are the existing `getenv` deprecations.
An initial build invocation mistakenly named two CTest aliases as build targets;
the corrected build uses their shared `dfee_session_tests` executable.
