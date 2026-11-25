# Established Highlight Methods: Quick Screen

Date: 2026-11-25. Branch: `scene-analysis-v2`.
Decision: **advance LibRaw rebuild for qualification; HOLD app promotion**.
Subsequent [qualification](highlight-rebuild-qualification-20261125.md) found
near-ceiling valid-color failures and rejects unmasked automatic rebuild. The
screening result below is historical, not a current promotion recommendation.
No custom solver, rendering defaults, saved edits or spatial effects changed.

## Reuse And Contract

The user requested this bounded preliminary screen before the full REL-01A/B
qualification. It does not complete those gates. Actual, unmodified CPU kernels
from our installed LibRaw 0.22.1 run in the excluded research executable; no
algorithm source was copied or new shipping dependency added. Existing LibRaw
license obligations remain unchanged. darktable, RawTherapee and ART CLIs were
not installed: their methods were researched, **not benchmarked**.

Primary sources checked:
- [LibRaw highlight controls](https://www.libraw.org/docs/API-datastruct-eng.html).
- [Pinned 0.22.1 kernels](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/postprocessing/postprocessing_aux.cpp),
  lines 266-401. Blend uses a common balanced-camera clipping point; rebuild
  propagates channel ratios on a four-pixel grid at full resolution.
- [darktable 5.6 reconstruction](https://docs.darktable.org/usermanual/5.6/en/module-reference/processing-modules/highlight-reconstruction/).
- [RawTherapee reconstruction](https://rawpedia.pixls.us/exposure/).

This is a **kernel-level screen, not end-to-end LibRaw highlight-mode parity**.
Our unity-WB technical decode does not establish the WB context these kernels need.
All methods receive identical existing full-resolution decoded camera RGB. Using
the DCP neutral, normalize inverse-white gains to maximum one, apply them and
truncate to balanced-camera 16-bit codes. Compare an untouched matched control,
blend mode 2 and rebuild mode 5. Undo the staging gains, then apply the original
WB-containing DCP matrix exactly once. Round-trip errors are measured and bounded
by one code divided by the corresponding gain. Final input validation rejects
negative, nonfinite and above-one data; this integer harness is not suitable for
genuine technical headroom and is not a proposal to discard it.

Identical pinned ACES viewing uses view EV -2/0/+2, scene EV zero, no exposure
matching. Overviews use linear-ProPhoto AREA reduction to long edge 768; selected
384-square crops preserve native pixels. Existing deterministic decoded-ceiling
component selection chooses the same crop for all methods, without hue/object or
filename rules. Decoded ceilings are not calibrated sensor saturation masks.

## Authored Controls

Eleven synthetic uniform patches cover unclipped neutrals, partially/fully
ceiling-limited neutrals, valid red/blue/magenta, black and clipped red/blue/magenta.
These are authored, not measured film/camera chemistry. Table: mean absolute
camera-coordinate error against known truth, measured on patch interiors.

| Patch | Control | Blend 2 | Rebuild 5 |
| --- | ---: | ---: | ---: |
| Partially clipped neutral | .166675 | .116688 | .000005 |
| Fully ceiling-limited neutral | .400008 | .311125 | <.000001 |
| Valid red | .000015 | .110069 | .000015 |
| Valid blue | .000015 | .097014 | .000015 |
| Valid magenta | .000011 | .100972 | .000011 |
| Clipped red | .133342 | .395338 | .133342 |
| Clipped blue | .200006 | .387435 | .200006 |
| Clipped magenta | .266677 | .555207 | .200008 |

All preserve exact black; control is bit-exact in staged integer coordinates,
and kernels leave retained common input untouched. Blend damages deliberately
valid bright colors. Rebuild preserves these three valid controls but does not
recover clipped colored truth. Excellent neutral results are not general accuracy
evidence: the authored scene/neighbor assumptions happen to suit those patches.

Expanded measurements: `test-outputs/highlight-method-synthetic-controls-v2-20261125/report.json`.
Initial four-photo session retains the earlier eight-patch report. An intermediate
expanded-control attempt failed because OpenCV converted an exclusive upper bound
back to float one. Final inclusive extrema validation fixes that harness error;
its failed guard record remains, not a failed RAW evaluation.

## Real Images

Manually inspected all eight retained sheets: four overviews/four native crops,
each with three methods at three view exposures. Original sources on E: were
verified unchanged by before/after hashes.

| Camera / scene | Observations | Blend / rebuild changed channels in zero-ceiling decoded pixels |
| --- | --- | ---: |
| Fuji X-Pro1 / lamp | Both remove most flat purple. Rebuild mildly warm; fine colored boundary remnants remain. No recovered detail. Blend pales warm traffic-light surfaces. | 168,609 / 660 |
| Nikon Z 9 / sun | Both remove pink core; rebuild retains somewhat more brightness. Ray/tree boundaries need broader qualification. | 39,650 / 1,419 |
| Sony ILCE-7M3 / sky | Both remove mauve. Rebuild retains more cloud variation than blend in these sheets; true sky color remains unknown. No obvious new broad seam in selected crop. | 318,773 / 1,893 |
| Panasonic DC-S5M2X / sign | Both reduce violet lettering/lamp cores. Rebuild preserves more surrounding red; fine colored outlines remain. Not a clean boundary pass. | 789,636 / 2,039 |

Counts are changed **channels**, not pixels or certified reliable samples.
Rebuild is much more selective here but still changes non-ceiling data; its own
thresholds begin below the processing ceiling. Values above one are estimates,
not recovered radiance. Do not feed them into halation as measured exposure.

Full case times: 19.3 / 22.7 / 13.0 / 13.4 s including all methods and compact
viewing. `kernel_and_staging_seconds` includes allocation/copy, kernel execution
and full delta scan, excluding initial shared packing, DCP conversion and viewing.
Rebuild: 1.50 / 3.77 / 2.03 / 2.05 s by that definition, not pure-kernel timings.
Laptop concurrency makes speed non-gating.

## Decision And Next Gate

1. Reject blend as general automatic policy: neutralizing false purple does not
   justify demonstrated desaturation of valid bright colors.
2. Advance existing LibRaw rebuild 5 for qualification, not automatic integration.
3. Qualify actual decode/WB/demosaicing order and per-channel ceilings against this
   matched-kernel screen; retain observed samples separately from estimates.
4. Add prospective valid saturated-light/skin/reflective controls and investigate
   colored boundaries/non-ceiling changes. This four-photo screen is insufficient.
5. If necessary, evaluate an established inpaint-opposed implementation after
   checking its domain/license, not a new custom solver or lamp-specific whitening.

## Startup And Retention

Default `dfee_highlight_comparison ROOT RAW NEW_OUTPUT` remains unchanged.
Opt-in `--methods` screens kernels; `--methods-self-test NEW_OUTPUT` records
synthetic controls. No service or app is started. Use fresh output paths:

```powershell
& 'C:/Program Files/CMake/bin/cmake.exe' --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_highlight_comparison -- /verbosity:quiet
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/NEW-method-screen --limit-mib 64 -- python tools/raw_highlight_method_evaluation.py --output test-outputs/NEW-method-screen --raw 'E:/new_raws/4592278954.raf' 'E:/new_raws/5648671659.nef' 'E:/new_raws/credit @ryanbreitkreutz _DSC0027.ARW' 'E:/new_raws/7188822121.rw2'
python tools/research_storage.py run --output test-outputs/NEW-method-controls --limit-mib 1 -- cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_highlight_comparison.exe --methods-self-test test-outputs/NEW-method-controls
python -m unittest discover -s tests -p 'test_raw_*.py'
python -m unittest discover -s tests -p 'test_research_storage.py'
python -m unittest discover -s tests -p 'test_clipped_highlight_reference.py'
& 'C:/Program Files/CMake/bin/ctest.exe' --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py status
```

Schemas: `dfee.highlight-method-session.v1`,
`dfee.raw-highlight-method-evaluation.v1`, `dfee.libraw-highlight-kernel-input.v1`,
`dfee.libraw-highlight-kernel-synthetic.v1`. Reports include provenance, staging
bounds, method identity, source/profile/executable hashes, processing context,
changes by decoded-ceiling class, uncertainty labels and retention manifests.

Four-photo report: `test-outputs/highlight-method-screen-20261125/report.json`.
Peak 38,941,152 bytes (37.14 MiB), under 64 MiB; retained 21,524,908 bytes
(20.53 MiB), eight PNGs/reports. Pruned 24 verified owned PFMs totaling
77,857,104 bytes with retained hashes/sizes. No full-frame float files, copied
sources, build clones, duplicate environments or C: research collections.

Validation: 49 RAW Python checks + seven storage + eight clipped-reference checks
pass; nine native CTests pass (37.30 s), actual-kernel self-tests and expanded
synthetic run pass. Initial module-qualified unittest invocation failed because
`tests` is not importable; discovery commands above are the correct contract.
