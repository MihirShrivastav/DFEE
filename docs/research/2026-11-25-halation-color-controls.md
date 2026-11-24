# HAL-02B: Halation Color Controls And 800T Defaults

## Goal And Scope

Give the desktop RAW and Lightroom/TIFF paths independent control over the
added halation color, and reduce the pale character of CineStill 800T's authored
default. User approved implementation after the proposed diagnosis and roadmap.
Grain is unchanged and parked. This is authored emulation, not measured film
chemistry calibration. Red halation is not a universal consequence of tungsten
balance; CineStill's anti-halation characteristics matter.

## Implementation And Native API

`NativePreviewRenderRequest` (also inherited by export) adds:

| Field | Range | Default | Meaning |
| --- | --- | --- | --- |
| `halation_saturation` | 0..200 | 100 | Neutral halo at 0; stock chroma at 100; stronger chroma toward 200 |
| `halation_color` | -100..100 | 0 | Red left, stock center, amber right |

The solver clamps ranges. Color interpolates the stock core/fringe RGB triplets
toward red or amber; saturation scales their chroma around linear luminance.
Values are gamut-clipped, so brightness is not perfectly invariant at extremes.
Only two RGB triplets are transformed per render: no added blur, image pass,
persistent field or image-sized allocation. The material Bloom source and
post-film Bloom slider are not recolored. Existing optical glow in the input
and white lamp cores are not removed or painted red by these controls.

Desktop control validation, history labels, presets/persisted control maps,
group reset and preview/export DTO construction include both fields. Older
saved controls/history merge onto neutral defaults. Reopening an existing 800T
edit intentionally picks up the changed stock defaults below.

Export report `render_plan.material_effects` adds `halation_saturation`,
`halation_color`, `halation_core_weight`, `halation_fringe_weight`.
Python bindings/HTTP endpoints do NOT expose the new controls in this change;
those callers receive native neutral defaults. No server endpoint/startup change.

800T only: outer radius 24 -> 32; core weight 0.65, fringe weight 1.70;
material bloom 0.10 -> 0.06. Strength 0.40 and onset 0.68 remain unchanged.
Other stocks retain weights 1/1 and material bloom 0.10. The wider 800T blur
can cost more than the former radius, but no extra blur family is introduced.
Profile validation explicitly accepts the three new numeric fields.

## Validation And Evidence

Direct spatial tests cover neutral saturation, increased color separation,
red/amber distinction, exact neutral-control restoration and Bloom independence.
Session tests check preview/proxy/RGB16 export agreement, both control values
in reports, and the 800T fringe default reaching export.
All nine Release CTests pass (33.85 seconds). Added solver fallback/range-clamp
assertions also pass in the final spatial rerun. Existing compiler warnings
about `getenv` remain; no warning suppression was introduced.

The rebuilt desktop's RAW UI script passes with zero failures, checks visible
row identities and default/extreme values, reopens the photo to verify saved
controls, and resets the section to 100/0. Screenshots show both new sliders
without overlapping rows. The first expanded script used `hasImage` alone,
which was already true for the previous photo; its failed early assertions were
fixed by waiting for the requested file/stock/restored controls, not by changing
persistence behavior. Final captures are under the temporary UI directory
`filmlab-ui-4303c7fd6ea14e77b4ef3ed950c1cc02`.

The old golden suite initially fails as expected on intentional 800T changes;
its references/tolerances were not overwritten or loosened. A separate 24-case
audit shows 18 exact cases, the same three previously known small Velvia deltas,
and three intentional 800T changes. Only those three new references are stored
in `cpp_engine/tests/golden/preview_800t_halation_v2`, with provenance.

Real-photo eight-case assays (off/default/strong/Bloom/desaturated/saturated/
red/amber), grain disabled, all complete:

- `test-outputs/800t-night-candidate`: actual user scene `4592278954.raf`.
- `test-outputs/800t-reflection-controls`: `0905196799.nef`.
- `test-outputs/800t-skin-controls`: portrait `0J5A9961.cr2`.
- `test-outputs/800t-night-export`: all eight proxies plus full-resolution
  default and red TIFF exports, no memory guard override.

Baseline night renders are in `800t-night-baseline`. The first candidate run
`800t-night-fringe-candidate` failed because profile validation initially lacked
the new keys; it remains failed evidence. Adding those keys fixed the cause.
An initial all-CTest run also used one stale statically linked binary; all
targets were rebuilt before the final run. Neither failed run is acceptance.

Visual inspection: the night default change is subtle, not a transformation of
the existing pale lamp glow; strong colored halation is independently adjustable.
Reflections remain localized and the default portrait does not show blanket
red contamination. These observations are not user visual acceptance.

## Commands

```powershell
& 'C:/Program Files/CMake/bin/cmake.exe' --build cpp_engine/out/build/windows-msvc-vcpkg --config Release
& 'C:/Program Files/CMake/bin/ctest.exe' --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
& 'C:/Program Files/CMake/bin/cmake.exe' --build desktop/out/build --config Release
./desktop/tests/run_ui.ps1 -Script desktop/tests/ui/v2_halation_color.script -SampleA E:/new_raws/4592278954.raf -Ui v2 -TimeoutSec 240
./cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_halation_audit.exe --stock-export . E:/new_raws/4592278954.raf test-outputs/NEW_DIRECTORY
./desktop/out/build/Release/DFEE.exe
```

Audit output directories must be new. Reports retain failure status and error
details; successful cases are saved incrementally. `--stock-look` skips full
exports. In the app, expand Grain & light > Halation for Saturation and Color.
Desktop executable rebuilt; installer unchanged.

## Open Issues And Next Work

1. User visual review before more stock-default tuning. Do not auto-expand ranges.
2. Small bright emitters can disappear before preview thresholding. Address with
   a separately reviewed source-preserving preview strategy.
3. Post-film Bloom's global knee locality issue remains open; its math was not
   changed here. Material/post-film Bloom are still separate stages.
4. Native-resolution ROI preview, legacy-grain configuration qualification and
   Python/HTTP exposure of the new fields are not part of this delivery.
