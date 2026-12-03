# Portra 160 Prototype 01

Research candidate, 2026-12-03. The candidate is integrated into the shipping
Portra 160 profile; see integration notes below.
Appearance targets are the supplied Lomography photographs in
[the comparison guide](portra-160-400-comparison.md). Kodak's
[E-4051 data sheet](https://www.kodakprofessional.com/sites/default/files/2025-07/e4051.pdf)
supports fine grain and natural skin rendering. Film curves describe the negative,
while these previews include a digital output rendering. The references are
unmatched scenes and do not establish an exact film calibration.

## Setup

The existing native profile-isolation assay applies one candidate to all scenes
at film EV 0, 1024-pixel preview, V2 scene analysis and density 100. The control
uses the existing 160 color and tone profile with the same finish as the candidate.
Both use correlated grain strength 0.14, size 0.35, stock halation with request
100, and bloom request 15. These are authored trial values, not measured film
properties. The candidate changes red/orange compression 0.34 to 0.22,
yellow/green muting 0.32 to 0.18, highlight desaturation 0.65 to 0.48,
compression crosstalk 0.24 to 0.18, and highlight crossover a/b 0.09/0.14 to
0.04/0.06. Its tone curve and density settings remain unchanged. Controls were
changed together, so their individual contributions have not been isolated.

## Visual Review

Comparison is against the same-effects stock control at preview size.

| Scene | Result and direction |
| --- | --- |
| Portrait, DSC_0542.NEF | Skin and pale hand retain soft pink transitions; orange jacket has slightly fuller color and still separates from the yellow cap and dark blue collar. Compare more complexions and strong red fabric before adjusting skin-range compression. |
| Waterfront, 9344998941.rw2 | Candidate shifts the pale sky away from the control's peach bias toward blue-neutral while retaining blue water and deep rail shadows. Bright facade is near white in both; review RAW highlight headroom and shoulder at higher resolution. |
| Autumn foliage, DSC_0099.NEF | Red leaves are more saturated and distinctly separated from the ochre canopy and dark green foliage than in the control; dark branches remain visible. Check that red texture and hue survive higher exposures. |
| Night fair, P1031566.RW2 | Orange lamps, magenta structure and dark background remain separated. Candidate and control are close at fit. Visible glow cannot be assigned to bloom or halation without an effects-off comparison. |

The candidate moves toward the supplied rich-color references while preserving
the existing broad tonal shape. Grain is quiet at this preview scale; its 35mm
apparent size and strength are unverified. Exposure sweeps, multiple skin tones,
effects isolation and preview/export parity remain necessary before integration.

## Grain And Bloom Isolation

Three additional variants use the same candidate at EV 0: `portra160_clean`
disables grain and light effects; `portra160_grain` enables correlated grain
at strength 0.14 and size 0.35; `portra160_bloom` enables bloom 15 with grain
and halation off. The complete candidate in the previous section also enables
stock halation. Existing native implementations are reused. Comparisons use
independently encoded 1024-pixel stage JPEGs; compression contributes to the
differences. Source noise remains in all three variants.

| Scene | Grain: mean absolute RGB code difference vs clean | Bloom: mean absolute RGB code difference vs clean | Observation |
| --- | ---: | ---: | --- |
| Portrait | 0.820 / 255 | 0.186 / 255 | Fine texture is quiet at fit; bloom makes a very small overall change. Skin transitions and orange fabric remain separated. |
| Waterfront | 0.953 / 255 | 0.414 / 255 | Grain is subtle over the broad sky, with no obvious coarse noise at fit. Bloom is restrained around the bright facade and water. |
| Night fair | 0.852 / 255 | 1.053 / 255 | Bloom contributes most in the scene containing numerous bright lamps. Red/orange lights and magenta supports remain distinct at fit. |

These are image-wide encoded-pixel averages, not physical grain measurements or
proof of film matching. The appearance and power spectrum of grain require
native-scale crops and controlled output-size tests. Bloom cannot be calibrated
from the photographs alone because lens flare and atmospheric haze contribute.
The grain-only, bloom-only and clean outputs are at
`test-outputs/p160-effects-{portrait,water,night}-{clean,grain,bloom}-20261203/stages/v2/40_final.jpg`.
Full-resolution export and preview parity remain untested.

## Integration

The candidate color and correlated grain parameters were applied to
`profiles/stocks/portra_160.yaml`; the desktop catalog marks the stock upgraded.
Existing edits using this stock can render differently. Explicit user grain and
light controls remain in effect. Bloom remains a per-photo control, defaulting
to 0; set Bloom to 15 to reproduce the research finish. The candidate retains
the original Portra 160 halation profile and requests halation at 100. The
native-scale grain and preview/export checks described above are still open.

## Reproduction

The assay uses the existing native implementation and per-run scratch profiles;
no new solver or dependency is introduced. Run under the storage guard with a
new output directory. Replace the RAW path and directory for each scene; use
`portra160_reference_control` for the control.

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_grain_structure_assay --parallel 2 -- /v:q
python tools/research_storage.py run --output test-outputs/p160-example --limit-mib 18 -- cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_grain_structure_assay.exe --profile-isolate . E:/new_raws/DSC_0542.NEF test-outputs/p160-example portra_160 portra160_reference_trial_v1
```

Candidate renders are under `test-outputs/p160-scientific-{portrait,water,foliage,night}-20261203/stages/v2/40_final.jpg`;
controls use `p160-control-...`. These regenerable files are subject to the
research storage policy.
