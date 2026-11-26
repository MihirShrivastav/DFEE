# Photographic Expansion 01: Flower And Pink Portrait

Date: 2026-11-27. Continues [Implementation 13](implementation-13.md).

## Source Identification

Created a small contact sheet from the existing TIFFs for identification only:
`test-outputs/source-contact-20261127/contact.png`, with source/index JSON.
Those TIFFs are not input to the new film evaluation.

- Requested red/yellow coastal flower: `E:/new_raws/9503186366.rw2`, Panasonic
  DC-G99. Genuine full CFA, oriented 5184x3888; supported by the existing route.
- Pink-clothes portrait: `E:/new_raws/Free Raw Files - Tag @signatureeditsco 0J5A9961.cr2`,
  Canon EOS 5DS R. **The RAW file exists.** It is the reduced-resolution Canon
  sRAW case, not a missing RAW or a JPEG. Earlier LibRaw evidence explicitly
  reports `is_sraw:true` in
  `test-outputs/highlight-decode-qualification-20261125/case_05/native/report.json`.
- The same-name file under `E:/raw_files` is byte-identical. Both current hashes:
  `cdcc6098261a745be1647f5b51ca4575796627e95105b4f358ec5790061481e7`.

Asking the user to provide the RAW implied an absent file and was misleading.
The gap is our fresh CFA-only input adapter, not the user's source collection.

## Flower Evaluation

Added explicit `flower` selection to the Portra runner only; the original four-case
default and shared scene-analysis corpus are unchanged. Same native candidate,
same tone, scene/film/view EV=0. Declared readout +2 EV, as for the existing daylight
controls. No metering, per-image palette fitting or stock retuning.

Run: `test-outputs/portra-flower-20261127`, complete in 23.72 seconds.
Root report SHA256:
`6ad59648bd72a361099f22260e67078ce14a40a670b488c1568a6c5c7c1a289d`.
Native executable SHA256 remains
`12101e3a07f381426b025484b5cfa7230ef5c54d9b72591dc9fa735c2d710161`.

Actually inspected the overview and both petal-detail crops. The equally placed
identity/control/Portra panels separate brightness from color changes:

- Red/yellow petal detail remains visible; candidate modestly enriches color and
  contrast. No obvious new broad halo, detached outline or abrupt hue band in
  the inspected crops. Not a calibrated color target.
- Foliage and sky remain muted. The identity also has muted color at the same
  placement; the candidate does not deliver a clearly finished distinctive film
  palette here. Do not attribute all weakness to the stock stage or compensate
  with an untested global saturation boost.
- The user's displayed example and identification TIFF are not matched scene-
  referred reference measurements. Their brighter/bluer look is a useful visual
  comparison, not a basis for claiming an exact camera/color correction.
- All six overview variants have display min/max within [0,1] before PNG range
  clamping. Candidate color+tone +2 spans approximately [0.01908,0.89653], with
  zero clamp delta. No candidate display-overflow explanation for muted colors.

Twelve focused placement/corpus tests pass, including the new source mapping and
preservation of the original default corpus. Native renderer is unchanged; no
rebuild or visual golden update. Three comparisons and compact reports retained,
5,049,282 bytes before review JSON. Twelve own PFM intermediates totaling
33,620,137 bytes pruned with filenames/sizes/hashes recorded.

Decision: accept the flower as additional evaluation coverage; retain the candidate
as a prototype. Palette/tone review remains open, now with explicit sky/foliage
and flower evidence. Do not promote a default based on this check.

## Pink Portrait Support Verdict

Re-ran the active fresh adapter through the storage guard under
`test-outputs/pink-sraw-support-20261127`. It exits 1 with:

```text
Unsupported float CFA capture: layout, residual black, prior WB or decoder version
```

The broad error is consistent with the existing explicit `decoder->is_sraw()`
rejection in `dcp_developer.cpp`; the prior native metadata identifies the format
specifically. No Portra render was produced for this portrait, and no TIFF or
legacy tone-developed output was silently substituted.

Established capability researched, not a new decoder proposal:

- [LibRaw's YCC support API](https://github.com/LibRaw/LibRaw/blob/master/doc/API-CXX.html)
  and [maintained sample](https://github.com/LibRaw/LibRaw/blob/master/samples/dcraw_emu.cpp)
  expose sRAW/YCC handling. Its representation cannot be treated as a Bayer/X-Trans
  sensor mosaic and passed through RCD/Markesteijn or CFA reconstruction.
- Our existing technical developer already has a LibRaw camera-RGB path. The next
  bounded support task is auditing that path's sRAW conversion, scaling, clipping
  and once-only WB, then proposing a separately identified non-CFA input adapter.
  Reuse LibRaw capabilities; no custom unpacker or pretending to recover CFA sites.
- Do not enable it by deleting the safety check alone. Qualify geometry/orientation,
  camera-profile characterization, signed/HDR behavior and provenance first; CFA
  clipping evidence/reconstruction assumptions must be explicitly inapplicable.

This support task needs its own reviewed implementation batch. The portrait is
pending an implementation capability, not waiting for the user to supply a file.

## Commands

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/flower-review --limit-mib 48 -- $py tools/portra_character_reference.py --output test-outputs/flower-review --cases flower
& $py -m unittest discover -s tests -p test_exposure_placement_reference.py
python tools/research_storage.py status
```

Optional explicit brightness override: `--readout flower=1`. The identification
contact tool is `tools/corpus_contact_reference.py --output NEW_CHILD`, also run
through the guard (4 MiB budget). No service, app defaults, saved edits, stock
coefficients, source photos, active builds or installer state changed.
