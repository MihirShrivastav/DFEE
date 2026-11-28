# K64 Unseen RAW Review

Date: 2026-11-29. Branch: `scene-analysis-v2`.
Decision: **retain the unchanged v2 candidate for review**. Five new RAWs rendered;
one is blocked by missing camera characterization, not accepted or silently skipped.
No stock coefficients, camera transforms, app defaults or saved edits changed.

## Method And Reuse

Six files created today in `E:/new_raws` were selected before viewing their output.
`tools/kodachrome64_holdout_reference.py` accepts explicit RAW paths without
requiring historical per-photo reports. It reuses the existing full-resolution
technical decoder, inverse-ColorMatrix characterization, automatic clipping
policy, native character renderer, pinned ACES view and proxy-retention helpers.
No new solver, creative operator, environment or dependency was introduced.

Every comparison is **left: no film; middle: old palette on body/mild tone;
right: v2 on that identical tone**. The no-film arm is the scene rendered through
the same view, not a camera JPEG or historical film ground truth.
All arms and all photos use explicit +2 film EV, zero readout/view EV. Placement
is not calibrated camera exposure, fitted per photograph or a claim of correct
exposure for every capture. There are no new exposure brackets in this batch.
Grain, bloom and halation remain off; captured noise and lens effects remain.

The existing palette builder validates the versioned manifest and same-tone
controls. The runner checks exact recipe/profile/exposure, native grid metadata,
nine independently replayed traces per image, trace/pixel equality, identical
source samples across arms, identity output equal to exposed samples, and no
source-buffer mutation during viewing. Producer and manifest hashes are checked
again at completion. Errors fail visibly; recognized unsupported inputs are
recorded individually. Batch schema: `dfee.k64-holdout-reference.v1`.

Overviews have 384-pixel long edges. Automatic review regions are the brightest
all-channel coordinate and image center, generally 384-pixel squares reduced to
128 pixels. **These are not native-scale crops or semantic/material selection.**
All five overviews and ten crop comparisons were inspected. No full-resolution
texture, acutance or every-pixel artifact qualification is claimed.

## Photographic Findings

Results: `test-outputs/k64-new-raws-final-20261129`.

| RAW / camera | Scene | Visual review |
| --- | --- | --- |
| `0146371903.ARW` / Sony ILCE-1M2 | Football game | Modestly deeper green kit/turf and clearer blue accents. White uniforms stay near-neutral. Automatic crops cover helmet and jersey/white trousers, not broad skin coverage. The local look difference is restrained, not a universal saturation boost. |
| `1549597643.nef` / Nikon Z 7_2 | Painted trailer | More blue body/sky and deeper rust-orange paint, with pale ground restrained. Blue-versus-orange material separation remains visible. Crops show weeds/underside and the blue/orange paint boundary. |
| `3183888274.arw` / Sony ILCE-1M2 | Sunlit portrait, orange-red shirt | Shirt gains conspicuous color body while skin changes less. Skin still trends warmer; this adds a second fair-skinned subject, not darker-skin or mixed-light qualification. Deep background is already dark in no-film, and the film tone further deepens it. Crops show sunglasses/skin and cheek/shadow; they do not establish native-scale pore/detail retention. |
| `5671809783.nef` / Nikon Z 7 | White tower, red/yellow building, blue sky | Strong yellow/red paint and clear blue sky coexist with near-neutral white structures. This is useful evidence against a blanket failure of all yellows. Crops cover pole/sky and the white tower, not the painted yellow panel. |
| `6757255219.rw2` / Panasonic DC-S1R | Blue van under flowering foliage | Richer blue paint and green foliage; pale van roof/flowers remain restrained. Crops show wheel/foliage/highlights and blue paint. Bright leaves still have bright/pale areas; do not infer recovered source detail. |
| `8943496697.arw` / metadata `SONY DSC-RX10M5` | Not rendered | Native technical-profile lookup fails before character rendering. No substitute camera matrix or TIFF approximation was used. |

No obvious new purple wash, detached colored outlines or global warm overlay was
seen at the reviewed scales. That is scoped observation, not proof of absence
at full resolution or of historical K64 accuracy. The earlier sampled yellow's
display-chroma miss remains recorded in [29](implementation-29.md): strong yellow
paint working here does not close bright/near-neutral yellow or gold behavior.
All five supported files selected nominal clipping policy; this set does not
newly qualify the observed-plateau path.

