# Inpaint Opposed: Pinned Upstream CPU Screen

Date: 2026-11-25. Branch: `scene-analysis-v2`.
Decision: **conditional candidate at a verified clipping level; HOLD integration**.
Actual upstream code was executed, not translated into a new solver. No app
defaults, RAW photos, saved edits, film, halation, grain or installer changed.

## Selection And License Boundary

Examined the maintained darktable and RawTherapee implementations/documentation.
Selected darktable's compact mosaic CPU routine because it supports evaluating
the existing Bayer counterexamples without installing another RAW application,
copying a build tree or reimplementing its mathematics.

Pinned darktable release 5.6.0 commit:
`3c17b2976793303c186a5f64e8c9635ecf8b15d3`.

- [CPU opposed routine](https://github.com/darktable-org/darktable/blob/3c17b2976793303c186a5f64e8c9635ecf8b15d3/src/iop/hlreconstruct/opposed.c).
- [Reference-average helper](https://github.com/darktable-org/darktable/blob/3c17b2976793303c186a5f64e8c9635ecf8b15d3/src/iop/hlreconstruct/segbased.c).
- [Module threshold/mode context](https://github.com/darktable-org/darktable/blob/3c17b2976793303c186a5f64e8c9635ecf8b15d3/src/iop/highlights.c).
- [darktable documentation](https://docs.darktable.org/usermanual/5.6/en/module-reference/processing-modules/highlight-reconstruction/),
  [RawTherapee methods and limitations](https://rawpedia.pixls.us/exposure/).

Upstream is **GPL-3.0-or-later**. Code is fetched into the single active build's
`research-vendor/darktable-opposed` directory, with full source/license files and
SHA-256 verification. Four exact, hash-checked source spans supply the helper and
CPU routine, without rewriting their arithmetic. The extracted include also has
a fixed expected SHA-256. `tools/opposed_reference.py` records all hashes.

The GPL-marked shim is a **standalone, EXCLUDE_FROM_ALL research executable**, with
no `dfee_core`, LibRaw or OpenCV link. Compatibility code supplies allocations,
RGGB lookup and unused framework/cache/debug plumbing. Calls are serial, quality
enabled, fresh-process/full-frame, with late chromatic correction disabled.
This is kernel evaluation, not end-to-end darktable or its default color pipeline.
OpenMP reduction order can differ in the real application.

Verified the generated link project has no engine dependency. Desktop CMake sets
`DFEE_BUILD_TESTS OFF`; deployment builds/copies only `DFEE.exe` plus DLLs, not
research EXEs. No packaging change was made. Isolation is not a legal conclusion
about future integration: license review is required before linking/distribution.

## Input And Interface Contract

Native CLI:

`dfee_opposed_reference WIDTH HEIGHT THRESHOLD GAIN_R GAIN_G GAIN_B`

Binary stdin/stdout: exactly `width * height` little-endian float32 RGGB CFA sites.
Input is nonnegative, WB-balanced **mosaic data before demosaicing**. No RGB-image
substitution. Dimensions must be multiples of six in [36,1024]; this bounded
authored screen avoids partial coarse-mask cells. Gains are normalized to maximum
one, minimum .001. Threshold is finite and in (0,2]. Malformed controls/payloads,
nonfinite input/output and input mutation fail visibly. Traces go to stderr, not
the binary channel. No source or intermediate image files are written by the worker.

Python reuses the corrected 4095-level range/rounding from previous controls,
applies normalized inverse-white gains, calls the worker, then undoes gains.
Balanced sites below the supplied per-channel threshold must be **bit-exact**.
Unbalanced preservation counts use 1e-6 to exclude float multiply/divide roundoff.
Black is exact. Signed working color, display viewing and film are outside this
CFA-only screen; returned above-one values are estimates, not measured exposure.

Two fixed threshold policies, not a photo-fitting sweep:
- `.987`: upstream module's default effective multiplier, with UI clip=1.
- `1.0`: the known clipping point of authored samples. This is a true synthetic
  input fact, **not a newly calibrated white level for real RAWs**.

## Results

60 conditions: two white balances, two policies and fifteen scenes. Scenes include
the seven prior valid-color/black controls, partially/fully clipped neutral,
four edge phases beside valid magenta, a neutral exposure ramp, and two different
clipped colors. Four additional paired worker calls remove the remote second
light to test dependence on global chroma. All source arrays remain unchanged.

| Gate | Upstream .987 | Authored clipping point 1.0 |
| --- | --- | --- |
| Prior valid near-ceiling magenta counterexample | Preserved in these controls | Preserved |
| All tested genuinely valid interior sites | 32,320 sites changed beyond 1e-6 | Zero changed beyond 1e-6 |
| Below the supplied threshold in balanced CFA | Bit-exact | Bit-exact |
| Exact black | Preserved | Preserved |

The default threshold treats some known-valid .99 equal-code samples as clipped.
Maximum changes there are .81998 and .88536 for the two WBs. That is a clipping
policy mismatch for this authored corpus, not proof that darktable mishandles
every real camera. At the known 1.0 ceiling, that preservation failure disappears.
Do not adopt either multiplier blindly for uncalibrated RAW input.

At threshold 1.0, mean absolute CFA error against authored truth:

| White / scene | Clipped control | Upstream estimate |
| --- | ---: | ---: |
| [.5,1,.6], partial neutral | .250046 | .000127 |
| [.85,1,.35], partial neutral | .318758 | .140837 |
| [.5,1,.6], fully clipped neutral | 1.170000 | .755864 |
| [.85,1,.35], fully clipped neutral | 1.245006 | .687203 |
| [.5,1,.6], neutral ramp | .313511 | .098256 |
| [.85,1,.35], neutral ramp | .367993 | .174595 |

These are CFA-site errors, **not directly comparable to the earlier full-RGB
LibRaw patch errors**. Metrics exclude a 16-pixel border. Colors/white balances
are authored camera coordinates, not measurements of physical spectra or chemistry.
Improvement in a partially clipped neutral does not establish general accuracy.
Fully missing exposure remains unknown despite knowing the synthetic truth here.

**Global interaction:** removing a differently colored remote clipped light changes
the retained light's estimate by up to .08504 / .22421 camera units at threshold
1.0. The retained region's input is identical, and excludes the local support near
the removed region. This confirms the shared chroma correction affects the answer.
It is a documented design feature/limitation, not a local-only reconstruction claim.

Manually inspected the saved four-panel ramp chart. Partial recovery is continuous
in much of the ramp, but plateaus fail to follow known exposure after more channels
clip. The full-border trace also has an outer-edge drop from the isolated routine's
neighborhood behavior. Do not hide it, call it film tone, or infer how full darktable
handles it without checking pipeline padding/cropping.

## Decision And Next Gate

Keep inpaint opposed as a **conditional candidate**: compared with unmasked LibRaw
rebuild, it preserves the tested genuinely valid samples when the supplied clipping
level is correct. Do not promote the default .987 multiplier, claim recovered
radiance, or silently modify the algorithm to pass mixed-light controls.

Next work is a narrow **full-mosaic RAW adapter**, not another solver:
1. Expose factual per-site/channel levels and exact CFA geometry from the shared
   decoder at the correct pre-demosaic stage, retaining original observations.
2. Run this isolated worker on the full mosaic: chroma is global, so a crop-only
   run cannot represent full-image behavior. Use memory/IPC, not large disk dumps.
3. Qualify float/headroom handling through demosaicing. The current LibRaw integer
   path cannot simply accept arbitrary reconstructed floats without a measured,
   shared control strategy for scaling/quantization. No silent clamp to one.
4. Only then compare the existing night/daylight/mixed-light photos under the same
   DCP/ACES view. Inspect skin, saturated lights, signs and borders manually.
5. Qualify X-Trans separately. The upstream routine supports it, but this worker's
   CFA lookup intentionally accepts authored RGGB only; no Fuji qualification is
   claimed. Real clipping evidence and license review remain separate gates.

**No real RAW was newly rendered in this milestone.** This deliberately finishes
the small upstream-control screen before expanding the decoder integration. The
earlier real RAW comparisons remain LibRaw evidence, not inpaint-opposed results.
Camera-to-film stays paused, and estimated highlights stay separate from measured
film/halation input. No numerical pass substitutes for future image inspection.

## Reproduction And Retention

```powershell
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/NEW-opposed-source --limit-mib 1 -- python tools/opposed_reference.py prepare --output test-outputs/NEW-opposed-source
& 'C:/Program Files/CMake/bin/cmake.exe' --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_opposed_reference -- /verbosity:quiet
python tools/research_storage.py run --output test-outputs/NEW-opposed-controls --limit-mib 4 -- python tools/opposed_reference.py evaluate --output test-outputs/NEW-opposed-controls
python -m unittest discover -s tests -p 'test_opposed_reference.py'
& 'C:/Program Files/CMake/bin/ctest.exe' --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py status
```

Python actions require a fresh output path; `prepare` reuses verified cached source
and refuses changed cached files. No global install or application startup needed.
Schemas: `dfee.opposed-source.v1`, `dfee.opposed-controls.v1`. Reports contain exact
upstream/source/extracted/shim/runner/executable hashes, versions, policies, source
immutability, stage errors, limitations, trace/profile values and chart hash/shape.
On failure `failure.json` records the error without discarding partial measurements.

Authoritative report: `test-outputs/opposed-controls-final-20261125/report.json`;
chart: `ramp-profiles.png`. Chart hash matches the previously inspected extended
run. Retained 381,469 bytes; guard peak 381,005 bytes, under 4 MiB. Earlier compact
52-condition and extended reports remain clearly named; no full-resolution maps
or copied RAWs. Shared source/license/include cache is 99,064 bytes, not another
dependency environment. Total generated research remains below 1 GiB with over
20 GiB free on D:; no C: research collection was added.

Validation: nine new Python/native-worker tests plus 104 existing focused Python
checks pass; all nine native CTests pass (32.68 s). New tests cover exact source
span selection, CFA phase, malformed controls/payloads, immutable/below-threshold
samples, known neutral behavior, the default-threshold counterexample and remote
chroma coupling. Signed-zero and input-immutability checks compare actual bit
patterns, not just floating equality. These are logic/harness passes, not
photographic acceptance.