## RX10 V Input Gap

Both direct TIFF metadata and the native failure identify the input boundary:
the file declares `DSC-RX10M5`; `find_adobe_standard` cannot find its installed
technical DCP. ProgramData and the user's configured Adobe Standard locations,
plus Lightroom Classic's Adobe Standard resources, had no matching RX10M5 file.
Installed RX10 IV profiles are not evidence that an RX10 V can share them.

[Adobe's current camera support table](https://helpx.adobe.com/camera-raw/desktop/dng-and-file-formats/camera-raw-plug-supported-cameras.html)
lists RX10 V / DSC-RX10M5 support from Camera Raw 18.4.1. Its separate
camera-matching-profile column is not a statement that no technical camera
characterization exists. This source does not prove an appropriate standalone
DCP is already installed or compatible with our loader.

Next input gate: obtain and verify the matching technical profile through the
normal supported camera-profile/update route, then rerun only this file with
the frozen K64 controls. An update of installed Adobe software, a large installer
download, a different camera's profile, or a new characterization fallback was
not silently introduced in this photographic trial. No conclusions about the
unrendered subject or its film appearance follow from the failure.

## Validation And Retention

- **450 research tests pass**, no failures/errors/skips; 85.75 seconds. Six new
  tests cover recipe controls, invalid EV/source/output handling, profile/exposure
  enforcement, identity and pixel equality. Existing native code was not changed
  or rebuilt; the 14-suite native result in [29](implementation-29.md) is prior
  evidence, not a newly executed CTest result in this step.
- Guard completed with exit zero; evaluation report explicitly says
  `complete_with_unsupported`, not six successful renders. Five RAW developments
  took about 49.9-59.1 seconds each, not controlled performance benchmarks.
- Retained 3,477,202 bytes / 27 files; peak 10,915,133 bytes under the 16 MiB
  session budget. All 60 PFM proxies, 41,328,830 bytes, were hash-recorded and
  pruned. Technical reports remain losslessly gzipped; transport/source provenance
  and the fifteen comparison PNGs remain available.
- Before the trial, four completed, guard-owned historical `controls/report.json`
  files were losslessly archived, reclaiming 10,627,869 bytes. Byte equality was
  verified before removing uncompressed copies. Paths and hashes are retained in
  `k64-new-raws-retention-20261129/report.json`: Portra v3 color, brackets,
  controls, and v2 color sessions. No photos or visual references were removed.
- The initial `k64-new-raws-20261129` attempt failed a harness assertion: identity
  recipe ID is `authored:control-identity.v1`, not the default struct's
  `authored:identity.v1`. Renderer output was not the cause and was not changed.
  That attempt is not a pass. Its regenerable proxies were pruned and its native
  report archived, with records in `k64-new-raws-attempt-retention-20261129`.
- Final aggregate before these small documentation changes: 1010.53 MiB / 1024
  MiB, with 18.37 GiB free. No C: artifact spill or duplicate RAW collection.

## Reproduce

From `D:\Codebases\DFEE`, use new output directories and check headroom first.
The 16 MiB reservation needs further reviewed compaction at current aggregate
usage. For one targeted supported RAW a smaller deliberate budget can suffice;
do not raise the aggregate limit or spill to another volume.

```powershell
python tools/research_storage.py status
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
$sources = @('E:/new_raws/0146371903.ARW', 'E:/new_raws/1549597643.nef', 'E:/new_raws/3183888274.arw', 'E:/new_raws/5671809783.nef', 'E:/new_raws/6757255219.rw2', 'E:/new_raws/8943496697.arw')
python tools/research_storage.py run --output test-outputs/k64-holdout-next --limit-mib 16 -- $py tools/kodachrome64_holdout_reference.py --output test-outputs/k64-holdout-next --film-ev 2 --raw $sources
python tools/research_storage.py run --output test-outputs/k64-holdout-tests-next --limit-mib 1 -- $py tools/run_engine_regressions.py --output test-outputs/k64-holdout-tests-next --group research
python tools/research_storage.py status
```

## Next Decision

Keep one cohesive palette rather than tuning these photos separately. Review the
new sunlit skin/shirt balance and the architecture/van color separation with the
user. Continue targeted bright-color/skin and missing-family qualification;
resolve the RX10 V profile boundary independently. No promotion or coefficient
change follows automatically from an attractive holdout set.
